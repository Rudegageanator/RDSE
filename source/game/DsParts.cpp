#include "DsParts.h"
#include "DsCleanLevel.h"
#include "DsCleanLib.h"
#include "DsData.h"
#include "DsFogPage.h"
#include "DsPieces.h"
#include "DsWorld.h"
#include "EngineUtils.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DecalActor.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	struct FPartPlace { FString In, Other; FVector P; };
	struct FPartDoor { FString World, A, B; FVector P; };
	struct FPartFile { TMap<FString, TArray<FString>> Names; TMap<FString, TArray<int32>> Ends; TArray<FPartDoor> Doors; TMap<FName, TArray<FPartPlace>> Shared, Far; };
	const FPartFile& PartFile()
	{
		static FPartFile F; static bool bRead = false; if (bRead) return F; bRead = true;
		TArray<FString> L, W; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/parts.txt")));
		for (const FString& S : L)
		{
			W.Reset(); S.ParseIntoArrayWS(W); if (W.Num() < 5) continue; auto D = [&W](int32 i) { return FCString::Atod(*W[i]); }; const FString& K = W[0];
			if (K == TEXT("N")) { F.Names.FindOrAdd(W[1]).Add(W[2]); F.Ends.FindOrAdd(W[1]).Add(FCString::Atoi(*W[4])); }
			else if (K == TEXT("B") && W.Num() > 6) F.Doors.Add({ W[1], W[2], W[3], FVector(D(4), D(5), D(6)) });
			else if (K == TEXT("S") && W.Num() > 6) F.Shared.FindOrAdd(FName(*W[2])).Add({ W[1], W[6], FVector(D(3), D(4), D(5)) });
			else if (K == TEXT("V") && W.Num() > 5) F.Far.FindOrAdd(FName(*W[2])).Add({ W[1], FString(), FVector(D(3), D(4), D(5)) });
		}
		return F;
	}
	const double Cell = 500, Reach = 6000, Leave = 7500;
	FIntPoint CellOf(double X, double Y) { return FIntPoint(FMath::FloorToInt32(X / Cell), FMath::FloorToInt32(Y / Cell)); }
	bool OnTop(const FDsMapData& M, int32 I, const FVector& P, double& Z)
	{
		const FDsMapData::FTri& T = M.Tri[I]; const FVector A(M.V[T.I[0]]), B(M.V[T.I[1]]), C(M.V[T.I[2]]); const double D = (B.Y - C.Y) * (A.X - C.X) + (C.X - B.X) * (A.Y - C.Y); if (FMath::Abs(D) < 1e-6) return false;
		const double U = ((B.Y - C.Y) * (P.X - C.X) + (C.X - B.X) * (P.Y - C.Y)) / D, V = ((C.Y - A.Y) * (P.X - C.X) + (A.X - C.X) * (P.Y - C.Y)) / D, W = 1 - U - V; const double E = -0.02; if (U < E || V < E || W < E) return false;
		Z = U * A.Z + V * B.Z + W * C.Z; return true;
	}
}

TStatId UDsParts::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsParts, STATGROUP_Tickables); }

void UDsParts::Collect()
{
	UWorld* W = GetWorld(); const FString World = Ds::MapName(W); const FPartFile& F = PartFile(); const TArray<FString>* N = F.Names.Find(World); const FDsMapData* M = Ds::Maps.Find(World);
	if (FParse::Param(FCommandLine::Get(), TEXT("AllParts"))) { bNone = true; return; }
	const double T0 = FPlatformTime::Seconds(); bParts = N && M && M->Tri.Num(); if (bParts) { Names = *N; Ends = F.Ends[World]; if (Ends.Last() != M->Tri.Num()) { UE_LOG(LogTemp, Error, TEXT("Ds: parts.txt is older than the walking mesh of %s (tools/parts.py): the parts are not told apart"), *World); bParts = false; } }
	if (!bParts) { Names = { World }; Ends.Reset(); if (!Rooms()) { Names.Reset(); bNone = true; return; } } else Rooms();
	if (bParts) for (int32 i = 0; i < M->Tri.Num(); ++i)
	{
		const FVector A(M->V[M->Tri[i].I[0]]), B(M->V[M->Tri[i].I[1]]), C(M->V[M->Tri[i].I[2]]); const FIntPoint Lo = CellOf(FMath::Min3(A.X, B.X, C.X), FMath::Min3(A.Y, B.Y, C.Y)), Hi = CellOf(FMath::Max3(A.X, B.X, C.X), FMath::Max3(A.Y, B.Y, C.Y));
		for (int32 x = Lo.X; x <= Hi.X; ++x) for (int32 y = Lo.Y; y <= Hi.Y; ++y) Net.FindOrAdd(FIntPoint(x, y)).Add(i);
	}
	if (bParts) for (const FPartDoor& D : F.Doors) if (D.World == World) { const int32 a = Names.IndexOfByKey(D.A), b = Names.IndexOfByKey(D.B); if (a >= 0 && b >= 0) { FDoor X; X.A = a; X.B = b; X.P = D.P; Ways(X); Doors.Add(MoveTemp(X)); } }
	TArray<int32> Num; Num.Init(0, Names.Num()); int32 Far = 0, Both = 0, NoRoom = 0, Dcl = 0, Rgh = 0;
	for (ULevel* L : W->GetLevels())
	{
		TArray<FString> S; if (!L) continue; L->GetOutermost()->GetName().ParseIntoArray(S, TEXT("/")); if (S.Num() < 3) continue; const int32 k = Names.IndexOfByKey(S[1]); if (k < 0) continue; const bool bFar = S[2].Contains(TEXT("_Vista")), bMain = L == W->PersistentLevel;
		for (AActor* A : L->Actors)
		{

			if (ADecalActor* Da = Cast<ADecalActor>(A)) if (UDecalComponent* Dc = bRooms == 1 && (!bMain || Da->IsNetStartupActor() || DsCleanLevel::Of(Da)) ? Da->GetDecal() : nullptr)
			{
				FPiece P; P.D = Dc; P.At = Dc->GetComponentLocation(); P.R = 100; Find(DecalRows, FName(), P.At, 9, P.Rooms); if (!P.Rooms.Num() || Dc->bHiddenInGame) continue; P.In = 1u << k; Pieces.Add(P); ++Dcl; continue;
			}
			AStaticMeshActor* Q = Cast<AStaticMeshActor>(A); UStaticMeshComponent* C = Q ? Q->GetStaticMeshComponent() : nullptr; const UStaticMesh* Me = C ? C->GetStaticMesh() : nullptr; if (!Me || C->bHiddenInGame || (bMain && !Q->IsNetStartupActor() && !DsCleanLevel::Of(Q))) continue;
			if (!C->IsVisible()) { bool bKid = false; for (const USceneComponent* X : C->GetAttachChildren()) if (X && X->IsVisible() && !X->bHiddenInGame) { bKid = true; break; } if (!bKid) continue; }
			if (C->ComponentHasTag(TEXT("sky"))) continue;
			FPiece P; P.C = C; P.At = C->Bounds.Origin; P.R = float(C->Bounds.SphereRadius); P.In = 1u << k; P.bFar = bFar; const FVector At = C->GetComponentLocation();
			if (const TArray<FPartPlace>* R = F.Shared.Find(UDsPieces::Named(Me))) for (const FPartPlace& X : *R) if (X.In == Names[k] && FVector::DistSquared(X.P, At) < 4) if (const int32 o = Names.IndexOfByKey(X.Other); o >= 0) { P.In |= 1u << o; ++Both; }
			if (!bFar) if (const TArray<FPartPlace>* R = F.Far.Find(UDsPieces::Named(Me))) for (const FPartPlace& X : *R) if (X.In == Names[k] && FVector::DistSquared(X.P, At) < 4) { P.bFar = true; break; }
			if (bRooms == 1) { Find(Placed, UDsPieces::Named(Me), At, 4, P.Rooms); if (!P.Rooms.Num()) for (const FName& G : Q->Tags) if (const int32 r = RoomNames.IndexOfByKey(G.ToString()); r >= 0) P.Rooms.Add(int16(r)); if (!P.Rooms.Num()) ++NoRoom; else if (RoomNames[P.Rooms[0]].EndsWith(TEXT("_low"))) { P.bRough = true; ++Rgh; } }
			++Num[k]; Far += P.bFar; Pieces.Add(P);
		}
	}

	int32 Beds = 0; for (TActorIterator<ADsWorld> I(W); I; ++I) { TArray<UInstancedStaticMeshComponent*> L; I->GetComponents(L); for (UInstancedStaticMeshComponent* C : L) for (const FName& G : C->ComponentTags) if (const int32 k = Names.IndexOfByKey(G.ToString()); k >= 0 && !C->bHiddenInGame) { FPiece P; P.C = C; P.At = C->Bounds.Origin; P.R = float(C->Bounds.SphereRadius); P.In = 1u << k; if (bRooms == 1) for (const FName& H : C->ComponentTags) if (const int32 r = RoomNames.IndexOfByKey(H.ToString()); r >= 0) P.Rooms.AddUnique(int16(r)); Pieces.Add(P); ++Beds; break; } }
	bRough = Rgh > 0; if (bRooms == 1) UE_LOG(LogTemp, Display, TEXT("Ds: the original's rooms: %d rooms, %d zones, %d maps; %d pieces without a room, %d decals, %d pieces of rough rooms"), RoomNames.Num(), ZoneNames.Num(), ZoneMaps.Num(), NoRoom, Dcl, Rgh);
	FString T; for (int32 k = 0; k < Names.Num(); ++k) T += FString::Printf(TEXT("%s%s %d"), k ? TEXT(", ") : TEXT(""), *Names[k], Num[k]);
	UE_LOG(LogTemp, Display, TEXT("Ds: pieces of the parts: %s; %d far scenery, %d shared, %d beds of plants and stones, %d places where parts meet, %.2f s"), *T, Far, Both, Beds, Doors.Num(), FPlatformTime::Seconds() - T0);
}

void UDsParts::Ways(FDoor& D) const
{

	const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); if (!M) return; D.Walk.Init(1e18f, M->Tri.Num()); typedef TPair<float, int32> FStep; const auto Less = [](const FStep& a, const FStep& b) { return a.Key < b.Key; }; TArray<FStep> H;
	for (const int32 k : { D.A, D.B })
	{
		const int32 Lo = k ? Ends[k - 1] : 0; TArray<double> Off; double Min = 1e30;
		for (int32 i = Lo; i < Ends[k]; ++i) { Off.Add(FVector::Dist(D.P, Ds::OnTri(*M, i, D.P))); Min = FMath::Min(Min, Off.Last()); }
		for (int32 i = Lo; i < Ends[k]; ++i) if (Off[i - Lo] < FMath::Max(300.0, Min + 50)) { D.Walk[i] = float(FVector::Dist(D.P, M->Mid[i])); H.HeapPush(FStep(D.Walk[i], i), Less); }
	}
	while (H.Num())
	{
		FStep S; H.HeapPop(S, Less, EAllowShrinking::No); if (S.Key > D.Walk[S.Value] || S.Key > Leave * 2) continue;
		for (const int32 n : M->Tri[S.Value].N) if (M->Tri.IsValidIndex(n)) { const float E = S.Key + float(FVector::Dist(M->Mid[S.Value], M->Mid[n])); if (E < D.Walk[n]) { D.Walk[n] = E; H.HeapPush(FStep(E, n), Less); } }
	}
}

int32 UDsParts::TriAt(const FVector& P, bool bEye, bool bAny) const
{
	const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); if (!M) return -1; int32 Best = -1; double Bz = 1e9;

	if (const TArray<int32>* T = Net.Find(CellOf(P.X, P.Y))) for (int32 i : *T) { double Z; if (!OnTop(*M, i, P, Z)) continue; const double D = P.Z - Z; if (D < -100 || D > (bEye ? 3000 : 250)) continue; const int32 k = Of(i); const double S = FMath::Abs(D) - (k == Cur ? 80 : 0); if (S < Bz) { Bz = S; Best = i; } }
	if (Best >= 0 || !bAny) return Best;
	double Bd = 1e30; int32 At = -1; for (int32 i = 0; i < M->Mid.Num(); ++i) { const double D = FVector::DistSquared(P, M->Mid[i]); if (D < Bd) { Bd = D; At = i; } } return At;
}

void UDsParts::Choose(const FVector& P, const FVector& Fw)
{
	Todo.Reset(); const bool bZone = Zone >= 0 && Every == 0; if (Cur < 0 && !bZone && !Every) return; TArray<double> D2; D2.SetNumUninitialized(Pieces.Num());

	uint32 Near = 0; if (bZone) for (int32 r = 0; r < On.Num(); ++r) if (On[r] && !RoomNames[r].Contains(TEXT("vista")) && !RoomNames[r].EndsWith(TEXT("_low"))) if (const int32 k = Names.IndexOfByKey(RoomParts[r]); k >= 0) Near |= 1u << k;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece& X = Pieces[i]; bool b = false; const FVector To = X.At - P; D2[i] = To.SizeSquared() / FMath::Square(double(X.R) + 1) * ((To | Fw) < -X.R ? 25 : 1);
		if (bZone && X.Rooms.Num()) { for (const int16 r : X.Rooms) if (On[r]) { b = true; break; } }
		else if (X.bRough) b = false;
		else if (bZone && X.In && !X.D.IsValid() && Cast<UInstancedStaticMeshComponent>(X.C.Get())) b = (X.In & Near) != 0;
		else if (Cur < 0) b = true;
		else
		{
			b = ((X.In >> Cur) & 1) != 0 || Every == 2 || (Every == 1 && !X.bFar);
			if (!b && !X.bFar) for (const FDoor& D : Doors) if (D.bOpen && ((X.In >> (D.A == Cur ? D.B : D.A)) & 1) && FVector::DistSquared(X.At, D.P) < FMath::Square(Reach + X.R)) { b = true; break; }
		}
		X.bWant = b; if (b == X.bOff) Todo.Add(i);
	}

	Todo.Sort([&D2, this](int32 A, int32 B) { const bool a = Pieces[A].bWant, b = Pieces[B].bWant; return a != b ? !a : D2[A] > D2[B]; });
}

void UDsParts::Find(const TMap<FName, TArray<FRow>>& M, const FName& K, const FVector& P, double Near2, TArray<int16, TInlineAllocator<2>>& Out)
{
	if (const TArray<FRow>* R = M.Find(K)) for (const FRow& X : *R) if (FVector::DistSquared(X.P, P) < Near2) Out.AddUnique(X.Room);
}

bool UDsParts::Rooms()
{
	if (bRooms >= 0) return bRooms == 1; bRooms = 0; TArray<uint8> B; const FString World = Ds::MapName(GetWorld()); if (FParse::Param(FCommandLine::Get(), TEXT("NoRooms")) || !FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("rooms_") + World + TEXT(".bin"))), FILEREAD_Silent) || B.Num() < 16 || FMemory::Memcmp(B.GetData(), "DSR1", 4)) return false;
	const uint8* D = B.GetData(); int64 O = 4; const int64 Size = B.Num(); bool bBad = false; auto Take = [&](void* To, int64 L) { if (O + L > Size) { bBad = true; FMemory::Memzero(To, L); return; } FMemory::Memcpy(To, D + O, L); O += L; };
	auto U32 = [&]() { uint32 V; Take(&V, 4); return V; }; auto F32 = [&]() { float V; Take(&V, 4); return V; }; auto Str = [&]() { uint8 L = 0; Take(&L, 1); if (O + L > Size) { bBad = true; return FString(); } const FString S = FString::ConstructFromPtrSize((const ANSICHAR*)(D + O), L); O += L; return S; }; auto Vec = [&]() { const float a = F32(), b = F32(), c = F32(); return FVector(a, b, c); };
	for (uint32 n = U32(); n && !bBad; --n) { RoomNames.Add(Str()); RoomParts.Add(Str()); }
	const uint32 Nz = U32(), Nw = U32(); auto Bits = [&]() { TArray<uint32> V; for (uint32 i = 0; i < Nw && !bBad; ++i) V.Add(U32()); return V; }; for (uint32 i = 0; i < Nz && !bBad; ++i) { ZoneNames.Add(Str()); Full.Add(Bits()); Rough.Add(Bits()); }
	for (uint32 n = U32(); n && !bBad; --n) { uint16 V[2]; Take(V, 4); Stands.Add({ V[0], V[1] }); }
	for (uint32 n = U32(); n && !bBad; --n) { FZoneMap M; M.Name = Str(); M.Group = Str(); M.When = Str(); M.Prio = F32(); M.O = Vec(); M.X = Vec(); M.Y = Vec(); M.Z = Vec(); M.H = Vec(); M.Zone = int32(U32()); M.Pic = int32(U32()); ZoneMaps.Add(M); }
	for (uint32 n = U32(); n && !bBad; --n) { FZonePic P; P.W = int32(U32()); P.H = int32(U32()); if (P.W < 1 || P.H < 1 || P.W > 4096 || P.H > 4096) { bBad = true; break; } P.Px.SetNumUninitialized(P.W * P.H); Take(P.Px.GetData(), P.Px.Num()); ZonePics.Add(MoveTemp(P)); }
	for (TMap<FName, TArray<FRow>>* M : { &Placed, &LampRows, &DecalRows, &FogRows, &FxRows })
	{
		if (M == &FxRows && O >= Size) break;
		TArray<FName> Nm; for (uint32 n = U32(); n && !bBad; --n) Nm.Add(FName(*Str())); for (uint32 n = U32(); n && !bBad; --n) { const uint32 k = U32(); FRow R; R.P = Vec(); uint16 V[2]; Take(V, 4); R.Room = int16(V[0]); if (!Nm.IsValidIndex(k) || !RoomNames.IsValidIndex(R.Room)) { bBad = true; break; } M->FindOrAdd(M == &DecalRows ? FName() : Nm[k]).Add(R); }
	}
	if (bBad) { UE_LOG(LogTemp, Error, TEXT("Ds: rooms_%s.bin cannot be read (tools/rooms.py)"), *World); RoomNames.Reset(); ZoneMaps.Reset(); Placed.Reset(); LampRows.Reset(); DecalRows.Reset(); FogRows.Reset(); FxRows.Reset(); return false; }
	bRooms = 1; return true;
}

int32 UDsParts::RoomOfLamp(const FString& Lamp, const FVector& P)
{
	if (!Rooms() || Lamp.IsEmpty()) return -1; TArray<int16, TInlineAllocator<2>> R; Find(LampRows, FName(*Lamp), P, 9, R); return Next(R, Lamp, P, Asked);
}

int32 UDsParts::Next(const TArray<int16, TInlineAllocator<2>>& R, const FString& Name, const FVector& P, TMap<FString, int32>& Asked)
{
	if (R.Num() < 2) return R.Num() ? R[0] : -1; int32& n = Asked.FindOrAdd(FString::Printf(TEXT("%s %d %d %d"), *Name, FMath::RoundToInt(P.X / 8), FMath::RoundToInt(P.Y / 8), FMath::RoundToInt(P.Z / 8)), 0); return R[n++ % R.Num()];
}

int32 UDsParts::RoomOfFog(const FString& Box, const FVector& P)
{
	if (!Rooms() || Box.IsEmpty()) return -1; TArray<int16, TInlineAllocator<2>> R; Find(FogRows, FName(*Box), P, 9, R); return Next(R, Box, P, Asked);
}

void UDsParts::RoomsOfFx(const FString& Kit, const FVector& P, TArray<int16, TInlineAllocator<2>>& Out) { if (Rooms() && FxRows.Num()) Find(FxRows, FName(*Kit), P, 9, Out); }

int32 UDsParts::ZoneAt(const FVector& Eye) const
{

	for (const FZoneMap& M : ZoneMaps)
	{
		if (!M.When.IsEmpty() && M.When != Group) continue; const FVector Q = Eye - M.O; const double x = Q | M.X, y = Q | M.Y, z = Q | M.Z; if (FMath::Abs(x) > M.H.X || FMath::Abs(y) > M.H.Y || FMath::Abs(z) > M.H.Z) continue;
		if (M.Pic < 0) return M.Zone; if (!ZonePics.IsValidIndex(M.Pic)) continue; const FZonePic& P = ZonePics[M.Pic];
		const int32 c = FMath::Clamp(int32((1 - (x / M.H.X + 1) / 2) * P.W), 0, P.W - 1), r = FMath::Clamp(int32((1 - (z / M.H.Z + 1) / 2) * P.H), 0, P.H - 1); const uint8 k = P.Px[r * P.W + c]; if (k != 255) return k;
	}
	return -1;
}

void UDsParts::Force(const FString& Name) { if (Name.IsEmpty()) { Forced = -1; return; } if (Rooms()) if (const int32 z = ZoneNames.IndexOfByKey(Name); z >= 0) Forced = z; }

void UDsParts::Enter(int32 Z)
{
	Zone = Z; ++Turn; On.Init(false, RoomNames.Num()); auto Has = [](const TArray<uint32>& V, int32 r) { return V.IsValidIndex(r / 32) && ((V[r / 32] >> (r % 32)) & 1); }; if (Z < 0) return;
	for (int32 r = 0; r < On.Num(); ++r) if (Has(Full[Z], r)) On[r] = true;

	for (const TPair<int32, int32>& S : Stands) if (Has(Rough[Z], S.Key)) { if (bRough) On[S.Key] = true; else if (On.IsValidIndex(S.Value)) On[S.Value] = true; }
}

void UDsParts::Put(int32 I, bool bOff)
{
	FPiece& P = Pieces[I]; if (P.bOff == bOff) return; P.bOff = bOff; if (UDecalComponent* Dc = P.D.Get()) { Dc->SetHiddenInGame(bOff, false); return; } UPrimitiveComponent* C = P.C.Get(); if (!C) return; if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) { if (bOff) DsCleanLib::Touch(S->GetStaticMesh()); else DsCleanLib::Here(S->GetStaticMesh(), true); }   C->SetHiddenInGame(bOff, false);
	if (!bOff) { TArray<TWeakObjectPtr<UPrimitiveComponent>> L; if (Kids.RemoveAndCopyValue(I, L)) for (const auto& K : L) if (UPrimitiveComponent* X = K.Get()) { if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(X)) DsCleanLib::Here(S->GetStaticMesh(), true); X->SetHiddenInGame(false, false); } return; }

	for (USceneComponent* K : C->GetAttachChildren()) if (UPrimitiveComponent* X = Cast<UPrimitiveComponent>(K)) if (!X->bHiddenInGame) { if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(X)) DsCleanLib::Touch(S->GetStaticMesh()); X->SetHiddenInGame(true, false); Kids.FindOrAdd(I).Add(X); }
}

void UDsParts::Tick(float Dt)
{
	Super::Tick(Dt); UWorld* W = GetWorld(); const bool bWhole = DsFogPage::Building() && !DsFogPage::Narrow(); if (W && W->HasBegunPlay() && bWhole) DsCleanLib::First(W); if (bNone || !W || !W->HasBegunPlay() || bWhole) return;
	const APlayerController* PC = W->GetFirstPlayerController(); const APawn* Pw = PC ? PC->GetPawn() : nullptr; if (!PC || !Pw) return;
	if (!bGot) { bGot = true; Collect(); if (bNone) { DsCleanLib::First(W); return; } }
	const double Now = FPlatformTime::Seconds(); FVector Eye; FRotator Er; PC->GetPlayerViewPoint(Eye, Er);

	bool bNew = bAgain, bLeap = bAgain; if (bRooms == 1) { const int32 z = Forced >= 0 ? Forced : ZoneAt(Eye); if (z >= 0 && z != Zone) { bLeap |= Zone < 0 || Forced >= 0 || FVector::DistSquared(Eye, LastEye) > FMath::Square(1000.0); Enter(z); bNew = true; } } LastEye = Eye;
	if (bParts && (Now >= NextLook || bNew))
	{
		NextLook = Now + 0.25; const bool bEye = PC->GetViewTarget() != Pw;
		const FVector P = bEye ? Eye : Pw->GetActorLocation() - FVector(0, 0, Pw->GetSimpleCollisionHalfHeight()); const bool bJump = Cur < 0 || FVector::DistSquared(P, Last) > FMath::Square(2500.0); Last = P; bLeap |= bJump;
		const int32 t = TriAt(P, bEye, bJump || bEye), k = t < 0 ? -1 : Of(t); if (t >= 0) Stand = t;
		if (k < 0 || k == Cur) Times = 0; else if (k == Maybe || bJump) { if (++Times >= 2 || bJump) { Cur = k; Times = 0; bNew = true; } } else { Maybe = k; Times = 1; }
		for (FDoor& D : Doors) { const bool b = Cur >= 0 && (D.A == Cur || D.B == Cur) && D.Walk.IsValidIndex(Stand) && D.Walk[Stand] < (D.bOpen ? Leave : Reach); if (b != D.bOpen) { D.bOpen = b; bNew = true; } }
	}
	if (bNew)
	{
		Choose(Eye, Er.Vector()); Slow.Reset(); for (int32 i : Todo) if (Pieces[i].bWant) if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(Pieces[i].C.Get())) DsCleanLib::Fetch(S->GetStaticMesh()); const int32 N = Todo.Num(); if (bLeap) { for (int32 i : Todo) Put(i, !Pieces[i].bWant); Todo.Reset(); } bAgain = false; HideFrom = Now + 0.7;
		int32 Sh = 0; for (const FPiece& X : Pieces) Sh += X.bWant; int32 Op = 0; for (const FDoor& D : Doors) Op += D.bOpen; UE_LOG(LogTemp, Display, TEXT("Ds: in %s, zone %s: %d of %d pieces drawn, %d change%s, %d doors near, %.2f s"), *Here(), *ZoneName(), Sh, Pieces.Num(), N, bLeap ? TEXT(" at once") : TEXT(""), Op, FPlatformTime::Seconds() - Now);
	}
	if (bNew) DsCleanLib::First(W);

	auto Ready = [this](int32 i) { const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(Pieces[i].C.Get()); return !S || DsCleanLib::Here(S->GetStaticMesh(), false); };
	for (int32 k = Slow.Num() - 1; k >= 0; --k) if (Ready(Slow[k])) { Put(Slow[k], false); Slow.RemoveAtSwap(k); if (!Slow.Num()) { UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %d pieces of these rooms waited for their shapes, the last one %.2f s"), SlowN, Now - SlowFrom); SlowN = 0; } }
	const double T1 = FPlatformTime::Seconds(); for (int32 n = 0; Todo.Num() && n < 300 && (n < 40 || FPlatformTime::Seconds() - T1 < 0.0015); ++n) { const int32 i = Todo.Last(); if (!Pieces[i].bWant && Now < HideFrom) break; Todo.Pop(EAllowShrinking::No); if (Pieces[i].bWant && !Ready(i)) { if (!Slow.Num()) SlowFrom = Now; ++SlowN; Slow.Add(i); continue; } Put(i, !Pieces[i].bWant); if (const UInstancedStaticMeshComponent* B = Cast<UInstancedStaticMeshComponent>(Pieces[i].C.Get())) n += B->GetInstanceCount() / 100; }
}
