#include "DsLock.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DsEnemy.h"
#include "DsPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DsLock
{
	static constexpr double Far = 15, Close = 4, Eye = 1.44; static const double Cone = FMath::Cos(FMath::DegreesToRadians(30.));
	struct FPt { FName Bone; FVector At = FVector::ZeroVector; }; static TMap<FString, TArray<FPt>> GPts; static TMap<int32, double> GBig; static bool GRead = false;
	struct FSight { double Next = -1; bool bHidden = false; }; static TMap<uint64, FSight> GSight;
	struct FCurve { TCHAR Over = '-'; TArray<FVector4d> K; }; static TMap<FString, TMap<TCHAR, FCurve>> GOwn;
	static int32 GPoint = 0; static double GDead = -1, GWalk = -9; static float GWait = 0; static bool GFlick = false; static TWeakObjectPtr<ADsPlayer> GWho;

	static void Read()
	{
		if (GRead) return; GRead = true; TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lockon.txt")));
		for (const FString& L : Ls)
		{
			W.Reset(); L.ParseIntoArrayWS(W); if (W.Num() == 7 && W[0] == TEXT("p")) GPts.FindOrAdd(W[1]).Add({ FName(*W[3]), FVector(FCString::Atod(*W[4]), FCString::Atod(*W[5]), FCString::Atod(*W[6])) });
			else if (W.Num() == 3 && W[0] == TEXT("r")) GBig.Add(FCString::Atoi(*W[1]), FCString::Atod(*W[2]));
			else if (W.Num() > 8 && W[0] == TEXT("c")) { FCurve C; C.Over = W[3][0]; for (int32 i = 5; i + 3 < W.Num(); i += 4) C.K.Add(FVector4d(FCString::Atod(*W[i]), FCString::Atod(*W[i + 1]), FCString::Atod(*W[i + 2]), FCString::Atod(*W[i + 3]))); GOwn.FindOrAdd(W[1]).Add(W[2][0], C); }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: lock points of %d kinds of creatures"), GPts.Num());
	}

	static double Curve(const FCurve& C, double Gap, double Part)
	{
		const double X = C.Over == 'e' ? Gap : C.Over == 'p' ? Part : 0; if (X <= C.K[0].X) return C.K[0].Y;
		for (int32 i = 1; i < C.K.Num(); ++i) if (X < C.K[i].X) { const FVector4d& A = C.K[i - 1]; const FVector4d& B = C.K[i]; const double L = B.X - A.X, T = (X - A.X) / L, S = T * T, U = S * T; return A.Y * (2 * U - 3 * S + 1) + B.Y * (3 * S - 2 * U) + L * (A.W * (U - 2 * S + T) + B.Z * (U - S)); }
		return C.K.Last().Y;
	}
	void Own(const ADsPlayer* P, double Gap, double Part, double& Height, double& Dist, double& Up, double& Shift)
	{
		Read(); const ADsFighter* V = P ? P->Lock.Get() : nullptr; if (!V) return; const TMap<TCHAR, FCurve>* M = GOwn.Find(V->Chr); if (!M && (V->bPerson || V->Chr == TEXT("knight"))) M = GOwn.Find(TEXT("c0000")); if (!M) return;
		for (const TPair<TCHAR, FCurve>& X : *M) (X.Key == 'h' ? Height : X.Key == 'd' ? Dist : X.Key == 'y' ? Up : Shift) = Curve(X.Value, Gap, Part);
	}

	static const TArray<FPt>* Points(const ADsFighter* V)
	{
		Read(); const USkeletalMeshComponent* C = V->GetMesh(); const USkeletalMesh* M = C ? C->GetSkeletalMeshAsset() : nullptr; if (!M) return nullptr; static TMap<TWeakObjectPtr<const USkeletalMesh>, TArray<FPt>> Own; if (const TArray<FPt>* Had = Own.Find(M)) return Had;
		const TArray<FPt>* Raw = GPts.Find(V->Chr); if (!Raw && (V->bPerson || V->Chr == TEXT("knight"))) Raw = GPts.Find(TEXT("c0000")); TArray<FPt>& To = Own.Add(M); if (!Raw) return &To;
		const FReferenceSkeleton& R = M->GetRefSkeleton(); auto Rest = [&R](int32 I) { FTransform T = FTransform::Identity; for (; I >= 0; I = R.GetParentIndex(I)) T *= R.GetRefBonePose()[I]; return T; };
		for (const FPt& X : *Raw)
		{
			int32 I = R.FindBoneIndex(X.Bone); FName Bone = X.Bone;
			if (I < 0)
			{ double Best = 1e9; for (int32 k = 0; k < R.GetNum(); ++k) { const FString Nm = R.GetBoneName(k).ToString(); if (!Nm.Contains(TEXT("spine"))) continue; const double L = FVector::Dist(Rest(k).GetLocation(), X.At); if (L < Best) { Best = L; I = k; Bone = R.GetBoneName(k); } } }
			To.Add(I < 0 ? FPt{ NAME_None, X.At } : FPt{ Bone, Rest(I).InverseTransformPositionNoScale(X.At) }); if (Bone != X.Bone || I < 0) UE_LOG(LogTemp, Display, TEXT("Ds: lock point of %s: %s instead of %s"), *V->Chr, *(I < 0 ? FName(NAME_None) : Bone).ToString(), *X.Bone.ToString());
		}
		return &To;
	}
	static bool Where(const ADsFighter* V, int32 I, FVector& At)
	{
		const TArray<FPt>* L = V ? Points(V) : nullptr; if (!L || !L->IsValidIndex(I)) return false; const USkeletalMeshComponent* C = V->GetMesh(); const FPt& X = (*L)[I];
		At = X.Bone.IsNone() ? C->GetComponentTransform().TransformPosition(X.At) : C->GetBoneLocation(X.Bone) + C->GetBoneQuaternion(X.Bone).RotateVector(X.At * C->GetComponentScale().X); return true;
	}
	static double Big(const ADsFighter* V) { const ADsEnemy* E = Cast<ADsEnemy>(V); const double* R = E ? GBig.Find(E->NpcId) : nullptr; return R ? *R : 0; }
	static FVector EyeOf(const ADsPlayer* P) { return P->GetActorLocation() + FVector(0, 0, Eye * 100 - P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

	static double OnLine(const FVector& V, const FVector& Axis, double T)
	{
		const double U = 1 - T, R = 0.3 * (U * U * U + 3 * U * U * T) + 3 * U * T * T + 0.5 * T * T * T, K = 0.5 * U * U * U + 2.4 * U * U * T + 3 * U * T * T + T * T * T, Along = V | Axis; double S = 0;
		if (Along > 0) { const double Q = FMath::Sqrt(FMath::Max(0., V.SizeSquared() - Along * Along)); S = Q <= R ? 1 : Along / FMath::Sqrt(Along * Along + (Q - R) * (Q - R)); }
		return 0.001 + 0.999 * FMath::Square(S * K);
	}

	struct FOne { ADsFighter* V; int32 I; FVector At; double Worth; bool bSeen; bool bNear; };

	static void List(ADsPlayer* P, TArray<FOne>& Out, bool bAll)
	{
		const UWorld* W = P->GetWorld(); if (!W || !P->Camera) return; const double Now = W->GetTimeSeconds(); const FVector E = EyeOf(P), Cam = P->Camera->GetComponentLocation(), Fw = P->Camera->GetForwardVector(), Rt = P->Camera->GetRightVector(), Up = P->Camera->GetUpVector(), Face = P->GetActorForwardVector();
		FVector2D Vp(16, 9); if (UGameViewportClient* G = W->GetGameViewport()) G->GetViewportSize(Vp); const double Tv = FMath::Tan(FMath::DegreesToRadians(P->Camera->FieldOfView / 2.)) * 9 / 16, Th = Tv * (Vp.Y > 0 ? Vp.X / Vp.Y : 16. / 9), Since = Now - GWalk;
		for (const TWeakObjectPtr<ADsFighter>& X : ADsFighter::All())
		{
			ADsFighter* V = X.Get(); if (!V || V == P || V->GetWorld() != W || V->bDead || V->IsHidden() || !ADsFighter::Hostile(P, V)) continue; const double R = Big(V); if (FVector::Dist(V->GetActorLocation(), E) / 100 - R > Far + 40) continue; const TArray<FPt>* L = Points(V); if (!L) continue;
			for (int32 i = 0; i < L->Num(); ++i)
			{
				FVector At; if (!Where(V, i, At)) continue; const FVector A = (At - E) / 100, C = (At - Cam) / 100; const double La = A.Size(), Lc = C.Size(), Da = FMath::Max(La - R, 0.), Dc = FMath::Max(Lc - R, 0.); if (Da > Far) continue;
				if (!(Da <= Close || (A | Face) >= Cone * La || (Dc <= Far && (C | Fw) >= Cone * Lc))) continue;
				const double Z = C | Fw; const bool bSeen = Z > 0 && FMath::Abs(C | Rt) <= Z * Th && FMath::Abs(C | Up) <= Z * Tv; if (!bSeen && !bAll) continue;
				FSight& G = GSight.FindOrAdd((uint64(V->GetUniqueID()) << 8) | uint64(i)); if (G.Next < 0 || Now >= G.Next || G.Next > Now + 1)
				{
					G.Next = Now + 0.5; FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(DsLock), false, P); Q.AddIgnoredActor(V); TArray<AActor*> On; V->GetAttachedActors(On); Q.AddIgnoredActors(On);
					G.bHidden = W->LineTraceSingleByChannel(H, Cam, At, ECC_Visibility, Q) && W->LineTraceSingleByChannel(H, E, At, ECC_Visibility, Q);
				}
				if (G.bHidden) continue; const double T = FMath::Clamp((Far - La) / Far, 0., 1.), K = 0.75 * FMath::SmoothStep(0., 1., FMath::Clamp(2 - 2 * Since, 0., 1.));
				Out.Add({ V, i, At, (1 + T * T) * FMath::Lerp(OnLine(A, Fw, T), OnLine(A, Face, T), K), bSeen, V == P->Lock.Get() });
			}
		}
	}
	static bool Best(ADsPlayer* P)
	{
		TArray<FOne> L; List(P, L, false); const FOne* B = nullptr; for (const FOne& X : L) if (!B || X.Worth > B->Worth) B = &X; if (!B) { P->Lock = nullptr; return false; }
		P->Lock = B->V; GPoint = B->I; GDead = -1; UE_LOG(LogTemp, Display, TEXT("Ds: locked on %s %d, point %d, %.1f m away (%d could be)"), *B->V->Chr, B->V->Ent, B->I, FVector::Dist(B->At, EyeOf(P)) / 100, L.Num()); return true;
	}
	static void Other(ADsPlayer* P, bool bRight)
	{
		FVector At; if (!Where(P->Lock.Get(), GPoint, At)) return; const FVector E = EyeOf(P), D0 = (At - E).GetSafeNormal(), R(-D0.Y, D0.X, 0); TArray<FOne> L; List(P, L, true); const FOne* B = nullptr; double Least = 1e9;
		for (const FOne& X : L) { if ((X.bNear && X.I == GPoint) || !(X.bSeen || X.bNear)) continue; const FVector D = X.At - E; const double A = FMath::Atan2(D | R, D | D0) * (bRight ? 1 : -1); if (A >= 0 && A < Least) { Least = A; B = &X; } }
		if (B) { P->Lock = B->V; GPoint = B->I; GDead = -1; UE_LOG(LogTemp, Display, TEXT("Ds: locked on %s %d, point %d, %.0f degrees to the %s"), *B->V->Chr, B->V->Ent, B->I, FMath::RadiansToDegrees(Least), bRight ? TEXT("right") : TEXT("left")); }
	}

	void Walks(bool b, double Now) { if (b || GWalk > Now) GWalk = b ? Now : -9; }
	bool Button(ADsPlayer* P) { if (P->Lock.IsValid()) { P->Lock = nullptr; return true; } return Best(P); }

	void Step(ADsPlayer* P, float StickX, float StickY, float MouseX, float Dt)
	{
		if (GWho.Get() != P) { GWho = P; GSight.Reset(); GPoint = 0; GDead = GWalk = -9; GWait = 0; GFlick = false; } if (P->Lock.IsExplicitlyNull()) return; const double Now = P->GetWorld()->GetTimeSeconds();
		ADsFighter* V = P->Lock.Get(); bool bKeep = false; FVector At; if (V && P->DeadFor <= 0 && Where(V, GPoint, At)) { if (!V->bDead) GDead = -1; else if (GDead < 0) GDead = Now; bKeep = FVector::Dist(At, EyeOf(P)) / 100 - Big(V) <= Far && !V->IsHidden() && (!V->bDead || Now - GDead < 0.8); }
		if (P->DeadFor > 0) { P->Lock = nullptr; return; } if (!bKeep) { if (!Best(P)) UE_LOG(LogTemp, Display, TEXT("Ds: the lock lets go, nobody left")); return; }

		const float Len = FMath::Sqrt(StickX * StickX + StickY * StickY); if (Len < 0.5f) GWait = 0; else GWait = FMath::Max(0.f, GWait - Dt); const bool bJerk = FMath::Abs(MouseX) > 22 && !GFlick; if (FMath::Abs(MouseX) > 22) GFlick = true; else if (FMath::Abs(MouseX) < 3) GFlick = false;
		if ((Len > 0.95f && GWait <= 0 && FMath::Abs(StickX) > 0.01f) || bJerk) { GWait = 0.5f; Other(P, (bJerk ? MouseX : StickX) > 0); }
	}

	uint32 Target(const ADsPlayer* P, FVector& At, FVector& Base, bool& bBoss)
	{
		const ADsFighter* V = P ? P->Lock.Get() : nullptr; if (!V || P->bDead || !Where(V, GPoint, At)) return 0; Base = V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); const ADsEnemy* E = Cast<ADsEnemy>(V); bBoss = E && E->bBoss; return V->GetUniqueID() * 8 + GPoint + 1;
	}
}
