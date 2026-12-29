#include "DsOrder.h"
#include "DsEnemy.h"
#include "DsData.h"
#include "DsEvents.h"
#include "DsLua.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	struct FDsWay { FVector At = FVector::ZeroVector; int32 Kind = 0; bool bSelf = true; TArray<FVector> P; };
	struct FDsOrderBook { TMap<int32, FString> Logic; TMap<FString, TArray<FDsWay>> Ways; TMap<FString, TSet<int32>> Drops; };

	struct FDsPose { bool bPeople; int32 On, First, In, Loop, Off, Out, Hurt, Dead, Lies, Say, SayEnd; };
	const FDsPose DsPoses[] =
	{
		{ true, 50, 0, 8380, 8381, 51, 8384, 8385, 8386, 8387, 0, 0 },
		{ true, 60, 8380, 8382, 8383, 51, 8384, 8385, 8386, 8387, 0, 0 },
		{ true, 30, 0, 0, 8500, 31, 8503, 8501, 8502, 0, 0, 0 },
		{ true, 80, 0, 8280, 8281, 81, 8282, 0, 8282, 0, 0, 0 },
		{ true, 85, 0, 0, 7625, 86, 0, 0, 0, 0, 0, 0 },
		{ true, 900, 0, 8820, 8821, 901, 0, 0, 0, 0, 0, 0 },
		{ false, 70, 0, 0, 7040, 0, 0, 0, 7041, 0, 0, 0 },
		{ false, 700, 0, 7021, 0, 0, 0, 0, 0, 0, 0, 0 },
		{ false, 600, 0, 7001, 0, 0, 0, 0, 0, 0, 0, 0 },
		{ false, 300, 0, 9910, 9900, 310, 9920, 9600, 9700, 9710, 250, 260 },
		{ false, 650, 0, 9011, 9010, 660, 3040, 2001, 2200, 2210, 550, 560 },
		{ false, 800, 0, 0, 0, 0, 0, 0, 9700, 9710, 0, 650 },
	};

	const FDsOrderBook& DsOrders()
	{
		static FDsOrderBook B; static bool bRead = false; if (bRead) return B; bRead = true;
		const FString D = FPaths::ProjectContentDir() / TEXT("Ds/Data/"); TArray<FString> L, W; int32 Ways = 0; auto N = [&W](int32 I) { return FCString::Atof(*W[I]); };
		FFileHelper::LoadFileToStringArray(L, *(D + TEXT("logic.txt"))); for (const FString& X : L) { X.ParseIntoArrayWS(W); if (W.Num() == 2) B.Logic.Add(FCString::Atoi(*W[0]), W[1]); }
		L.Reset(); FFileHelper::LoadFileToStringArray(L, *(D + TEXT("navlink.txt"))); for (const FString& X : L) { X.ParseIntoArrayWS(W); if (W.Num() < 2) continue; TSet<int32>& S = B.Drops.FindOrAdd(W[0]); for (int32 I = 1; I < W.Num(); ++I) S.Add(FCString::Atoi(*W[I])); }

		L.Reset(); FFileHelper::LoadFileToStringArray(L, *(D + TEXT("route.txt")));
		for (const FString& X : L) { X.ParseIntoArrayWS(W); if (W.Num() < 9) continue; FDsWay& Y = B.Ways.FindOrAdd(W[0]).AddDefaulted_GetRef(); ++Ways; Y.At = FVector(N(1), N(2), N(3)); Y.Kind = FCString::Atoi(*W[4]); Y.bSelf = W[5] == TEXT("+"); for (int32 I = 6; I + 2 < W.Num(); I += 3) Y.P.Add(FVector(N(I), N(I + 1), N(I + 2))); }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d creatures whose mind hears the level's requests, %d placements with rounds of their own, %d worlds with ways down"), B.Logic.Num(), Ways, B.Drops.Num()); return B;
	}
}

int32 DsOrder::TeamOf(int32 T) { static const int32 Of[] = { 7, 8, 9, 10, 0, 11, 12, 13 }; return T >= 0 && T < 8 ? Of[T] : 7; }
bool DsOrder::Seeks(int32 A, int32 B) { static const uint16 K[] = { 0x0000, 0x1d88, 0x1988, 0x0026, 0x0000, 0x1d88, 0x0000, 0x2026, 0x202e, 0x0000, 0x1822, 0x3426, 0x2c26, 0x1980 }; return A >= 0 && A < 14 && B >= 0 && B < 14 && (K[A] >> B & 1); }
bool DsOrder::Hurts(int32 A, int32 B) { static const uint16 K[] = { 0x0000, 0x3f88, 0x1988, 0x0026, 0x0000, 0x3f88, 0x0000, 0x2626, 0x3fae, 0x1980, 0x39a2, 0x3626, 0x2e26, 0x3d80 }; return A >= 0 && A < 14 && B >= 0 && B < 14 && (K[A] >> B & 1); }

const TSet<int32>& DsOrder::Drops(const FString& Map) { static const TSet<int32> None; const TSet<int32>* S = DsOrders().Drops.Find(Map); return S ? *S : None; }

void ADsEnemy::OwnRoute()
{
	Route.Reset(); RouteAt = RouteKind = 0; RouteDir = 1; bRouteSelf = true;
	if (const TArray<FDsWay>* L = DsOrders().Ways.Find(Ds::MapName(GetWorld()))) for (const FDsWay& W : *L) if (FVector::DistSquared(W.At, Born) < FMath::Square(60.0)) { Route = W.P; RouteKind = W.Kind; bRouteSelf = W.bSelf; return; }
}

void ADsEnemy::NextPoint()
{
	const int32 N = Route.Num(); if (N < 2) { RouteAt = 0; return; }
	if (RouteKind == 1) { if (!Route.IsValidIndex(RouteAt + RouteDir)) RouteDir = -RouteDir; RouteAt += RouteDir; }
	else if (RouteKind == 2) { const int32 K = FMath::RandRange(0, N - 2); RouteAt = K >= RouteAt ? K + 1 : K; }
	else if (RouteKind == 5) RouteAt = FMath::Min(RouteAt + 1, N - 1);
	else RouteAt = (RouteAt + 1) % N;
}

bool ADsEnemy::Spot(int32 T, FVector& P) const
{
	const ADsFighter* V = EventWho.Get();
	if (T == 20 && V) { P = V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); return true; }
	if (T == 20 || T == 102) { P = EventAt; return !EventAt.IsZero(); }
	if (T == 103) { if (!Route.Num()) return false; P = Route[FMath::Clamp(RouteAt, 0, Route.Num() - 1)]; return true; }
	if (T == 107) { P = FixedAt; return !FixedAt.IsZero(); }
	P = HomePos; return T == 100 || T == 111;
}

bool ADsEnemy::Rounds(float Dt)
{
	const FVector Me = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); auto There = [this, &Me]() { const FVector& P = Route[RouteAt]; return FVector::Dist2D(P, Me) < 90 && FMath::Abs(P.Z - Me.Z) < 250; };
	if (FVector::Dist(Me, StillAt) > 50) { StillAt = Me; StillFor = 0; } else StillFor += Dt;
	if (Route.Num() && bRouteSelf)
	{

		const double T = GetWorld()->GetTimeSeconds(); if (T - RoundAt > 0.5) StillFor = 0; RoundAt = T;
		RouteAt = FMath::Clamp(RouteAt, 0, Route.Num() - 1); HomePos = Me;
		if (There()) { NextPoint(); StillFor = 0; if (There()) return false; if (Ent > 0) UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) goes on to point %d of %d of its rounds"), *Chr, Ent, RouteAt + 1, Route.Num()); }

		if (StillFor > 5) { UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) cannot get to point %d of its rounds from %s"), *Chr, Ent, RouteAt + 1, *Me.ToCompactString()); NextPoint(); StillFor = 0; }
		Walk(Next(Route[RouteAt]), PathAt, 0, !bRuns, Dt); return true;
	}
	if (!bArena && EventLoop < 0 && EventStay < 0 && StillFor < 5 && FVector::Dist(Me, HomePos) > (bAir ? 200 : 500) && (bAir || GetCharacterMovement()->IsMovingOnGround()) && HasClip(ClipFor(200))) { bGuard = false; Walk(Next(HomePos), PathAt, 0, !bRuns, Dt); return true; }
	return false;
}

bool ADsEnemy::Order(float Dt)
{
	if (GoalState == 0 && Goals.Num()) return false;
	const int32* Q = Asked.Find(0); const FString* L = Q && *Q != -1 ? DsOrders().Logic.Find(NpcId) : nullptr; const double T = GetWorld()->GetTimeSeconds();
	if (!L)
	{
		OrderNr = -1; if (!Orders.Num()) return false;

		Sense(Dt); if (bAlert || Route.Num()) { Orders.Reset(); return false; }
	}
	else if (!Orders.Num() && T >= OrderT && (!Busy() || MindOpen()))
	{
		OrderT = T + 0.2; Goals.Reset(); Ds::Lua.Host = [this](int32 Obj, const FString& M, const TArray<FDsVal>& A) { return Ask(Obj, M, A); }; Ds::Lua.Call(*L, { FDsVal::Make(FDsVal::Obj, 1) }); Ds::Lua.Host = nullptr; Swap(Goals, Orders);
		if (OrderNr != *Q) { OrderNr = *Q; UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) is asked for %d by the level: %s gives goal %d (%d in all)"), *Chr, Ent, *Q, **L, Orders.Num() ? Orders[0].Id : -1, Orders.Num()); }
	}
	if (Orders.Num()) RunOrder(Dt); else if (!Busy()) { bGuard = false; Stand(Dt, false); }
	if (!Busy()) Stam = FMath::Min(StamMax, Stam + StamRec * Dt); return true;
}

bool ADsEnemy::Posed()
{
	const int32* C = Command.Find(0); if (Pose < 0 && !C) return false; ADsEvents* Ev = ADsEvents::Of(GetWorld()); auto Clip = [this](int32 K, bool bLoop) { K = ClipFor(K); if (!K || !HasClip(K)) return false; if (bLoop) { if (Cur != K && Play(K, 0.1f, true)) bBusy = true; } else Do(K, 0.1f); return true; };
	auto Row = [this](int32 On) { for (int32 I = 0; I < UE_ARRAY_COUNT(DsPoses); ++I) if (DsPoses[I].On == On && DsPoses[I].bPeople == bPerson) return I; return -1; };
	if (Pose < 0)
	{
		Pose = Row(*C); if (Pose < 0) return false; const FDsPose& P = DsPoses[Pose]; if (P.Off || !P.Loop) Command.Remove(0); PoseAt = P.First ? 0 : P.In ? 1 : 2; Goals.Reset(); Orders.Reset(); bGuard = false; if (P.Say && Ev) Ev->Said(this, P.Say);
		UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) takes the level's command %d"), *Chr, Ent, P.On); if (!P.In && !P.Loop) { Hp = 0; Die(nullptr); return true; }
		if (PoseAt < 2 && !Clip(PoseAt ? P.In : P.First, false)) PoseAt = P.Loop ? 2 : 4;
	}
	const FDsPose& P = DsPoses[Pose]; const int32 New = PoseAt < 3 && Command.Find(0) ? *Command.Find(0) : 0;
	if (P.Off && New == P.Off) { Command.Remove(0); PoseAt = 3; EventFlinch = -1; bBusy = false; UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) leaves it with command %d"), *Chr, Ent, P.Off); if (!Clip(P.Out, false)) PoseAt = 4; }
	else if (PoseAt == 2 && P.On == 50 && New == 60) { Command.Remove(0); Pose = Row(60); PoseAt = 1; Clip(DsPoses[Pose].In, false); return true; }
	if (PoseAt == 0 && Ended()) { PoseAt = 1; if (!Clip(P.In, false)) PoseAt = 2; }
	else if (PoseAt == 1 && Ended()) PoseAt = P.Loop ? 2 : 4;
	else if (PoseAt == 3 && Ended()) PoseAt = 4;
	if (PoseAt == 2)
	{
		const int32 Hu = P.Hurt ? ClipFor(P.Hurt) : -1; if (Hu >= 0 && Cur == Hu && !Ended()) return true;
		if (Hu >= 0 && Cur == Hu && P.On == 60) { Pose = Row(50); return true; } EventFlinch = Hu; Clip(P.Loop, true); return true;
	}
	if (PoseAt == 4) { const int32 End = P.SayEnd; Pose = -1; bBusy = false; EventFlinch = -1; Goals.Reset(); if (End && Ev) Ev->Said(this, End); return false; }
	return true;
}

bool ADsEnemy::PoseDies() { if (Pose < 0) return false; const FDsPose& P = DsPoses[Pose]; if (!P.Dead || !HasClip(ClipFor(P.Dead))) { Pose = -1; return false; } PoseAt = 5; Do(ClipFor(P.Dead), 0.2f); return true; }

void ADsEnemy::PoseLies()
{
	if (Pose < 0 || PoseAt != 5 || !Ended()) return; const FDsPose& P = DsPoses[Pose]; PoseAt = 6; if (!P.Loop && P.SayEnd) if (ADsEvents* Ev = ADsEvents::Of(GetWorld())) Ev->Said(this, P.SayEnd);
	if (P.Lies && HasClip(ClipFor(P.Lies)) && Play(ClipFor(P.Lies), 0.2f, true)) bBusy = true;
}

void ADsEnemy::RunOrder(float Dt)
{

	if (bSmash) { bSmash = false; Swap(Goals, Orders); Simple(2104, -1, { (double)Info->Smash, -2, 4 }); const FDsGoal G = Goals.Pop(); Goals.Insert(G, 0); Swap(Goals, Orders); }
	const int32 Id = Orders[0].Id; const int32 Tg = (int32)Orders[0].N(Id >= 2100 && Id <= 2114 ? 1 : 0);
	if ((Id == 2015 || Id == 2019) && Tg >= 100)
	{

		FDsGoal& G = Orders[0]; G.T += Dt; const FVector Me = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); FVector P; const bool bAt = !Spot(Tg, P) || FVector::Dist(Me, P) <= FMath::Max(50.0, G.N(Id == 2015 ? 1 : 2) * 100);
		if (bAt && Tg == 103) { const int32 Was = RouteAt; NextPoint(); if (RouteAt != Was) { UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) goes on to point %d of %d"), *Chr, Ent, RouteAt + 1, Route.Num()); return; } }
		if (bAt || (G.Life >= 0 && G.T > G.Life)) { Orders.RemoveAt(0); if (!Orders.Num() && !Busy()) Stand(Dt, false); return; }
		bGuard = false; Walk(Next(P), PathAt, 0, G.B(Id == 2015 ? 3 : 4), Dt); return;
	}

	const TWeakObjectPtr<ADsFighter> Was = Target; const bool bWas = bAlert; if (Tg == 20) Target = EventWho; Swap(Goals, Orders); RunGoal(Dt); Swap(Goals, Orders); if (Tg == 20) Target = Was; bAlert = bWas;
}

bool ADsEnemy::FallsDown(float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement(); const double Z = GetActorLocation().Z; if (bDead) return false; M->bCanWalkOffLedges = Chr == TEXT("c1030");
	if (M->IsFalling() && M->GravityScale > 0)
	{
		if (!bFalls) { bFalls = true; FallTop = Z; } FallTop = FMath::Max(FallTop, Z); if (FallTop - Z < 70) return false;
		if (!Busy() && HasClip(ClipFor(1500))) Play(ClipFor(1500), 0.05f, true); return true;
	}
	if (!bFalls) return false; bFalls = false; const double H = (FallTop - Z) / 100; if (H < 2 || M->MovementMode != MOVE_Walking) return false;
	UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) lands after a fall of %.1f m at %s"), *Chr, Ent, H, *GetActorLocation().ToCompactString()); bLeap = false; PathAge = 99;
	if (H >= 5)
	{
		const FDsPerson* Q = bPerson ? Ds::Person(Ent, this) : nullptr; const float Cost = FMath::TruncToFloat(FallCost(H, bPerson ? (Q ? Q->Stat[DsDex] : 0) : -1, Info ? Info->FallCut : 0) * HpMax); Hp -= Cost; if (bNoDie && Hp < 1) Hp = 1; if (Cost > 0) LastHurt = GetWorld()->GetTimeSeconds();
		UE_LOG(LogTemp, Display, TEXT("Ds: the fall takes %.0f of %.0f"), Cost, HpMax); if (Hp <= 0 || (H >= 15 && !bNoDie)) { Hp = 0; DieAs = bPerson ? 6040 : H >= 15 ? ClipFor(1620) : 0; Die(nullptr); DieAs = 0; return true; }
	}
	const int32 K = ClipFor(bPerson ? (H >= 10 ? 1760 : H >= 5 ? 1755 : 1750) : H >= 5 ? 1751 : 1750); if (!Busy() && HasClip(K)) Do(K, 0.05f);
	return false;
}
