#include "DsField.h"
#include "DsQuads.h"
#include "DsFighter.h"
#include "DsEnemy.h"
#include "DsGive.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if !UE_BUILD_SHIPPING
struct FDsAud { FString Name; double T0 = 0; double Most = 0, Bright = 0; int32 Quads = 0, Layers = 0, Seen = 0, Models = 0, Air = 0, Lamps = 0; TSet<int32> Had; bool bBegun = false; };
static TArray<FString> GAudName; static int32 GAudAt = -1; static TMap<int32, FDsAud> GAud; static TArray<FString> GAudOut; static int32 GAudBad = 0;
bool ADsField::bLook = false; struct FDsAsk { TWeakObjectPtr<ADsFighter> F; TArray<FName> W; int32 At = 0; }; static TArray<FDsAsk> GAsk; static double GAskNext = 0; static FString GAskNow;

bool ADsField::AuditGo(const UObject* In, const FString& Part)
{
	ADsField* F = Of(In); if (!F) return false; GAudName.Reset(); GAud.Reset(); GAudOut.Reset(); GAudBad = 0; TSet<FString> Got;
	for (const auto& K : F->Kits) if (Part.IsEmpty() || K.Key.Contains(Part)) { GAudName.Add(K.Key); for (const auto& X : K.Value.Fx) Got.Add(X.Key); }
	for (const auto& C : F->Conf) if (C.Key.StartsWith(TEXT("g:")) && !Got.Contains(C.Key) && (Part.IsEmpty() || C.Key.Contains(Part))) GAudName.Add(C.Key.Mid(2));
	GAudName.Sort(); GAudAt = 0; bLook = true; GAsk.Reset(); UE_LOG(LogTemp, Display, TEXT("Ds: AUDIT %d effects"), GAudName.Num()); return true;
}

void ADsField::AuditAdd(int32 Nr, const FString& Name)
{
	const FLive* L = Lives.Find(Nr); if (!L) return; FString Who; if (const USceneComponent* C = L->On.Get()) if (const ADsFighter* F = Cast<ADsFighter>(C->GetOwner())) Who = F->Chr + TEXT(":"); else return; if (Who.IsEmpty() && GAsk.Num()) return;
	FDsAud& Au = GAud.Add(Nr); Au.Name = Who + Name; Au.T0 = Now; Au.Lamps = L->Lamps.Num(); for (const FSpot& S : Spots) if (S.Live == Nr) { const FEm& E = Ems[S.Em]; if (E.bGhost) continue; ++Au.Layers; if (!E.Mdl.IsEmpty()) ++Au.Models; else if (E.Tex == TEXT("~")) ++Au.Air; }
}

bool ADsField::AuditAll(const UObject* In)
{
	ADsField* F = Of(In); if (!F) return false; GAud.Reset(); GAudOut.Reset(); GAudBad = 0; GAsk.Reset(); GAudName.Reset(); TSet<FString> Got;
	for (const TWeakObjectPtr<ADsFighter>& Q : ADsFighter::All()) if (ADsFighter* V = Q.Get()) if (V->GetWorld() == F->GetWorld() && !V->bDead && !V->IsHidden() && V->GetMesh()->GetSkeletalMeshAsset()) { const FString K = V->Chr + FString::Printf(TEXT("_%d"), DsGive::Form(V)); if (Got.Contains(K)) continue; FDsAsk A1; A1.F = V; DsGive::Words(V, A1.W); if (!A1.W.Num()) { UE_LOG(LogTemp, Display, TEXT("Ds: AUDIT %s has nothing to say"), *V->Chr); continue; } Got.Add(K); V->SetActorTickEnabled(true); GAsk.Add(MoveTemp(A1)); }
	bLook = true; GAudAt = 0; GAskNext = F->Now; UE_LOG(LogTemp, Display, TEXT("Ds: AUDIT %d kinds of creatures"), GAsk.Num()); return true;
}

void ADsField::AuditSee(const FSpot& S, const FSheet& Sh)
{
	FDsAud* Au = S.Live > 0 ? GAud.Find(S.Live) : nullptr; if (!Au) return; double Sum = 0, Lum = 0; int32 N = 0;
	for (int32 q = 0; q + 3 < Sh.V.Num() && q < Sh.N * 4; q += 4)
	{
		const FDsCorner* V = &Sh.V[q]; const float Op = FMath::Max(V[0].D.Y, V[1].D.Y); if (Op <= 0.004f) continue; const double Ar = FVector3f::CrossProduct(V[1].P - V[0].P, V[3].P - V[0].P).Size(); const double L = FMath::Max3(V[0].C2.X, V[0].C2.Y, V[0].D.X); ++N; Sum += Ar * Op; Lum = FMath::Max(Lum, L * Op);
	}
	if (N) { Au->Had.Add(S.Em); Au->Quads = FMath::Max(Au->Quads, N); Au->Most = FMath::Max(Au->Most, Sum); Au->Bright = FMath::Max(Au->Bright, Lum); }
}

void ADsField::Audit()
{
	if (GAudAt < 0) return; const APlayerController* PC = GetWorld()->GetFirstPlayerController(); ADsFighter* P = PC ? Cast<ADsFighter>(PC->GetPawn()) : nullptr; if (!P || !PC->PlayerCameraManager) return;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); const FVector Fw = PC->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D(), At = Eye + Fw * 700 - FVector(0, 0, 60);
	if (GAsk.Num() && Now >= GAskNext)
	{
		GAskNext = Now + 0.9; bool bMore = false; for (FDsAsk& Q : GAsk) if (ADsFighter* V = Q.F.Get()) if (Q.At < Q.W.Num()) { DsGive::Say(V, Q.W[Q.At++]); bMore = true; } if (!bMore && !GAud.Num()) GAsk.Reset();
	}
	for (auto It = GAud.CreateIterator(); It; ++It)
	{
		FDsAud& Au = It.Value(); FLive* L = Lives.Find(It.Key()); const bool bEnd = !L || Now - Au.T0 > (Au.Name.Contains(TEXT("death")) ? 5.0 : 2.0); if (!bEnd) continue;
		const bool bBad = !Au.Quads && !Au.Models && !Au.Air && !Au.Lamps; GAudBad += bBad;
		GAudOut.Add(FString::Printf(TEXT("%s %s quads %d area %.0f bright %.4g layers seen %d of %d models %d push %d lamps %d life %.2f"), bBad ? TEXT("NOTHING") : TEXT("ok"), *Au.Name, Au.Quads, Au.Most, Au.Bright, Au.Had.Num(), FMath::Max(Au.Layers, Au.Had.Num()), Au.Models, Au.Air, Au.Lamps, Now - Au.T0));
		if (L && !GAsk.Num()) { int32 Nr = It.Key(); L->Stop = FMath::Max(0.0, Now - L->Start); L->Ends = 0; } It.RemoveCurrent();
	}
	static int32 Told = 0; if (GAudOut.Num() / 250 != Told) { Told = GAudOut.Num() / 250; FFileHelper::SaveStringArrayToFile(GAudOut, *(FPaths::ProjectSavedDir() / TEXT("Tour/fxaudit.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); UE_LOG(LogTemp, Display, TEXT("Ds: AUDIT %d of %d looked at, %d show nothing"), GAudOut.Num(), GAudName.Num(), GAudBad); }
	while (GAudAt < GAudName.Num() && GAud.Num() < 110)
	{
		const FString Nm = GAudName[GAudAt++]; bool bSkin = false; int32 Lay = 0; const FKit* K = Kits.Find(Nm); TArray<FString> Fx; if (K) for (const auto& X : K->Fx) Fx.Add(X.Key); else Fx.Add(TEXT("g:") + Nm);
		for (const FString& X : Fx) if (const TArray<int32>* C = Conf.Find(X)) for (const int32 i : *C) { bSkin |= Ems[i].bSkin; ++Lay; }
		USkeletalMeshComponent* M = P->GetMesh(); for (USkeletalMeshComponent* C : P->Worn()) if (C->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE) { M = C; break; } const int32 Nr = bSkin ? Start(Nm, M->GetSocketLocation(TEXT("pelvis")), FRotator::ZeroRotator, M, TEXT("pelvis"), 1) : Start(Nm, At, (-Fw).Rotation() + FRotator(0, -90, 0), nullptr, NAME_None, 1);
		if (Nr) { if (!GAud.Contains(Nr)) AuditAdd(Nr, Nm); if (FDsAud* Au = GAud.Find(Nr)) Au->Name = Nm; } else GAudOut.Add(FString::Printf(TEXT("REFUSED %s layers %d"), *Nm, Lay));
	}
	if (GAudAt >= GAudName.Num() && !GAud.Num() && !GAsk.Num()) { GAudAt = -1; bLook = false; GAudOut.Sort(); FFileHelper::SaveStringArrayToFile(GAudOut, *(FPaths::ProjectSavedDir() / TEXT("Tour/fxaudit.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); UE_LOG(LogTemp, Display, TEXT("Ds: AUDIT done, %d effects, %d show nothing"), GAudOut.Num(), GAudBad); }
}
#endif
