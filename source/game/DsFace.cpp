#include "DsFace.h"
#include "DsCleanBody.h"
#include "DsData.h"
#include "DsTables.h"
#include "Async/Async.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HAL/CriticalSection.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const DsFace::FBook& DsFace::Book()
{
	static const FBook All = []
	{
		FBook B; TArray<FString> R; if (!FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/creator.txt")))) UE_LOG(LogTemp, Error, TEXT("Ds: Data/creator.txt is missing: the creator has nothing to choose from (clean/ds_code.py makes it)"));
		B.Own.Reserve(R.Num() * 5);
		for (const FString& L : R)
		{
			TArray<FString> P; L.ParseIntoArray(P, TEXT("\t"), false); int32 At = 1; auto Next = [&P, &At] { return P.IsValidIndex(At) ? P[At++] : FString(); };
			auto I = [&Next] { return FCString::Atoi(*Next()); }; auto F = [&Next] { return FCString::Atof(*Next()); }; auto V = [&F] { FVector3f X; X.X = F(); X.Y = F(); X.Z = F(); return X; };
			auto W = [&Next, &B]() -> const TCHAR* { FString X = Next(); if (X.IsEmpty()) return TEXT(""); B.Own.Add(MoveTemp(X)); return *B.Own.Last(); };
			if (!P.Num()) continue; const FString& K = P[0];
			if (K == TEXT("part")) { const int32 C = FMath::Clamp(I(), 0, 5); FOpt X; X.Pic = I(); X.Shape = W(); X.Also = W(); X.K = F(); B.Part[C].Add(X); }
			else if (K == TEXT("slide")) { FSlide X; X.Cat = I(); X.Shape = W(); X.Neg = W(); X.Min = F(); X.Max = F(); X.ShowMin = F(); X.ShowMax = F(); X.Step = F(); X.bMenu = I() != 0; X.Also = W(); X.K = F(); X.Label = W(); B.Slide.Add(X); }
			else if (K == TEXT("colour")) { const int32 C = FMath::Clamp(I(), 0, 8); FRange& X = B.Range[C]; X.S0 = F(); X.S1 = F(); X.V0 = F(); X.V1 = F(); }
			else if (K == TEXT("tone")) { FTone X; X.Pic = I(); X.Head[0] = I(); X.Head[1] = I(); X.Tint = V(); B.Tone.Add(X); }
			else if (K == TEXT("hair")) { TArray<FHair>* const To[5] = { &B.Hair, &B.Side, &B.Must, &B.Chin, &B.Teeth }; const int32 C = FMath::Clamp(I(), 0, 4); FHair X; X.Pic = I(); X.Model = W(); X.Hat = W(); X.Helm = W(); X.Mask = W(); X.Alpha = F(); To[C]->Add(X); }
			else if (K == TEXT("brow")) { FBrow X; X.Pic = I(); X.Mask = W(); X.Nml = W(); X.Size = F(); X.Ty = F(); X.Alpha = F(); B.Brow.Add(X); }
			else if (K == TEXT("iris")) { FIris X; X.Pic = I(); X.Tex = W(); X.Nml = W(); X.Size = F(); if (P.IsValidIndex(At + 2)) X.White = V(); B.Iris.Add(X); }
			else if (K == TEXT("decal")) { FDecal X; X.Group = I(); X.Pic = I(); X.Col = W(); X.Nml = W(); X.Rgh = W(); X.Mask = W(); X.Size = F(); X.Ty = F(); X.Alpha = F(); X.NmlK = F(); X.Tint = V(); B.Decal.Add(X); }
			else if (K == TEXT("look"))
			{
				FLook X; X.Pic = I(); for (int32& A : X.Part) A = I(); for (float& A : X.Slide) A = F(); X.Tone = I(); X.Iris = I(); X.ColA = V(); X.ColB = V(); X.Hair = I(); X.Side = I(); X.Must = I(); X.Chin = I(); X.Brow = I(); X.Teeth = I();
				X.HairCol = V(); X.SideCol = V(); X.MustCol = V(); X.ChinCol = V(); X.BrowCol = V(); X.TeethCol = V(); X.SkinTint = V(); for (int32& A : X.Decal) A = I(); for (FVector3f& A : X.DecalAt) A = V(); X.Voice = I(); X.Walk = I(); B.Look.Add(X);
			}
		}
		for (TArray<FOpt>& P : B.Part) P.SetNum(16); B.Slide.SetNum(FDsFace::Slides); B.Tone.SetNum(15); B.Look.SetNum(48); for (TArray<FHair>* H : { &B.Hair, &B.Side, &B.Must, &B.Chin, &B.Teeth }) if (!H->Num()) H->AddDefaulted(); if (!B.Brow.Num()) B.Brow.AddDefaulted(); if (!B.Iris.Num()) B.Iris.AddDefaulted(); if (!B.Decal.Num()) B.Decal.AddDefaulted();
		for (FLook& X : B.Look)
		{
			for (int32& A : X.Part) A = FMath::Clamp(A, 0, 15); X.Tone = FMath::Clamp(X.Tone, 0, 14); X.Iris = FMath::Clamp(X.Iris, 0, B.Iris.Num() - 1); X.Hair = FMath::Clamp(X.Hair, 0, B.Hair.Num() - 1); X.Side = FMath::Clamp(X.Side, 0, B.Side.Num() - 1); X.Must = FMath::Clamp(X.Must, 0, B.Must.Num() - 1); X.Chin = FMath::Clamp(X.Chin, 0, B.Chin.Num() - 1);
			X.Brow = FMath::Clamp(X.Brow, 0, B.Brow.Num() - 1); X.Teeth = FMath::Clamp(X.Teeth, 0, B.Teeth.Num() - 1); for (int32& A : X.Decal) A = FMath::Clamp(A, 0, B.Decal.Num() - 1);
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: creator: %d rows, %d hairs, %d marks for the skin"), R.Num(), B.Hair.Num(), B.Decal.Num()); return B;
	}();
	return All;
}

DsFace::FCover DsFace::Cover(int32 Model, bool bFemale)
{
	static const TMap<FString, FCover> All = [] { TMap<FString, FCover> M; for (const TArray<FString>& R : DsTables::Rows(TEXT("headgear.txt"))) if (R[0] == TEXT("gear") && R.Num() > 4) M.Add(R[1] + R[2], { FCString::Atoi(*R[3]), FCString::Atoi(*R[4]) }); return M; }();
	const FString N = FString::FromInt(Model); for (const TCHAR* S : { bFemale ? TEXT("f") : TEXT("m"), TEXT("a"), bFemale ? TEXT("m") : TEXT("f") }) if (const FCover* C = All.Find(N + S)) return *C; return FCover();
}
const FString* DsFace::Under(const FString& Full, int32 Kind)
{
	static const TMap<FString, TArray<FString>> All = [] { TMap<FString, TArray<FString>> M; for (const TArray<FString>& R : DsTables::Rows(TEXT("headgear.txt"))) if (R[0] == TEXT("under") && R.Num() > 4) M.Add(R[1], { R[1], R[2], R[3], R[4] }); return M; }();
	const TArray<FString>* L = All.Find(Full); return L && L->IsValidIndex(Kind) ? &(*L)[Kind] : nullptr;
}

void FDsFace::Take(int32 Gender, int32 I, int32* Voice, int32* Walk)
{
	Preset = FMath::Clamp(I, 0, 23); const DsFace::FLook& L = DsFace::Book().Look[(Gender ? 24 : 0) + Preset];
	for (int32 K = 0; K < 6; ++K) Part[K] = L.Part[K]; for (int32 K = 0; K < Slides; ++K) Slide[K] = L.Slide[K]; Tone = L.Tone; Iris = L.Iris; Hair = L.Hair; Side = L.Side; Must = L.Must; Chin = L.Chin; Brow = L.Brow; Teeth = L.Teeth; Glow = 0;
	auto H = [](const FVector3f& C) { const FLinearColor X = FLinearColor(C.X, C.Y, C.Z).LinearRGBToHSV(); return FVector3f(X.R, X.G, X.B); };
	Col[IrisA] = H(L.ColA); Col[IrisB] = H(L.ColB); Col[HairC] = H(L.HairCol); Col[SideC] = H(L.SideCol); Col[MustC] = H(L.MustCol); Col[ChinC] = H(L.ChinCol); Col[BrowC] = H(L.BrowCol); Col[TeethC] = H(L.TeethCol); Col[SkinC] = H(L.SkinTint);
	for (int32 K = 0; K < 4; ++K) { Decal[K] = L.Decal[K]; At[K] = L.DecalAt[K]; Turn[K] = 0; } if (Voice) *Voice = L.Voice; if (Walk) *Walk = L.Walk;
}

template<class F> static void Each(FDsFace& V, F&& Do)
{
	for (int32& X : V.Part) Do(X, 0, 15); Do(V.Tone, 0, 14); Do(V.Iris, 0, DsFace::Book().Iris.Num() - 1); Do(V.Hair, 0, DsFace::Book().Hair.Num() - 1); Do(V.Side, 0, DsFace::Book().Side.Num() - 1); Do(V.Must, 0, DsFace::Book().Must.Num() - 1); Do(V.Chin, 0, DsFace::Book().Chin.Num() - 1); Do(V.Brow, 0, DsFace::Book().Brow.Num() - 1); Do(V.Teeth, 0, DsFace::Book().Teeth.Num() - 1); for (int32& X : V.Decal) Do(X, 0, DsFace::Book().Decal.Num() - 1); Do(V.Preset, -1, 23);
	for (float& X : V.Slide) Do(X); Do(V.Glow); for (float& X : V.Turn) Do(X); for (FVector3f& C : V.Col) { Do(C.X); Do(C.Y); Do(C.Z); } for (FVector3f& C : V.At) { Do(C.X); Do(C.Y); Do(C.Z); }
}
struct FDsFaceOut { TArray<FString> L; void operator()(int32& X, int32, int32) { L.Add(FString::FromInt(X)); } void operator()(float& X) { L.Add(FString::SanitizeFloat(FMath::RoundToFloat(X * 10000) / 10000)); } };
struct FDsFaceIn { TArray<FString> L; int32 K = 0; FString Next() { return L.IsValidIndex(K) ? L[K++] : FString(TEXT("0")); } void operator()(int32& X, int32 A, int32 B) { X = FMath::Clamp(FCString::Atoi(*Next()), A, B); } void operator()(float& X) { X = FCString::Atof(*Next()); X = FMath::IsFinite(X) ? FMath::Clamp(X, -360.f, 360.f) : 0.f; } };
FString FDsFace::Text() const { FDsFaceOut O; FDsFace C = *this; Each(C, O); return FString::Join(O.L, TEXT(",")); }
bool FDsFace::Read(const FString& S) { FDsFaceOut N; FDsFace C; Each(C, N); FDsFaceIn R; S.ParseIntoArray(R.L, TEXT(",")); if (R.L.Num() != N.L.Num()) return false; Each(*this, R); return true; }

TMap<FName, float> FDsFace::Shapes(bool bFemale) const
{
	TMap<FName, float> W; auto Put = [&W](const TCHAR* N, float V) { if (*N && V != 0) W.FindOrAdd(FName(N)) += V; };
	for (int32 K = 0; K < 6; ++K) { const DsFace::FOpt& O = DsFace::Book().Part[K][Part[K]]; Put(O.Shape, 1); Put(O.Also, O.K); }
	for (int32 K = 0; K < Slides; ++K) { const DsFace::FSlide& S = DsFace::Book().Slide[K]; const float V = Slide[K]; if (V < 0 && *S.Neg) Put(S.Neg, -V); else Put(S.Shape, V); Put(S.Also, S.K * V); }
	const float Age = Slide[0]; if (float* X = W.Find(TEXT("sculptWeight"))) *X *= 1 - 0.3f * Age; if (bFemale) if (float* X = W.Find(TEXT("sculptAge"))) *X *= 1 - 0.5f * Age;
	for (auto& P : W) P.Value = FMath::Clamp(P.Value, -2.f, 2.f); return W;
}

namespace
{
	struct FFaceSkel { TArray<FName> Bones; TArray<FVector3f> RefT; TArray<FQuat4f> RefQ; TArray<FName> Floats; };
	struct FFaceClip
	{
		FString Key, S; float Fps = 30; int32 N = 0; TArray<int32> Ch, B; TArray<float> Lo, Hi; TArray<uint8> Wz, Qz, Tz;
		bool bDecoded = false, bBad = false; TArray<uint8> W; TArray<int16> Q; TArray<float> T;
		float Len() const { return N > 1 ? (N - 1) / Fps : 0.f; }
	};
	struct FFaceData { TMap<FString, FFaceSkel> Skel; TMap<FString, FFaceClip> Clips; TMap<FString, FString> Voice, Idle, Emote; };

	TFuture<FFaceData*> GFaceLoad; bool GFaceStarted = false;

	FFaceData* LoadFaceData()
	{
		FFaceData* D = new FFaceData(); FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/face_anim.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: face_anim.json missing or broken")); return D; }
		auto NumsI = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, TArray<int32>& Out) { const TArray<TSharedPtr<FJsonValue>>* A; if (O->TryGetArrayField(K, A)) for (const TSharedPtr<FJsonValue>& V : *A) Out.Add((int32)V->AsNumber()); };
		auto NumsF = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, TArray<float>& Out) { const TArray<TSharedPtr<FJsonValue>>* A; if (O->TryGetArrayField(K, A)) for (const TSharedPtr<FJsonValue>& V : *A) Out.Add((float)V->AsNumber()); };
		for (const auto& P : J->GetObjectField(TEXT("skel"))->Values)
		{
			const TSharedPtr<FJsonObject> O = P.Value->AsObject(); FFaceSkel& K = D->Skel.Add(P.Key);
			for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("bones"))) K.Bones.Add(FName(*V->AsString()));
			for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("floats"))) K.Floats.Add(FName(*V->AsString()));
			for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("ref"))) { const TArray<TSharedPtr<FJsonValue>>& R = V->AsArray(); K.RefT.Add(FVector3f((float)R[0]->AsNumber(), (float)R[1]->AsNumber(), (float)R[2]->AsNumber())); K.RefQ.Add(FQuat4f((float)R[3]->AsNumber(), (float)R[4]->AsNumber(), (float)R[5]->AsNumber(), (float)R[6]->AsNumber())); }
		}
		for (const auto& P : J->GetObjectField(TEXT("clips"))->Values)
		{
			const TSharedPtr<FJsonObject> O = P.Value->AsObject(); FFaceClip& C = D->Clips.Add(P.Key); C.Key = P.Key;
			C.S = O->GetStringField(TEXT("s")); C.Fps = (float)FMath::Max(1.0, O->GetNumberField(TEXT("fps"))); C.N = (int32)O->GetNumberField(TEXT("n"));
			NumsI(O, TEXT("ch"), C.Ch); NumsI(O, TEXT("b"), C.B); NumsF(O, TEXT("lo"), C.Lo); NumsF(O, TEXT("hi"), C.Hi);
			for (auto& Z : { MakeTuple(TEXT("w"), &C.Wz), MakeTuple(TEXT("q"), &C.Qz), MakeTuple(TEXT("t"), &C.Tz) }) { const FString V = O->GetStringField(Z.Key); if (V.Len() && !FBase64::Decode(V, *Z.Value)) C.bBad = true; }
		}
		for (const TCHAR* M : { TEXT("voice"), TEXT("idle"), TEXT("emote") })
		{
			TMap<FString, FString>& Out = FCString::Strcmp(M, TEXT("voice")) == 0 ? D->Voice : FCString::Strcmp(M, TEXT("idle")) == 0 ? D->Idle : D->Emote;
			for (const auto& P : J->GetObjectField(M)->Values) Out.Add(P.Key, P.Value->AsString());
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: face clips %d, voice lines with a face %d"), D->Clips.Num(), D->Voice.Num()); return D;
	}

	FFaceData* FaceData() { DsFaceAnim::Warm(); return GFaceLoad.Get(); }

	bool Unpack(const TArray<uint8>& Z, int64 Bytes, void* Out)
	{
		if (Bytes == 0) return true;
		return FCompression::UncompressMemory(NAME_Zlib, Out, Bytes, Z.GetData(), Z.Num());
	}

	bool Decode(FFaceClip& C)
	{
		if (C.bDecoded || C.bBad) return !C.bBad; const int32 NC = C.Ch.Num(), NB = C.B.Num(), N = C.N;
		C.W.SetNumUninitialized(NC * N); C.Q.SetNumUninitialized(NB * 4 * N); C.T.SetNumUninitialized(NB * 3 * N);
		if (!Unpack(C.Wz, C.W.Num(), C.W.GetData()) || !Unpack(C.Qz, C.Q.Num() * 2, C.Q.GetData()) || !Unpack(C.Tz, C.T.Num() * 4, C.T.GetData())) { C.bBad = true; UE_LOG(LogTemp, Warning, TEXT("Ds: face clip %s does not unpack"), *C.Key); return false; }
		for (int32 R = 0; R < NC; ++R) { uint8* P = C.W.GetData() + R * N; for (int32 F = 1; F < N; ++F) P[F] = (uint8)(P[F] + P[F - 1]); }
		for (int32 R = 0; R < NB * 4; ++R) { int16* P = C.Q.GetData() + R * N; for (int32 F = 1; F < N; ++F) P[F] = (int16)(P[F] + P[F - 1]); }
		C.Wz.Empty(); C.Qz.Empty(); C.Tz.Empty(); C.bDecoded = true; return true;
	}

	struct FConv
	{
		float M[3][3] = { {1, 0, 0}, {0, 1, 0}, {0, 0, 1} }; float Sign = 1; float Scale = 100; bool bOk = false;
		FVector3f Mul(const FVector3f& G) const { return FVector3f(M[0][0] * G.X + M[0][1] * G.Y + M[0][2] * G.Z, M[1][0] * G.X + M[1][1] * G.Y + M[1][2] * G.Z, M[2][0] * G.X + M[2][1] * G.Y + M[2][2] * G.Z); }
		float Det() const { return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]); }
	};
	FConv FitConv(const FFaceSkel& K, const USkeletalMesh* Mesh)
	{
		FConv Best; if (!Mesh) return Best; const FReferenceSkeleton& RS = Mesh->GetRefSkeleton(); const TArray<FTransform>& RP = RS.GetRefBonePose();
		TArray<TPair<int32, int32>> Pairs; for (int32 i = 0; i < K.Bones.Num(); ++i) { const int32 U = RS.FindBoneIndex(K.Bones[i]); if (U != INDEX_NONE && K.RefT[i].Size() > 0.002f && RS.GetParentIndex(U) != INDEX_NONE) Pairs.Emplace(i, U); }
		if (Pairs.Num() < 3) return Best; float BestE = TNumericLimits<float>::Max(); const int32 Perm[6][3] = { {0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0} };
		for (const auto& Pm : Perm) for (int32 Sg = 0; Sg < 8; ++Sg)
		{
			FConv C; for (int32 r = 0; r < 3; ++r) for (int32 c = 0; c < 3; ++c) C.M[r][c] = c == Pm[r] ? ((Sg >> r & 1) ? -1.f : 1.f) : 0.f;
			TArray<float> E; for (const auto& P : Pairs) { const FVector3f U(RP[P.Value].GetTranslation()); E.Add((U - C.Mul(K.RefT[P.Key]) * 100.f).Size()); }
			E.Sort(); const float Med = E[E.Num() / 2]; if (Med < BestE) { BestE = Med; Best = C; }
		}
		const float Det = Best.Det();
		float QE[2] = { 0, 0 };
		for (int32 s = 0; s < 2; ++s) { const float Sn = (s ? -1.f : 1.f) * Det; TArray<float> E; for (const auto& P : Pairs) { const FQuat4f G = K.RefQ[P.Key]; const FQuat4f U(RP[P.Value].GetRotation()); const FVector3f V = Best.Mul(FVector3f(G.X, G.Y, G.Z)) * Sn; E.Add(1.f - FMath::Abs(U | FQuat4f(V.X, V.Y, V.Z, G.W).GetNormalized())); } E.Sort(); QE[s] = E[E.Num() / 2]; }
		Best.Sign = (QE[1] < QE[0] ? -1.f : 1.f) * Det; Best.bOk = BestE < 0.5f && FMath::Min(QE[0], QE[1]) < 1e-3f;
		UE_LOG(LogTemp, Display, TEXT("Ds: face bones of %s: axis fit, median error %.3f cm, rotation %.5f, %s"), *Mesh->GetName(), BestE, FMath::Min(QE[0], QE[1]), Best.bOk ? TEXT("used") : TEXT("NOT used"));
		return Best;
	}

	struct FFacePlay
	{
		TWeakObjectPtr<AActor> Who; const AActor* Raw = nullptr; TWeakObjectPtr<USkeletalMeshComponent> Face, Body; FFaceClip* Cur = nullptr; FFaceClip* Rest = nullptr;
		  FFaceClip* Next = nullptr; FFaceClip* Old = nullptr; float OldT = 0, Over = 1; bool bOldLoop = false;
		float T = 0, RestT = 0, W = 0; bool bLoop = false, bEnding = false; TMap<FName, float> Shown; TArray<DsFaceAnim::FBone> Bones; float BoneW = 0;
	};
	TArray<FFacePlay> GPlays; FCriticalSection GBoneLock; TMap<const USkeletalMesh*, FConv> GConv; bool GTicking = false;
	const float Fade = 0.2f;

	USkeletalMeshComponent* FaceOf(AActor* A, USkeletalMeshComponent* Body)
	{
		TArray<USkeletalMeshComponent*> L; A->GetComponents(L);
		for (USkeletalMeshComponent* C : L)
		{
			USkeletalMesh* M = C->GetSkeletalMeshAsset(); if (!M) continue; const FString P = M->GetPathName();
			if (P.StartsWith(TEXT("/Game/Ds/face_talk/"))) return C; if (!P.StartsWith(TEXT("/Game/Ds/face/"))) continue;
			const FString N = M->GetName(); if (USkeletalMesh* X = DsCleanBody::Load<USkeletalMesh>(*FString::Printf(TEXT("/Game/Ds/face_talk/%s/%s.%s"), *N, *N, *N)))
			{
				C->SetSkeletalMesh(X, false); if (Body && Body != C) C->SetLeaderPoseComponent(Body, true);
			}
			return C;
		}
		return nullptr;
	}
	FFacePlay& PlayOf(AActor* A)
	{
		for (FFacePlay& P : GPlays) if (P.Who.Get() == A) return P;
		USkeletalMeshComponent* Body = nullptr; if (ACharacter* C = Cast<ACharacter>(A)) Body = C->GetMesh(); else Body = A->FindComponentByClass<USkeletalMeshComponent>(); USkeletalMeshComponent* Face = FaceOf(A, Body);
		FScopeLock L(&GBoneLock); FFacePlay& P = GPlays.AddDefaulted_GetRef(); P.Who = A; P.Raw = A; P.Face = Face; P.Body = Body; return P;
	}

	void Sample(const FFaceClip& C, const FFaceSkel& K, float T, bool bLoop, TMap<FName, float>& Out, float Wt)
	{
		const float F = FMath::Clamp(T * C.Fps, 0.f, (float)(C.N - 1)); const int32 A = FMath::FloorToInt(F); const int32 B = bLoop ? (A + 1) % C.N : FMath::Min(A + 1, C.N - 1); const float X = F - A;
		for (int32 i = 0; i < C.Ch.Num(); ++i)
		{
			if (!K.Floats.IsValidIndex(C.Ch[i])) continue; const uint8* R = C.W.GetData() + i * C.N; const float U = FMath::Lerp((float)R[A], (float)R[B], X) / 255.f;
			Out.FindOrAdd(K.Floats[C.Ch[i]]) += (C.Lo[i] + (C.Hi[i] - C.Lo[i]) * U) * Wt;
		}
	}
	void SampleBones(const FFaceClip& C, const FFaceSkel& K, const FConv& V, float T, bool bLoop, TMap<FName, FTransform>& Out)
	{
		const float F = FMath::Clamp(T * C.Fps, 0.f, (float)(C.N - 1)); const int32 A = FMath::FloorToInt(F); const int32 B = bLoop ? (A + 1) % C.N : FMath::Min(A + 1, C.N - 1); const float X = F - A;
		for (int32 i = 0; i < C.B.Num(); ++i)
		{
			if (!K.Bones.IsValidIndex(C.B[i])) continue; const int16* Q = C.Q.GetData() + i * 4 * C.N; const float* Tr = C.T.GetData() + i * 3 * C.N;
			const FQuat4f Q0(Q[A], Q[C.N + A], Q[2 * C.N + A], Q[3 * C.N + A]), Q1(Q[B], Q[C.N + B], Q[2 * C.N + B], Q[3 * C.N + B]); const FQuat4f G = FQuat4f::Slerp(Q0.GetNormalized(), Q1.GetNormalized(), X);
			const FVector3f P = FMath::Lerp(FVector3f(Tr[A], Tr[C.N + A], Tr[2 * C.N + A]), FVector3f(Tr[B], Tr[C.N + B], Tr[2 * C.N + B]), X);
			const FVector3f Vq = V.Mul(FVector3f(G.X, G.Y, G.Z)) * V.Sign; const FVector3f Vp = V.Mul(P) * V.Scale;
			Out.Add(K.Bones[C.B[i]], FTransform(FQuat(FQuat4f(Vq.X, Vq.Y, Vq.Z, G.W).GetNormalized()), FVector(Vp)));
		}
	}
	bool TickFaces(float Dt)
	{
		FFaceData* D = GFaceLoad.IsValid() && GFaceLoad.IsReady() ? GFaceLoad.Get() : nullptr; if (!D) return true;
		for (int32 k = GPlays.Num() - 1; k >= 0; --k)
		{
			FFacePlay& P = GPlays[k]; AActor* A = P.Who.Get(); if (!A || (!P.Cur && !P.Rest)) { if (USkeletalMeshComponent* F = P.Face.Get()) for (const auto& S : P.Shown) F->SetMorphTarget(S.Key, 0.f, true);   FScopeLock L(&GBoneLock); GPlays.RemoveAt(k); continue; }
			const bool bPaused = A->GetWorld() && A->GetWorld()->IsPaused(); const float St = bPaused ? 0.f : Dt;
			if (P.Old) { P.OldT += St; if (P.bOldLoop) P.OldT = FMath::Fmod(P.OldT, FMath::Max(0.01f, P.Old->Len())); P.Over += St / Fade; if (P.Over >= 1) { P.Old = nullptr; P.Over = 1; } }
			if (P.Cur && P.Next && P.T + St >= P.Cur->Len()) { P.T = P.T + St - P.Cur->Len(); P.Cur = P.Next; P.Next = nullptr; P.bLoop = true; } else if (P.Cur) P.T += St;
			if (P.Cur && P.bLoop) P.T = FMath::Fmod(P.T, FMath::Max(0.01f, P.Cur->Len()));
			if (P.Cur) { if (!P.bLoop && P.T >= P.Cur->Len()) P.bEnding = true; P.W = P.bEnding ? P.W - St / Fade : FMath::Min(1.f, P.W + St / Fade); if (P.bEnding && P.W <= 0) { P.Cur = nullptr; P.W = 0; P.bEnding = false; } }
			if (P.Rest) P.RestT = FMath::Fmod(P.RestT + St, FMath::Max(0.01f, P.Rest->Len()));
			const FFaceClip* Sk = P.Cur ? P.Cur : P.Rest; const FFaceSkel* K = Sk ? D->Skel.Find(Sk->S) : nullptr; if (!K) continue;
			if (P.Face.IsStale()) { P.Face = FaceOf(A, P.Body.Get()); P.Shown.Reset(); }
			USkeletalMeshComponent* F = P.Face.Get(); const bool bSeen = (F && F->WasRecentlyRendered(0.5f)) || (P.Body.IsValid() && P.Body->WasRecentlyRendered(0.5f)); if (!bSeen && !P.Cur) continue;
			TMap<FName, float> V; const float Wc = P.Cur ? FMath::SmoothStep(0.f, 1.f, FMath::Clamp(P.W, 0.f, 1.f)) : 0.f;
			if (P.Rest && P.Rest->S == Sk->S) Sample(*P.Rest, *K, P.RestT, true, V, 1 - Wc); const float Ov = P.Old && P.Old->S == Sk->S ? FMath::SmoothStep(0.f, 1.f, FMath::Clamp(P.Over, 0.f, 1.f)) : 1.f; if (P.Cur) Sample(*P.Cur, *K, FMath::Min(P.T, P.Cur->Len()), P.bLoop, V, Wc * Ov); if (Ov < 1) Sample(*P.Old, *K, FMath::Min(P.OldT, P.Old->Len()), P.bOldLoop, V, Wc * (1 - Ov));
			if (F) { for (auto& S : P.Shown) if (!V.Contains(S.Key)) F->SetMorphTarget(S.Key, 0.f, true); for (const auto& S : V) F->SetMorphTarget(S.Key, S.Value, false); P.Shown = V; }

			TMap<FName, FTransform> Bt; const USkeletalMesh* BM = P.Body.IsValid() ? P.Body->GetSkeletalMeshAsset() : nullptr; FConv* Cv = BM ? GConv.Find(BM) : nullptr; if (BM && !Cv) Cv = &GConv.Add(BM, FitConv(*K, BM));
			if (Cv && Cv->bOk) { if (P.Rest && P.Rest->S == Sk->S) SampleBones(*P.Rest, *K, *Cv, P.RestT, true, Bt); if (P.Cur && Wc > 0.5f) SampleBones(*P.Cur, *K, *Cv, FMath::Min(P.T, P.Cur->Len()), P.bLoop, Bt); }
			FScopeLock L(&GBoneLock); P.Bones.Reset(); for (const auto& B : Bt) P.Bones.Add({ B.Key, B.Value }); P.BoneW = P.Cur ? FMath::Max(Wc, P.Rest ? 1.f : 0.f) : 1.f;
		}
		return true;
	}
	bool Start(AActor* Who, FFaceClip* C, bool bLoop, bool bRest)
	{
		if (!Who || !C || !Decode(*C)) return false;
		if (!GTicking) { GTicking = true; FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickFaces)); }
		FFacePlay& P = PlayOf(Who);
		if (bRest) { if (P.Rest != C) { P.Rest = C; P.RestT = 0; } return true; }
		P.Cur = C; P.T = 0; P.bLoop = bLoop; P.bEnding = false; P.Next = P.Old = nullptr; P.Over = 1; return true;
	}
	FString SpeakerOf(const FString& Key)
	{
		TArray<FString> S; Key.ParseIntoArray(S, TEXT("/")); if (S.Num() < 3 || S[1] != TEXT("dialogue")) return FString();
		return S[0] + TEXT("/") + (S.Num() > 3 ? S[2] : S[0]);
	}
}

void DsFaceAnim::Warm()
{
	if (GFaceStarted) return; GFaceStarted = true; GFaceLoad = Async(EAsyncExecution::ThreadPool, &LoadFaceData);
}

bool DsFaceAnim::Say(AActor* Who, const FString& Voice)
{
	FFaceData* D = FaceData(); const FString Stem = FPaths::GetBaseFilename(Voice); const FString* K = D->Voice.Find(Stem); FFaceClip* C = K ? D->Clips.Find(*K) : nullptr; if (!C) return false;
	const FString Sp = SpeakerOf(*K); if (const FString* I = Sp.IsEmpty() ? nullptr : D->Idle.Find(Sp)) Start(Who, D->Clips.Find(*I), true, true);
	return Start(Who, C, false, false);
}

bool DsFaceAnim::Play(AActor* Who, const FString& Key, bool bLoop)
{
	FFaceData* D = FaceData(); FFaceClip* C = D->Clips.Find(Key); if (!C) if (const FString* K = D->Emote.Find(Key)) C = D->Clips.Find(*K); return Start(Who, C, bLoop, false);
}

bool DsFaceAnim::Idle(AActor* Who, const FString& Speaker)
{
	FFaceData* D = FaceData(); const FString* K = D->Idle.Find(Speaker); return K && Start(Who, D->Clips.Find(*K), true, true);
}

bool DsFaceAnim::Chain(AActor* Who, const FString& First, const FString& Then)
{
	FFaceData* D = FaceData(); auto Get = [D](const FString& K) -> FFaceClip* { if (K.IsEmpty()) return nullptr; if (FFaceClip* C = D->Clips.Find(K)) return C; const FString* E = D->Emote.Find(K); return E ? D->Clips.Find(*E) : nullptr; };
	FFaceClip* A = Get(First); FFaceClip* B = Get(Then); if (!Who || !A || !Decode(*A) || (B && !Decode(*B))) return false;
	FFaceClip* Was = nullptr; float WasT = 0; bool bWasLoop = false; for (const FFacePlay& P : GPlays) if (P.Who.Get() == Who && P.Cur) { Was = P.Cur; WasT = P.T; bWasLoop = P.bLoop; }
	if (!Start(Who, A, false, false)) return false; FFacePlay& P = PlayOf(Who); P.Next = B; if (Was) { P.Old = Was; P.OldT = WasT; P.bOldLoop = bWasLoop; P.Over = 0; } return true;
}

void DsFaceAnim::Stop(AActor* Who) { for (FFacePlay& P : GPlays) if (P.Who.Get() == Who && P.Cur) P.bEnding = true; }

bool DsFaceAnim::Bones(const AActor* Who, TArray<FBone>& Out, float& Weight)
{
	FScopeLock L(&GBoneLock); for (const FFacePlay& P : GPlays) if (P.Raw == Who && P.Bones.Num()) { Out = P.Bones; Weight = P.BoneW; return Weight > 0.001f; } return false;
}

namespace
{

	struct FRidePush { int32 Joint = 0; FVector3f Move = FVector3f::ZeroVector, Turn = FVector3f::ZeroVector; };
	struct FRideTable { TMap<FName, int32> Joint; TArray<FVector3f> Rest; TMap<FName, TArray<FRidePush>> Shape; };
	TFuture<FRideTable*> GRideLoad; bool GRideStarted = false;
	TAutoConsoleVariable<int32> CVarFaceRide(TEXT("ds.FaceRide"), 1, TEXT("1 = teeth, beards and moustaches ride on the shaped, moving face as in the original; 0 = they stay under the head (for comparison; from the next change of clothes)"));

	FRideTable* LoadRide()
	{
		FRideTable* T = new FRideTable[2]; TArray<FString> L, W; if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/face_ride.txt")))) { UE_LOG(LogTemp, Warning, TEXT("Ds: face_ride.txt is missing")); return T; }

		auto Axes = [&W](int32 I) { return FVector3f(FCString::Atof(*W[I]), FCString::Atof(*W[I + 2]), FCString::Atof(*W[I + 1])); }; int32 At = 0, J = -1;
		for (const FString& S : L)
		{
			if (S.StartsWith(TEXT("J "))) { if (S.ParseIntoArrayWS(W) < 6) { J = -1; continue; } At = W[1] == TEXT("f") ? 1 : 0; J = T[At].Rest.Add(Axes(3) * 100.f); T[At].Joint.Add(FName(*W[2]), J); }
			else if (J >= 0 && S.StartsWith(TEXT("S "))) { if (S.ParseIntoArrayWS(W) < 8) continue; T[At].Shape.FindOrAdd(FName(*W[1])).Add({ J, Axes(2) * 0.001f, Axes(5) * FMath::DegreesToRadians(-0.01f) }); }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: joints that ride on the face: %d and %d, moved by %d and %d shapes"), T[0].Rest.Num(), T[1].Rest.Num(), T[0].Shape.Num(), T[1].Shape.Num()); return T;
	}
	const FRideTable* RideTable() { DsFaceRide::Warm(); return GRideLoad.Get(); }
}

void DsFaceRide::Warm() { if (!GRideStarted) { GRideStarted = true; GRideLoad = Async(EAsyncExecution::ThreadPool, &LoadRide); } }

bool DsFaceRide::Has(const USkeletalMesh* M)
{
	if (!M || !CVarFaceRide.GetValueOnGameThread()) return false; const TMap<FName, int32>& J = RideTable()[0].Joint; const FReferenceSkeleton& R = M->GetRefSkeleton(); for (int32 i = 0; i < R.GetNum(); ++i) if (J.Contains(R.GetBoneName(i))) return true; return false;
}

void DsFaceRide::Place(FPart& P, const USkeletalMesh* M, const USkeletalMeshComponent* Face, bool bFemale)
{
	if (!M || !Face) return; const FRideTable& T = RideTable()[bFemale ? 1 : 0];
	if (P.Mesh != M || P.bFemale != bFemale)
	{
		P = FPart(); P.Mesh = M; P.bFemale = bFemale; const FReferenceSkeleton& R = M->GetRefSkeleton(); const TArray<FTransform>& L = R.GetRefBonePose(); TArray<FTransform> C; C.SetNum(R.GetNum()); float Off = 0;
		for (int32 i = 0; i < R.GetNum(); ++i)
		{
			const int32 Pa = R.GetParentIndex(i); C[i] = Pa >= 0 ? L[i] * C[Pa] : L[i]; const int32* J = T.Joint.Find(R.GetBoneName(i)); if (!J) continue;
			FRider& X = P.Riders.AddDefaulted_GetRef(); X.Bone = i; X.Joint = *J; X.Rest = C[i]; X.Up = Pa >= 0 ? C[Pa] : FTransform::Identity; Off = FMath::Max(Off, (float)FVector::Dist(C[i].GetLocation(), FVector(T.Rest[*J])));
		}

		UE_LOG(LogTemp, Display, TEXT("Ds: %s has %d joints on the face, at most %.3f cm from the table%s"), *M->GetName(), P.Riders.Num(), Off, Off > 0.1f ? TEXT(": NOT used") : TEXT("")); if (Off > 0.1f) P.Riders.Reset();
	}
	const TMap<FName, float>& W = Face->GetMorphTargetCurves(); uint32 Sum = 1; for (const auto& S : W) if (S.Value != 0) Sum = HashCombineFast(Sum, HashCombineFast(GetTypeHash(S.Key), GetTypeHash(S.Value))); if (Sum == P.Sum) return; P.Sum = Sum;
	TArray<FVector3f, TInlineAllocator<64>> Mv, Tn; Mv.SetNumZeroed(T.Rest.Num()); Tn.SetNumZeroed(T.Rest.Num());
	for (const auto& S : W) if (S.Value != 0) if (const TArray<FRidePush>* L = T.Shape.Find(S.Key)) for (const FRidePush& X : *L) { Mv[X.Joint] += X.Move * S.Value; Tn[X.Joint] += X.Turn * S.Value; }
	for (const FRider& X : P.Riders)
	{
		const FVector A(Tn[X.Joint]); const double Size = A.Size(); const FQuat Q = Size > 1e-6 ? FQuat(A / Size, Size) : FQuat::Identity;
		P.Local.Add(X.Bone, FTransform(Q * X.Rest.GetRotation(), X.Rest.GetLocation() + FVector(Mv[X.Joint]), X.Rest.GetScale3D()).GetRelativeTransform(X.Up));
	}
}
