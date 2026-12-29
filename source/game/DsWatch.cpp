#include "DsWatch.h"
#include "DsJudge.h"
#include "DsOnline.h"
#include "DsData.h"
#include "DsGuest.h"
#include "Engine/World.h"

namespace DsWatch
{
	struct FSeen { double At = 0; float Hp = 0, Most = 1; uint8 F = 0; bool bForced = false; };
	struct FWait { double At = 0; float Est = 0; };
	struct FEye { TArray<FSeen> L; TArray<FWait> W; int32 Hits = 0, Unhurt = 0, Rises = 0, Jumps = 0, Flown = 0; double Moved = -1e9, ForcedAt = -99, AirAt = -1, Looked = 0, Budget = 400; float AirZ = 0, ForcedTo = -1; FVector AirPos = FVector::ZeroVector, Pos = FVector::ZeroVector; TArray<double> Leaps; int32 Key = 0; bool bTold = false, bDone = false, bGround = false; };
	static TMap<int32, FEye>& S() { static TMap<int32, FEye> X; return X; }

	void Clear() { S().Reset(); }
	void Forget(int32 Nr) { S().Remove(Nr); }

	void Forced(int32 Nr, float To) { FEye& E = S().FindOrAdd(Nr); E.ForcedAt = DsOnline::Time(); E.ForcedTo = To; }
	void Jumped(int32 Nr) { FEye& E = S().FindOrAdd(Nr); ++E.Jumps; E.Leaps.Add(DsOnline::Time()); }

	static bool Marked(UWorld* W, const FVector& At) { if (const FDsMapData* M = Ds::Maps.Find(Ds::MapName(W))) for (const FDsPlace& P : M->Points) if (FVector::DistSquared2D(P.Pos, At) < 60 * 60 && FMath::Abs(P.Pos.Z - At.Z) < 200) return true; return false; }

	void Saw(int32 Nr, double At, float Hp, float Most, uint8 F, int32 Key, const FVector& Pos)
	{
		FEye& E = S().FindOrAdd(Nr); if (E.L.Num() && At <= E.L.Last().At) return; const int32 K = Key % 10000; if (!(F & DsJudge::Loops) && K >= 1000 && !(K >= 2000 && K < 5300)) E.Moved = At; E.Key = K;
		if (E.L.Num() && Nr == 0) { const double Dt = At - E.L.Last().At, Flat = FVector::Dist2D(Pos, E.Pos); E.Budget = FMath::Min(700.0, E.Budget + FMath::Min(Dt, 0.7) * 1300); if (F & DsJudge::Jumped) E.Budget = 700; else if (Flat > E.Budget && Dt < 1.5) { const ADsFighter* B = DsOnline::Player(nullptr, Nr); if (!B || !Marked(B->GetWorld(), Pos)) Jumped(Nr); E.Budget = 700; } else E.Budget -= Flat; } E.Pos = Pos;
		if (E.L.Num()) { const FSeen& P = E.L.Last(); if (Hp > P.Hp + FMath::Max(20.f, Most * 0.12f) && FMath::IsNearlyEqual(P.Most, Most, 1.f) && P.Hp > 0 && At - P.At < 1 && At - E.Moved > 3) { ++E.Rises; UE_LOG(LogTemp, Display, TEXT("Ds: online: the life of player %d rises from %.0f to %.0f for no reason"), Nr, P.Hp, Hp); } }
		FSeen X; X.At = At; X.Hp = Hp; X.Most = Most; X.F = F; if (E.L.Num() && Hp < E.L.Last().Hp && DsOnline::Time() - E.ForcedAt < 1.5 && Hp <= E.ForcedTo + 2 && Hp >= E.ForcedTo - 40) { X.bForced = true; E.ForcedAt = -99; } E.L.Add(X); while (E.L.Num() > 4 && At - E.L[0].At > 5) E.L.RemoveAt(0);
	}

	void Touched(int32 Nr, double At, float Est)
	{
		if (Est < 12) return; FEye& E = S().FindOrAdd(Nr); if (E.W.Num() && FMath::Abs(At - E.W.Last().At) < 0.35) return; FWait X; X.At = At; X.Est = Est; E.W.Add(X);
	}

	static void Air(UWorld* W, int32 Nr, FEye& E, double Now)
	{
		if (Now - E.Looked < 0.15 || !E.L.Num() || Now - E.L.Last().At > 1) return; E.Looked = Now; const FSeen& Z = E.L.Last(); const ADsFighter* Me = DsOnline::Player(W, DsOnline::Mine()), *B = DsOnline::Player(W, Nr); if (!Me || !B || FVector::DistSquared(Me->GetActorLocation(), E.Pos) > 6000.0 * 6000 || (Z.F & (DsJudge::Dead | 32)) || (E.Key >= 7000 && E.Key < 7100)) { E.AirAt = -1; return; }
		FCollisionQueryParams Q(NAME_None, false); for (const auto& F : ADsFighter::All()) if (F.IsValid()) Q.AddIgnoredActor(F.Get()); FHitResult H; const bool bG = W->SweepSingleByChannel(H, E.Pos, E.Pos - FVector(0, 0, 380), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(28), Q) || W->LineTraceSingleByChannel(H, E.Pos, E.Pos - FVector(0, 0, 400), ECC_Visibility, Q);
		if (bG) { E.bGround = true; E.AirAt = -1; return; } if (!E.bGround) return; if (E.AirAt < 0 || E.AirZ - E.Pos.Z > 350) { E.AirAt = Z.At; E.AirZ = E.Pos.Z; E.AirPos = E.Pos; return; }
		if (Z.At - E.AirAt > 3 && FVector::Dist2D(E.AirPos, E.Pos) > 500) { ++E.Flown; E.AirAt = Z.At; E.AirPos = E.Pos; E.AirZ = E.Pos.Z; UE_LOG(LogTemp, Display, TEXT("Ds: online: player %d flies"), Nr); }
	}

	void Tick(UWorld* W)
	{
		const double Now = DsOnline::Time();
		for (auto& P : S())
		{
			FEye& E = P.Value; Air(W, P.Key, E, Now); E.Leaps.RemoveAll([Now](double T) { return Now - T > 60; });
			for (int32 i = 0; i < E.W.Num();)
			{
				const FWait X = E.W[i]; const double Till = E.L.Num() ? E.L.Last().At : -1; if (Till < X.At + 1.3) { if (Now > X.At + 3.5) E.W.RemoveAt(i); else ++i; continue; } E.W.RemoveAt(i); if (!E.L.Num() || E.L[0].At > X.At - 0.5) continue;
				bool bSafe = false; float Lost = 0; for (int32 k = 1; k < E.L.Num(); ++k) { const FSeen& A = E.L[k - 1], &B = E.L[k]; if (B.At >= X.At - 0.5 && A.At <= X.At + 0.45) bSafe |= ((A.F | B.F) & (DsJudge::Dead | DsJudge::Rolls | DsJudge::Holds | DsJudge::Parries | 32 | DsJudge::Jumped)) != 0 || A.Hp <= 0; if (B.At >= X.At - 0.2 && B.At <= X.At + 1.25 && !B.bForced) Lost += FMath::Max(0.f, A.Hp - B.Hp); }
				if (bSafe) continue; ++E.Hits; if (Lost < FMath::Max(1.f, X.Est * 0.06f)) { ++E.Unhurt; UE_LOG(LogTemp, Display, TEXT("Ds: online: player %d was hit for about %.0f and lost %.0f"), P.Key, X.Est, Lost); }
			}
			const bool bSure = (E.Unhurt >= 6 && E.Unhurt * 100 >= E.Hits * 85) || E.Rises >= 5 || E.Flown >= 1 || E.Leaps.Num() >= 4, bOdd = bSure || (E.Unhurt >= 5 && E.Unhurt * 10 >= E.Hits * 7) || E.Rises >= 4;
			if (bOdd && (!E.bTold || (bSure && !E.bDone))) { E.bTold = true; E.bDone = bSure; const FSeen Z = E.L.Num() ? E.L.Last() : FSeen(); UE_LOG(LogTemp, Display, TEXT("Ds: online: player %d is reported: %d hits, %d without loss of life, life came back %d times, %d flights, %d jumps%s"), P.Key, E.Hits, E.Unhurt, E.Rises, E.Flown, E.Jumps, bSure ? TEXT(", sure") : TEXT("")); DsOnline::Accuse(P.Key, E.Hits, E.Unhurt, E.Rises, E.Flown, E.Jumps, bSure, Z.Hp, Z.Most); if (bSure) return; }
		}
	}

	FString State() { FString T; for (const auto& P : S()) T += FString::Printf(TEXT(" watched %d: %d hits, %d unhurt, %d rises, %d flights, %d jumps%s;"), P.Key, P.Value.Hits, P.Value.Unhurt, P.Value.Rises, P.Value.Flown, P.Value.Jumps, P.Value.bTold ? TEXT(", REPORTED") : TEXT("")); return T; }
}
