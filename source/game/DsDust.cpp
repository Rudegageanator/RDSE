#include "DsDust.h"
#include "DsShade.h"
#include "DsLook.h"
#include "DsFighter.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static TMap<FString, int32> GGoboOf; static TArray<TArray<uint16>> GGobo;
int32 ADsLook::GoboNo(const FString& Name)
{
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<uint8> B;
		if (!FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/gobo.bin"))) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "DSGL", 4) != 0) { UE_LOG(LogTemp, Warning, TEXT("Ds: gobo.bin missing (python tools/gobo_lum.py --live): smoke gets its lamps without their pictures")); }
		else
		{
			constexpr int32 Cells = 4096 + 1024 + 256 + 64 + 16 + 4 + 1; uint32 N = 0; FMemory::Memcpy(&N, B.GetData() + 4, 4); int64 O = 8;
			for (uint32 i = 0; i < N && O < B.Num(); ++i) { const int32 L = B[O++]; if (O + L + Cells * 2 > B.Num()) break; const FString K = FString::ConstructFromPtrSize((const ANSICHAR*)(B.GetData() + O), L); O += L; TArray<uint16> P; P.SetNumUninitialized(Cells); FMemory::Memcpy(P.GetData(), B.GetData() + O, Cells * 2); O += Cells * 2; GGoboOf.Add(K, GGobo.Add(MoveTemp(P))); }
			UE_LOG(LogTemp, Display, TEXT("Ds: %d gobos for the light on smoke"), GGobo.Num());
		}
	}
	const int32* K = GGoboOf.Find(Name); return K ? *K : -1;
}

float ADsLook::GoboMean(int32 No) { return GGobo.IsValidIndex(No) && GGobo[No].Num() ? GGobo[No].Last() / 65535.f : 1.f; }

static float DsGoboAt(int32 G, const FVector& V, bool bSpot, float Tan, float Wide)
{
	if (!GGobo.IsValidIndex(G)) return 1; float U, W, Px;
	if (bSpot) { if (V.X <= 1) return 0; const float K = 0.5f / float(V.X * Tan); U = float(V.Z) * K + 0.5f; W = float(V.Y) * K + 0.5f; Px = Wide * K; }
	else { const FVector N = V.GetSafeNormal(); U = float((FMath::Atan2(N.Y, N.Z) + UE_DOUBLE_PI) / (2 * UE_DOUBLE_PI)); W = float(FMath::Acos(FMath::Clamp(N.X, -1.0, 1.0)) / UE_DOUBLE_PI); Px = Wide / float(FMath::Max(1.0, V.Size()) * UE_DOUBLE_PI); }
	const int32 L = FMath::Clamp(FMath::RoundToInt(FMath::Log2(FMath::Max(1.f, Px * 64))), 0, 6), Sq = 64 >> L; const uint16* P = GGobo[G].GetData(); for (int32 i = 0; i < L; ++i) P += (64 >> i) * (64 >> i);
	const float X = FMath::Clamp(U, 0.f, 1.f) * Sq - 0.5f, Y = FMath::Clamp(W, 0.f, 1.f) * Sq - 0.5f; const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y); const float Fx = X - X0, Fy = Y - Y0;
	auto At = [P, Sq, bSpot](int32 Cx, int32 Cy) { Cx = bSpot ? FMath::Clamp(Cx, 0, Sq - 1) : (Cx + Sq) % Sq; Cy = FMath::Clamp(Cy, 0, Sq - 1); return P[Cy * Sq + Cx] / 65535.f; };
	return FMath::Lerp(FMath::Lerp(At(X0, Y0), At(X0 + 1, Y0), Fx), FMath::Lerp(At(X0, Y0 + 1), At(X0 + 1, Y0 + 1), Fx), Fy);
}

static float DsLampThrough(const ULocalLightComponent* C, int32 Gobo, float Wide, const FVector& To)
{
	float E = 1; const USpotLightComponent* S = Cast<USpotLightComponent>(C);
	if (S) { const float Co = FMath::Cos(FMath::DegreesToRadians(S->OuterConeAngle)), Ci = FMath::Cos(FMath::DegreesToRadians(FMath::Min(S->InnerConeAngle, S->OuterConeAngle - 0.1f))); E = FMath::Square(FMath::Clamp((float(-(To.GetSafeNormal() | C->GetForwardVector())) - Co) / FMath::Max(1e-4f, Ci - Co), 0.f, 1.f)); }
	if (Gobo >= 0 && E > 0) E *= DsGoboAt(Gobo, C->GetComponentTransform().InverseTransformVectorNoScale(-To), S != nullptr, S ? FMath::Tan(FMath::DegreesToRadians(S->OuterConeAngle)) : 1.f, Wide);
	return E;
}

static bool DsLampNow(const ULocalLightComponent* C, float Whole, float Reach, FDsDust::FLight& Q)
{
	const UPointLightComponent* P = Cast<UPointLightComponent>(C); if (!P || !C->IsVisible() || !C->bAffectsWorld) return false;
	Q.I = C->Intensity * (Whole > 0 ? Whole : 1.f);   Q.R = FMath::Max(1.f, Whole > 0 ? Reach : C->AttenuationRadius); Q.Pow = P->bUseInverseSquaredFalloff || Whole > 0 ? 0.f : FMath::Max(0.01f, P->LightFalloffExponent); return true;
}

void ADsLook::Also(ULocalLightComponent* C, float Whole, float Reach, float Fog, float Peak, const TCHAR* Name)
{
	if (!C) return; FLamp N; N.L = C; N.Name = Name; N.Whole = Whole; N.R = Reach; N.I = Peak; N.P = C->GetComponentLocation(); N.Fg = Fog; N.Fog = C->VolumetricScatteringIntensity; N.bOwn = true;
	for (FLamp& L : Lamps) if (L.bOwn && !L.L.IsValid()) { L = N; return; } Lamps.Add(N);
}

static float DsSunShare(const UWorld* W, const FVector& P)
{
	static TMap<FString, TArray<FVector4>> Of; const FString World = Ds::MapName(W); const TArray<FVector4>* L = Of.Find(World);
	if (!L)
	{
		TArray<FVector4>& N = Of.Add(World); TArray<FString> T, A; const FString F = FPaths::ProjectContentDir() / TEXT("Ds/Data/fxsun.txt"); if (FPaths::FileExists(F) && FFileHelper::LoadFileToStringArray(T, *F)) for (const FString& S : T) { A.Reset(); S.ParseIntoArrayWS(A); if (A.Num() > 5 && A[0] == TEXT("S") && A[1] == World) N.Add(FVector4(FCString::Atod(*A[2]), FCString::Atod(*A[3]), FCString::Atod(*A[4]), FCString::Atod(*A[5]))); }
		if (N.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: %d effects of %s know how much sun reaches them"), N.Num(), *World); L = &N;
	}
	float Got = -1; double Far = 3600; for (const FVector4& Q : *L) if (const double D = FVector::DistSquared(FVector(Q), P); D < Far) { Far = D; Got = float(Q.W); }
	return Got;
}

void ADsLook::DustMake(const FBox& B, const FVector& From, FDsDust& O) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DsDustMake);
	UWorld* W = GetWorld(); FCollisionQueryParams Q(NAME_None, false); for (const auto& F : ADsFighter::All()) if (F.IsValid()) Q.AddIgnoredActor(F.Get());
	const FVector Sz = B.GetSize(); const int32 Nn = Sz.GetMax() < 200 ? 1 : 8; O.Wide = float(Sz.GetMax()) / (Nn == 1 ? 1 : 2); O.Box = B; O.N.SetNum(Nn); O.Told = -99; const bool bSun = SunAt(From, O.SunDir, O.SunE); if (!bSun) O.SunE = FVector::ZeroVector; const FVector SkyL = SkyAt(From);

	const FVector Mid = B.GetCenter(); const double Half = Sz.Size() / 2, Cell = Nn == 1 ? Half : Half / 2; TArray<TPair<float, int32>, TInlineAllocator<64>> Near; if (O.bFog) O.Gs = FMath::Clamp(At(From).FDir, 0.f, 0.9f);
	auto Take = [&O](const FLamp& A) { return O.bFog ? FMath::Max(A.Par, A.Fg) : A.Par; };
	for (int32 i = 0; i < Lamps.Num(); ++i) { const FLamp& A = Lamps[i]; const float Tk = Take(A); if (Tk <= 0) continue; const ULocalLightComponent* C = A.L.Get(); if (!C) continue; const double D = FVector::Dist(A.bOwn ? C->GetComponentLocation() : A.P, Mid); if (D < A.R + Half) Near.Add({ A.I * A.Ev * Tk * (A.Whole > 0 ? A.Whole : 1.f) / float(FMath::Max(1.0, FMath::Square(FMath::Max(0.0, D - Half) / 100))), i }); }
	Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& C) { return A.Key > C.Key; }); if (Near.Num() > 40) Near.SetNum(40);
	const float Known = bSun ? DsSunShare(W, From) : -1.f; if (Known >= 0) O.SunE *= Known;
	O.L.Reset(); FDsDust::FLight Day; if (bSun) { Day.K = Day.Fg = 1; Day.At = -O.SunDir; Day.Col = FVector3f(O.SunE); }
	TArray<TPair<float, FDsDust::FLight>, TInlineAllocator<40>> All;
	for (int32 k = 0; k < Nn; ++k)
	{
		FDsDust::FNode& N = O.N[k]; bool bDay = false;
		N.P = Nn == 1 ? Mid : B.Min + Sz * FVector((k & 1) ? 0.75 : 0.25, (k & 2) ? 0.75 : 0.25, (k & 4) ? 0.75 : 0.25);

		FHitResult H; if (W->LineTraceSingleByChannel(H, From, N.P, ECC_Visibility, Q) && !H.bStartPenetrating) N.P = H.Location - (N.P - From).GetSafeNormal() * FMath::Min(15.0, H.Distance * 0.5);
		if (bSun) { bDay = Known >= 0 ? Known > 0 : !W->LineTraceTestByChannel(N.P, N.P - O.SunDir * 40000, ECC_Visibility, Q); if (bDay) Day.Open |= 1u << k; }
		if (FVector A, D; GiAt(N.P, A, D)) { N.G0 = FVector3f(A * (1000.0 * Scale)); N.G1 = FVector3f(D); } else { N.G0 = !bSun || bDay ? FVector3f(SkyL) : FVector3f::ZeroVector; N.G1 = FVector3f::ZeroVector; }
		TArray<TPair<float, int32>, TInlineAllocator<40>> Here; float Sum = 0;
		for (const TPair<float, int32>& C : Near)
		{

			const FLamp& A = Lamps[C.Value]; const ULocalLightComponent* Lc = A.L.Get(); FDsDust::FLight X; X.Lamp = C.Value; if (!DsLampNow(Lc, A.Whole, A.R, X)) continue; if (A.bOwn) X.I = A.I * (A.Whole > 0 ? A.Whole : 1.f);
			const FVector To = Lc->GetComponentLocation() - N.P; const float E = X.I * Take(A) * FDsDust::Fell(X, float(FMath::Square(FMath::Max(0.0, To.Size() - Cell))), 1) * DsLampThrough(Lc, A.bFar ? -1 : A.Gobo, O.Wide, To); if (E > 0) { Here.Add({ E, C.Value }); Sum += E; }
		}
		Here.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& C) { return A.Key > C.Key; }); int32 Got = 0;
		for (const TPair<float, int32>& C : Here)
		{
			if (Got >= 8 || C.Key < Sum * 0.01f) break; const FLamp& A = Lamps[C.Value]; const ULocalLightComponent* Lc = A.L.Get(); bool bOpen = true;
			if (UDsShade::Throws(Lc)) { const FVector To = Lc->GetComponentLocation() - N.P; const double D = To.Size(); if (D > 30) bOpen = !W->LineTraceTestByChannel(N.P, N.P + To * ((D - 20) / D), ECC_Visibility, Q); }
			if (!bOpen) continue; ++Got; TPair<float, FDsDust::FLight>* Is = All.FindByPredicate([&C](const TPair<float, FDsDust::FLight>& X) { return X.Value.Lamp == C.Value; });
			if (!Is) { FDsDust::FLight X; X.Lamp = C.Value; X.Id = A.Id; X.K = A.Par; X.Fg = A.Fg; Is = &All.Add_GetRef({ 0.f, X }); } Is->Key += C.Key; Is->Value.Open |= 1u << k;
		}
	}
	All.Sort([](const TPair<float, FDsDust::FLight>& A, const TPair<float, FDsDust::FLight>& C) { return A.Key > C.Key; });
	if (Day.Open) O.L.Add(Day); for (const TPair<float, FDsDust::FLight>& X : All) if (O.L.Num() < FDsDust::Most) O.L.Add(X.Value);
}

void ADsLook::DustNow(FDsDust& O) const
{
	for (FDsDust::FLight& Q : O.L)
	{
		if (Q.Lamp < 0) { for (int32 k = 0; k < O.N.Num(); ++k) Q.E[k] = (Q.Open >> k) & 1 ? 1.f : 0.f; continue; }

		if (Q.Id && (!Lamps.IsValidIndex(Q.Lamp) || Lamps[Q.Lamp].Id != Q.Id)) { const int32 Nr = Lamps.IndexOfByPredicate([&Q](const FLamp& A) { return A.Id == Q.Id; }); if (Nr == INDEX_NONE) Q.Id = 0; else Q.Lamp = Nr; }
		const ULocalLightComponent* C = Q.Id ? Lamps[Q.Lamp].L.Get() : nullptr; if (!C || !DsLampNow(C, Lamps[Q.Lamp].Whole, Lamps[Q.Lamp].R, Q) || Q.I <= 0) { for (float& E : Q.E) E = 0; continue; }
		const FLinearColor Co = C->GetLightColor(); Q.Col = FVector3f(Co.R, Co.G, Co.B); Q.At = C->GetComponentLocation(); const int32 Gb = Lamps[Q.Lamp].bFar ? -1 : Lamps[Q.Lamp].Gobo;
		for (int32 k = 0; k < O.N.Num(); ++k) Q.E[k] = (Q.Open >> k) & 1 ? DsLampThrough(C, Gb, O.Wide, Q.At - O.N[k].P) : 0.f;
	}
}

bool ADsLook::SunAt(const FVector& P, FVector& Dir, FVector& E) const
{
	if (!Suns.IsValidIndex(SunNow)) return false; const FSun& U = Suns[SunNow]; const FSet S = At(P); Dir = U.Dir.GetSafeNormal();
	const float K = U.Lux * S.Sun * Scale * T(TEXT("sun")) * FMath::Lerp(1.f, U.Mean, FMath::Clamp(S.Gobo * T(TEXT("cloud")), 0.f, 1.f));   E = U.Col * K; return K > 0;
}
