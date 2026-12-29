#include "DsGive.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsPrint.h"
#include "DsParts.h"
#include "DsEnemy.h"
#include "DsField.h"
#include "DsFighter.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DsGive
{

	struct FGen { FName On; TArray<FName> Off; FName Bone; FVector At = FVector::ZeroVector; FQuat Turn = FQuat::Identity; float Sec = 0; FString Kit;   float Wait = 0; TArray<float> OffWait; };
	struct FPic { double T = 0; FString Kit; FName Bone; float Sec = 0; ADsField::FHang Hang;   bool bKill = false; }; struct FWord { double T = 0, Len = 0; FName On, Off;   bool bStay = false; }; struct FFoot { double T = 0; FName Bone; bool bHard = false; };
	struct FBand { FName On, Off; float Life = -1; }; struct FGood { FName On, Off, Bone; FString Kit; };
	  struct FHide { double A = 0, Z = 0; FName Part; };
	struct FMove { TArray<FPic> Pic; TArray<FWord> Word; TArray<FFoot> Foot; TArray<FHide> Hide; };
	struct FBook { TMap<FString, TArray<FGen>> Group; TMap<FString, FString> Wear; TMap<FString, TMap<int32, FMove>> Move; TSet<FString> Walks; TMap<int32, int32> Form; TMap<int32, FBand> Ring; TMap<int32, FGood> Good; TMap<FString, int32> Size; TMap<FString, TMap<FName, TArray<float>>> Glow; };

	struct FOne { int32 Nr = 0; const FGen* G = nullptr; TWeakObjectPtr<USkeletalMeshComponent> C; double Until = -1; bool bClip = false;   bool bGoing = false;   bool bKill = false; };

	struct FSoon { const FGen* G = nullptr; TWeakObjectPtr<USkeletalMeshComponent> C; double At = 0; };
	struct FHas { TMap<int32, TWeakObjectPtr<USceneComponent>> Mark;   TArray<FOne> Live; TArray<FSoon> Soon; TArray<TPair<double, FName>> Later; TSet<FName> On;   TArray<FName> Held; int32 Again = 0; int32 Form = -1, Key = -1; uint32 Worn = 0; double T = -1; float Wait = 0; bool bDead = false, bMet = false;   int32 Blade = 0; TWeakObjectPtr<USceneComponent> BladeAt;   FName Hid; const TArray<float>* Shine = nullptr; const TArray<float>* ShineW = nullptr; double ShineWAt = 0; double ShineAt = 0; bool bShone = false; };
	static TMap<TWeakObjectPtr<ADsFighter>, FHas> Who;
	static const FName Always(TEXT("always")), DeathBegin(TEXT("DeathBegin")), Melt(TEXT("death_dissolve_vfx")), Embody(TEXT("player_embody")); static const FName Forms[4] = { NAME_None, TEXT("form1"), TEXT("form2"), TEXT("form3") };

	static const FBook& Book()
	{
		static FBook B; static bool bRead = false; if (bRead) return B; bRead = true;
		TArray<FString> L; if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxmore.txt")))) { UE_LOG(LogTemp, Warning, TEXT("Ds: fxmore.txt is missing")); return B; } { TArray<FString> Tk; if (FFileHelper::LoadFileToStringArray(Tk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_tk.txt")))) L.Append(Tk); Tk.Reset(); if (FFileHelper::LoadFileToStringArray(Tk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_all.txt")))) L.Append(Tk); Tk.Reset(); if (FFileHelper::LoadFileToStringArray(Tk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/glow.txt")))) L.Append(Tk); Tk.Reset(); if (FFileHelper::LoadFileToStringArray(Tk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_late.txt")))) L.Append(Tk); }
		auto Nm = [](const FString& S) { return S == TEXT("-") ? NAME_None : FName(*S); }; int32 N = 0;
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 3) continue; auto F = [&W](int32 I) { return W.IsValidIndex(I) ? FCString::Atof(*W[I]) : 0.f; }; auto I = [&W](int32 K) { return FCString::Atoi(*W[K]); }; const FString& Wd = W[0]; ++N;
			if (Wd == TEXT("gen") && W.Num() > 13) { FGen G; G.On = Nm(W[2]); TArray<FString> E; if (W[3] != TEXT("-")) W[3].ParseIntoArray(E, TEXT("|")); for (const FString& X : E) G.Off.Add(FName(*X)); G.Bone = Nm(W[4]); G.At = FVector(F(5), F(6), F(7)); G.Turn = FQuat(F(8), F(9), F(10), F(11)).GetNormalized(); G.Sec = F(12); G.Kit = W[13]; if (W.Num() > 14) G.Wait = F(14); if (W.Num() > 15) { TArray<FString> D; W[15].ParseIntoArray(D, TEXT("|")); for (const FString& X : D) G.OffWait.Add(FCString::Atof(*X)); } B.Group.FindOrAdd(W[1]).Add(G); }
			else if (Wd == TEXT("wear")) B.Wear.Add(W[1], W[2]);
			else if (Wd == TEXT("clip") && W.Num() > 6) B.Move.FindOrAdd(W[1]).FindOrAdd(I(2)).Pic.Add({ F(3), W[4], Nm(W[5]), F(6), ADsField::Hung(FString::Join(TArrayView<const FString>(W.GetData() + 1, 5), TEXT(" "))), W.Num() > 7 && W[7] == TEXT("kill") });
			else if (Wd == TEXT("say") && W.Num() > 6) B.Move.FindOrAdd(W[1]).FindOrAdd(I(2)).Word.Add({ F(3), F(4), Nm(W[5]), Nm(W[6]), W.Num() > 7 && W[7] == TEXT("stay") });
			else if (Wd == TEXT("foot") && W.Num() > 5) { B.Move.FindOrAdd(W[1]).FindOrAdd(I(2)).Foot.Add({ F(3), Nm(W[4]), W[5] == TEXT("hard") }); B.Walks.Add(W[1]); }
			else if (Wd == TEXT("hide") && W.Num() > 5) B.Move.FindOrAdd(W[1]).FindOrAdd(I(2)).Hide.Add({ F(3), F(4), Nm(W[5]) });
			else if (Wd == TEXT("form")) B.Form.Add(I(1), I(2));
			else if (Wd == TEXT("ring") && W.Num() > 4) B.Ring.Add(I(1), { Nm(W[2]), Nm(W[3]), F(4) });
			else if (Wd == TEXT("goods") && W.Num() > 4) { FGood G; if (W[2] == TEXT("say")) { G.On = Nm(W[3]); G.Off = Nm(W[4]); } else { G.Kit = W[3]; G.Bone = Nm(W[4]); } B.Good.Add(I(1), G); }
			else if (Wd == TEXT("size")) B.Size.Add(W[1].ToLower(), I(2));
			else if (Wd == TEXT("glow") && W.Num() > 5) { TArray<float>& G = B.Glow.FindOrAdd(W[1]).FindOrAdd(Nm(W[2])); G.Reset(); for (int32 k = 3; k < W.Num(); ++k) G.Add(F(k)); }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d lines of when and where, %d kinds of answer, %d things worn"), N, B.Group.Num(), B.Wear.Num()); return B;
	}

	static bool Near(const ADsFighter* F, double R)
	{
#if !UE_BUILD_SHIPPING
		if (ADsField::bLook) return true;
#endif
		 const APlayerController* PC = F->GetWorld()->GetFirstPlayerController(); return PC && PC->PlayerCameraManager && FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), F->GetActorLocation()) < R * R; }

	static FName Bone(const ADsFighter* F, const USkeletalMeshComponent* C, FName B)
	{
		if (B.IsNone() || C->DoesSocketExist(B)) return B; TArray<FString> Try; const FString N = B.ToString();
		if (N == TEXT("FX_fade_center")) { Try.Add(TEXT("pelvis")); Try.Add(F->Chr + TEXT("_pelvis")); Try.Add(TEXT("core")); Try.Add(F->Chr + TEXT("_spine")); } else if (N == TEXT("dmy_200_fx_01")) Try.Add(TEXT("spine1")); else Try.Add(F->Chr + TEXT("_") + N);
		for (const FString& X : Try) if (C->DoesSocketExist(FName(*X))) return FName(*X); return NAME_None;
	}

	static void Wearers(ADsFighter* F, TArray<TPair<USkeletalMeshComponent*, const TArray<FGen>*>>& R)
	{
		const FBook& B = Book(); auto Add = [&R, &B](USkeletalMeshComponent* C, const FString& N) { const FString* G = B.Wear.Find(N); const TArray<FGen>* A = G ? B.Group.Find(*G) : nullptr; if (A) R.Add({ C, A }); return A != nullptr; };
		if (F->Chr != TEXT("knight")) { const ADsEnemy* E = Cast<ADsEnemy>(F); if (F->GetMesh()->IsVisible() && !(E && Add(F->GetMesh(), FString::Printf(TEXT("n%d"), E->NpcId)))) Add(F->GetMesh(), F->Chr); if (F->GetMesh()->IsVisible()) Add(F->GetMesh(), F->Chr + TEXT("+")); return; }
		for (USkeletalMeshComponent* C : F->Worn())
		{
			const FString N = C->GetSkeletalMeshAsset()->GetName();
			if (N == TEXT("char_moves")) for (const TCHAR* P : { TEXT("m_8010_fluted_helm"), TEXT("m_8010_fluted_body"), TEXT("m_8010_fluted_arms"), TEXT("m_8010_fluted_legs") }) Add(C, P);
			else Add(C, N.StartsWith(TEXT("npc_")) ? FString(TEXT("face")) : N);
		}
		if (F->IsPlayerControlled()) Add(F->GetMesh(), TEXT("player"));
	}

	static int32 Put(ADsFighter* F, USkeletalMeshComponent* C, const FGen& G)
	{
		if (G.Bone == TEXT("FX_fade_center")) { FVector Fc; FRotator Fr; FName Fb; if (F->FadeCentre(Fc, Fr, Fb)) return ADsField::Play(F, G.Kit, Fc + Fr.RotateVector(G.At), Fr, C, Fb); }
		const FName B = Bone(F, C, G.Bone); const FTransform T = C->GetSocketTransform(B); const FQuat Q = T.GetRotation(); return ADsField::Play(F, G.Kit, T.GetLocation() + Q.RotateVector(G.At), (Q * G.Turn).Rotator(), C, B);
	}

	static void Begin(ADsFighter* F, FHas& H, USkeletalMeshComponent* C, const FGen& G, bool bLong)
	{
		const int32 Nr = Put(F, C, G); static TSet<const FGen*> Refused; bool bTold = false; if (!Nr) Refused.Add(&G, &bTold); if (!bTold && (F->IsPlayerControlled() || !Nr || G.Off.Num() || G.Wait > 0)) UE_LOG(LogTemp, Display, TEXT("Ds: GIVE %s on %s (%s, %.2f s after it): %d"), *G.Kit, *C->GetSkeletalMeshAsset()->GetName(), *G.On.ToString(), G.Wait, Nr);
		if (Nr && bLong) H.Live.Add({ Nr, &G, C, G.Sec > 0 ? F->GetWorld()->GetTimeSeconds() + G.Sec : -1., false });
	}

	static bool Shine(const ADsFighter* F, FHas& H, FName M)
	{
		const double Now = F->GetWorld()->GetTimeSeconds(); if (const TMap<FName, TArray<float>>* W = Book().Glow.Find(F->Chr + TEXT(":w"))) if (const TArray<float>* C = W->Find(M); C && C->Num() > 2) { H.ShineW = C; H.ShineWAt = Now; }
		const TMap<FName, TArray<float>>* G = Book().Glow.Find(F->Chr); const TArray<float>* C = G ? G->Find(M) : nullptr; if (!C || C->Num() < 3) return false; H.Shine = C; H.ShineAt = Now; return true;
	}

	struct FVeil { TWeakObjectPtr<USkeletalMeshComponent> C[2]; bool bNone = false; };
	static TMap<TWeakObjectPtr<USkeletalMeshComponent>, FVeil> GVeils;
	void Veil(USkeletalMeshComponent* M, bool bShade)
	{
		if (!M || !M->GetSkeletalMeshAsset() || !M->GetOwner()) return; FVeil* V = GVeils.Find(M);
		if (!V)
		{
			for (auto It = GVeils.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
			V = &GVeils.Add(M); TArray<int32> Thin; for (int32 i = 0; i < M->GetNumMaterials(); ++i) if (const UMaterialInterface* X = M->GetMaterial(i)) if (X->GetName().Contains(TEXT("dragon_wing"))) Thin.Add(i);
			V->bNone = !Thin.Num() || Thin.Num() == M->GetNumMaterials(); if (V->bNone) return;
			for (int32 k = 0; k < 2; ++k)
			{
				USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(M->GetOwner()); C->SetupAttachment(M); C->SetSkeletalMesh(M->GetSkeletalMeshAsset()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetRenderInMainPass(false); C->SetRenderInDepthPass(false); C->SetVisibleInRayTracing(false); C->SetAffectDynamicIndirectLighting(false); C->SetAffectDistanceFieldLighting(false); C->bReceivesDecals = false; C->SetCastShadow(true); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->RegisterComponent();
				for (int32 i = 0; i < M->GetNumMaterials(); ++i) C->SetMaterial(i, M->GetMaterial(i)); C->SetLeaderPoseComponent(M, true); for (int32 Ld = 0; Ld < C->GetNumLODs(); ++Ld) for (int32 i = 0; i < M->GetNumMaterials(); ++i) C->ShowMaterialSection(i, -1, Thin.Contains(i) == (k == 1), Ld); V->C[k] = C;
			}
			M->SetCastShadow(false); UE_LOG(LogTemp, Display, TEXT("Ds: %s: the skin of its wings (%d of %d surfaces) has a shadow of its own"), *M->GetSkeletalMeshAsset()->GetName(), Thin.Num(), M->GetNumMaterials());
		}
		if (V->bNone) return; static TWeakObjectPtr<ADirectionalLight> Sun; if (!Sun.IsValid() || Sun->GetWorld() != M->GetWorld()) for (TActorIterator<ADirectionalLight> I(M->GetWorld()); I; ++I) { Sun = *I; break; }
		const FVector Way = Sun.IsValid() ? Sun->GetActorForwardVector() * 300 : FVector::ZeroVector; bShade = bShade && M->IsVisible();
		for (int32 k = 0; k < 2; ++k) if (USkeletalMeshComponent* C = V->C[k].Get()) { C->SetWorldLocationAndRotation(M->GetComponentLocation() + (k ? Way : FVector::ZeroVector), M->GetComponentQuat()); if (C->CastShadow != bShade) C->SetCastShadow(bShade); }
	}

	static void Shining(ADsFighter* F, FHas& H)
	{
		if (F->Chr == TEXT("c5130") || F->Chr == TEXT("c5120")) Veil(F->GetMesh(), !F->bDead);
		if (!H.bShone) { H.bShone = true;  if (!(F->bDead && Shine(F, H, TEXT("StartingOffDead")))) Shine(F, H, TEXT("begin")); }
		const double Now = F->GetWorld()->GetTimeSeconds(); auto At = [Now](const TArray<float>*& Curve, double From)
		{
			const TArray<float>& C = *Curve; const int32 N = (C.Num() - 1) / 2; const float T = float(Now - From) * C[0]; float V = C[2 * N];
			for (int32 k = 0; k < N; ++k) if (T <= C[1 + 2 * k]) { V = k == 0 ? C[2] : FMath::Lerp(C[2 * k], C[2 + 2 * k], (T - C[2 * k - 1]) / FMath::Max(C[1 + 2 * k] - C[2 * k - 1], 1e-4f)); break; }
			if (C[0] == 0 || T >= C[2 * N - 1]) Curve = nullptr; return FVector4(1 + V, 1, 1, 1);
		};
		if (H.Shine) F->GetMesh()->SetCustomPrimitiveDataVector4(0, At(H.Shine, H.ShineAt));
		if (H.ShineW) { const FVector4 V = At(H.ShineW, H.ShineWAt); for (USceneComponent* K : F->GetMesh()->GetAttachChildren()) if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(K)) C->SetCustomPrimitiveDataVector4(0, V); }
	}

	static void Tell(ADsFighter* F, FHas& H, FName M)
	{
		if (M.IsNone()) return; Shine(F, H, M); if (F->bDead && M.ToString().EndsWith(TEXT("_death_vfx"))) F->FadeOwn(); const double Now = F->GetWorld()->GetTimeSeconds();
		for (int32 i = H.Live.Num() - 1; i >= 0; --i) if (FOne& X = H.Live[i]; X.G && X.G->Off.Contains(M))
		{
			const int32 k = X.G->Off.Find(M); const float Lag = X.G->OffWait.IsValidIndex(k) ? X.G->OffWait[k] : 0.f;
			if (Lag > 0) { if (!X.bGoing) { X.Until = X.Until >= 0 ? FMath::Min(X.Until, Now + Lag) : Now + Lag; X.bGoing = true; } continue; }
			ADsField::End(F, X.Nr); H.Live.RemoveAt(i);
		}
		TArray<TPair<USkeletalMeshComponent*, const TArray<FGen>*>> W; Wearers(F, W); if (H.Held.Num()) for (const auto& P : W) for (const FGen& G : *P.Value) if (G.Off.Contains(M)) H.Held.Remove(G.On);
		for (const auto& P : W) for (const FGen& G : *P.Value)
		{
			if (G.On != M) continue; const bool bLong = G.Sec > 0 || G.Off.Num() || M == Always;
			if (bLong && H.Live.ContainsByPredicate([&G, &P](const FOne& X) { return X.G == &G && X.C == P.Key && !X.bGoing; })) continue;
			if (G.Wait > 0) { if (!H.Soon.ContainsByPredicate([&G, &P](const FSoon& X) { return X.G == &G && X.C == P.Key; })) H.Soon.Add({ &G, P.Key, Now + G.Wait }); continue; }
			Begin(F, H, P.Key, G, bLong);
		}
		if (M == Melt && H.Form == 3) Tell(F, H, TEXT("gone3"));
	}

	static void ShowPart(USkeletalMeshComponent* M, FName Part, bool bShow)
	{
		if (!M || Part.IsNone() || !M->GetSkeletalMeshAsset() || !M->GetSkeletalMeshRenderData()) return; const TArray<FSkeletalMaterial>& Ms = M->GetSkeletalMeshAsset()->GetMaterials(); const FString P = Part.ToString(); const auto& Lods = M->GetSkeletalMeshRenderData()->LODRenderData;
		for (int32 Lod = 0; Lod < Lods.Num(); ++Lod) for (int32 Sc = 0; Sc < Lods[Lod].RenderSections.Num(); ++Sc) { const int32 Mi = Lods[Lod].RenderSections[Sc].MaterialIndex; if (Ms.IsValidIndex(Mi) && Ms[Mi].MaterialSlotName.ToString().Contains(P)) M->ShowMaterialSection(Mi, Sc, bShow, Lod); }
	}

	static void Leave(ADsFighter* F, FHas& H)
	{
		if (!H.Hid.IsNone()) { ShowPart(F->GetMesh(), H.Hid, true); H.Hid = NAME_None; }
		for (int32 i = H.Live.Num() - 1; i >= 0; --i) if (H.Live[i].bClip) { ADsField::End(F, H.Live[i].Nr); H.Live.RemoveAt(i); }
		const TArray<TPair<double, FName>> L = MoveTemp(H.Later); H.Later.Reset(); for (const auto& X : L) Tell(F, H, X.Value);
	}

	int32 Form(const ADsFighter* F)
	{
		if (!F) return 0; if (F->IsPlayerControlled() && DsOnline::Side()) return DsOnline::Side() == 1 ? 2 : 3; if (const ADsGuest* Gs = Cast<ADsGuest>(F)) return Gs->FormAs ? 1 : Gs->Side == 0 ? 0 : Gs->Side == 1 ? 2 : 3; if (F->IsPlayerControlled()) return Ds::Save.bStarted && Ds::Save.bSoulForm ? 1 : 0; if (F->bPerson) { if (const FDsPerson* Q = Ds::Person(F->Ent, F)) if (Q->Draw) return Q->Draw == 1 ? 2 : 3;   if (F->Ent == 231) return 3; }
		const ADsEnemy* E = Cast<ADsEnemy>(F); const int32* N = E ? Book().Form.Find(E->NpcId) : nullptr; return N ? FMath::Clamp(*N, 0, 3) : 0;
	}
	bool Feet(const FString& Chr) { return Book().Walks.Contains(Chr); }
	int32 Size(const UStaticMesh* M) { const int32* N = M ? Book().Size.Find(M->GetName().ToLower()) : nullptr; return N ? *N : 0; }
	  static TMap<TWeakObjectPtr<ADsFighter>, TArray<TPair<FString, int32>>> GOnBlade;

	static const TCHAR* CoatLayer(const FString& Kit) { return Kit.StartsWith(TEXT("sticky_white_slime")) ? TEXT("WebBlend") : Kit.Contains(TEXT("turpentine")) ? TEXT("FireBlend") : nullptr; }
	bool EdgesOf(const FString& Mesh, TArray<FVector3f>& Out, float& Mult, FVector3f& Half)
	{
		static TMap<FString, TArray<float>> All; static bool bRead = false; if (!bRead) { bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/blades.txt"))); for (const FString& S : L) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 9) continue; TArray<float>& V = All.Add(W[0].ToLower()); for (int32 q = 1; q < W.Num(); ++q) V.Add(FCString::Atof(*W[q])); } }
		const TArray<float>* V = All.Find(Mesh); if (!V) return false; const int32 Ne = int32((*V)[0]); if (Ne < 1 || V->Num() < 2 + Ne * 6) return false; for (int32 q = 0; q < Ne * 2; ++q) Out.Add(FVector3f((*V)[1 + q * 3], (*V)[2 + q * 3], (*V)[3 + q * 3]));
		Mult = (*V)[1 + Ne * 6]; if (V->Num() > 4 + Ne * 6) Half = FVector3f((*V)[2 + Ne * 6], (*V)[3 + Ne * 6], (*V)[4 + Ne * 6]); return Mult > 0;
	}
	int32 Blade(ADsFighter* F, const FString& Kit)
	{
		UStaticMeshComponent* C = F ? F->RHand.Get() : nullptr; const int32 N = C ? Size(C->GetStaticMesh()) : 0; if (!N) return 0;
		ADsField::bHoldParent = !ADsField::bOnlySwing; const int32 Nr = ADsField::Play(F, Kit + FString::FromInt(N), C->GetComponentLocation(), C->GetComponentRotation(), C); ADsField::bHoldParent = false;

		static TMap<FString, TArray<FVector3f>> Edges; static TMap<FString, float> Mults; static TMap<FString, FVector2f> Thicks; static bool bRead = false;
		if (!bRead) { bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/blades.txt"))); for (const FString& S : L) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 2) continue; const int32 Ne = FCString::Atoi(*W[1]); if (W.Num() < 2 + Ne * 6) continue; TArray<FVector3f>& E = Edges.Add(W[0].ToLower()); for (int32 q = 0; q < Ne * 2; ++q) E.Add(FVector3f(FCString::Atof(*W[2 + q * 3]), FCString::Atof(*W[3 + q * 3]), FCString::Atof(*W[4 + q * 3]))); if (W.Num() > 2 + Ne * 6) Mults.Add(W[0].ToLower(), FCString::Atof(*W[2 + Ne * 6])); if (W.Num() > 5 + Ne * 6) Thicks.Add(W[0].ToLower(), FVector2f(FCString::Atof(*W[3 + Ne * 6]), FCString::Atof(*W[5 + Ne * 6]))); } }
		if (const TArray<FVector3f>* E = Nr ? Edges.Find(C->GetStaticMesh()->GetName().ToLower()) : nullptr) { const FString Nm = C->GetStaticMesh()->GetName().ToLower(); const float Mu = Mults.FindRef(Nm); const FVector2f* const Th = Thicks.Find(Nm); ADsField::Edges(F, Nr, *E, CoatLayer(Kit) || Mu <= 0 ? 1.f : Mu / 0.45f, Th ? *Th : FVector2f(3.5f, 1.f)); }
		if (Nr && !ADsField::bOnlySwing) { GOnBlade.FindOrAdd(F).Add({ Kit, Nr }); if (const TCHAR* Ly = CoatLayer(Kit)) Burn(C, true, Ly); }
		return Nr;
	}
	void Burn(UStaticMeshComponent* C, bool bOn, FName Layer)
	{
		if (!C) return; static const FName Tag(TEXT("dsburn"));
		if (!bOn) { if (C->ComponentHasTag(Tag)) { C->EmptyOverrideMaterials(); C->ComponentTags.Remove(Tag); } return; }

		for (int32 k = 0; k < C->GetNumMaterials(); ++k) if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k)) D->SetScalarParameterValue(Layer, 1.f);
		C->ComponentTags.AddUnique(Tag);
	}
	void Unblade(int32 Nr) { if (!Nr) return; for (auto It = GOnBlade.CreateIterator(); It; ++It) { bool bWas = false; for (const auto& X : It.Value()) if (X.Value == Nr && CoatLayer(X.Key)) bWas = true; It.Value().RemoveAll([Nr](const TPair<FString, int32>& X) { return X.Value == Nr; }); if (bWas && It.Key().IsValid()) { UStaticMeshComponent* C = It.Key()->RHand.Get(); Burn(C, false); for (const auto& X : It.Value()) if (const TCHAR* Ly = CoatLayer(X.Key)) Burn(C, true, Ly); }   if (!It.Key().IsValid() || !It.Value().Num()) It.RemoveCurrent(); } }
	void Swung(ADsFighter* F)
	{
		static const bool bRestart = false; if (!bRestart) return;
		TArray<TPair<FString, int32>>* L = GOnBlade.Find(F); if (!L) return; if (!L->Num()) { GOnBlade.Remove(F); return; }
		const TArray<TPair<FString, int32>> Now = *L; ADsField::bOnlySwing = true; for (const auto& X : Now) { const int32 Nr = Blade(F, X.Key); UE_LOG(LogTemp, Verbose, TEXT("Ds: swing trail %s: %d"), *X.Key, Nr); if (FParse::Param(FCommandLine::Get(), TEXT("SwingLog"))) UE_LOG(LogTemp, Display, TEXT("Ds: swing trail %s: %d"), *X.Key, Nr); } ADsField::bOnlySwing = false;
	}
	void Words(ADsFighter* F, TArray<FName>& Out) { TArray<TPair<USkeletalMeshComponent*, const TArray<FGen>*>> W; Wearers(F, W); for (const auto& P : W) for (const FGen& G : *P.Value) Out.AddUnique(G.On); }
	void Say(ADsFighter* F, FName M) { if (F && F->GetWorld()) Tell(F, Who.FindOrAdd(F), M); }

	void Goods(ADsFighter* F, int32 Id)
	{
		const FGood* G = F ? Book().Good.Find(Id) : nullptr; if (!G) return; USkeletalMeshComponent* M = F->GetMesh();
		if (!G->Kit.IsEmpty()) { const FName B = Bone(F, M, G->Bone); ADsField::Play(F, G->Kit, M->GetSocketLocation(B), FRotator(0, F->GetActorRotation().Yaw - 90, 0), M, B); return; }
		FHas& H = Who.FindOrAdd(F); Tell(F, H, G->On); H.Later.Add({ F->GetWorld()->GetTimeSeconds() + FMath::Max(0.f, F->CurLen() - F->Now()), G->Off });
	}

	void Step(ADsFighter* F, FName Bn, bool bHard, bool bWetFoot, bool bWetGround)
	{
		if (!F || !Near(F, 3000)) return; USkeletalMeshComponent* M = F->GetMesh(); if (!M->DoesSocketExist(Bn)) return; const FVector At = M->GetSocketLocation(Bn);
		FHitResult H; FCollisionQueryParams Q(NAME_None, true, F); Q.bReturnFaceIndex = true; for (const auto& P : ADsFighter::All()) if (P.IsValid()) Q.AddIgnoredActor(P.Get());
		if (!ADsField::Feet(F->GetWorld(), H, At + FVector(0, 0, 50), At - FVector(0, 0, 90), Q)) return;
		FString G = ADsField::Ground(F->GetWorld(), H), N; if (DsPrint::Step(F, Bn, H, G)) bWetFoot = true; if (UPrimitiveComponent* C = H.GetComponent()) { int32 Part = 0; const UMaterialInterface* Mt = H.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Part) : nullptr; if (!Mt) Mt = C->GetMaterial(0); if (Mt) N = Mt->GetName().ToLower(); }
		if (G == TEXT("water_ankle")) G = N.Contains(TEXT("puddle")) ? TEXT("water_puddle") : TEXT("water_ankle_deep"); else if (G == TEXT("blood_ankle")) G = TEXT("blood_ankle_deep"); else if (G == TEXT("metal")) G = TEXT("iron"); else if (G == TEXT("rotted_wood")) G = TEXT("wood_rotten");
		const TCHAR* Kind = F->Chr == TEXT("c1030") ? TEXT("stomp_") : Form(F) ? TEXT("footstep_soul_") : TEXT("footstep_");
		ADsField::Play(F, FString(Kind) + G + (bWetGround ? TEXT("_wet_surface") : bWetFoot ? TEXT("_wet_foot") : TEXT("_dry")) + (bHard ? TEXT("_hard") : TEXT("_soft")), H.ImpactPoint, FRotator(0, F->GetActorRotation().Yaw - 90, 0));
	}

	void Clip(ADsFighter* F, double T0, double T1, int32 Key)
	{
		if (!F || T0 == T1 || Key < 0) return; const TMap<int32, FMove>* All = Book().Move.Find(F->Chr); if (!All) return; FHas& H = Who.FindOrAdd(F);

		const FMove* V = F->CurHeld >= 0 ? All->Find(F->CurHeld) : nullptr; if (!V) V = All->Find(Key);
		if (Key != H.Key || FMath::Abs(T0 - H.T) > 1e-3) Leave(F, H); H.Key = Key; H.T = T1; if (!V) return; const double Now = F->GetWorld()->GetTimeSeconds(), Len = F->CurLen();
		auto Span = [F, V, &H, Now](double A, double Z, bool bEnd)
		{
			auto In = [A, Z, bEnd](double T) { return T >= A && (bEnd ? T <= Z + 0.05 : T < Z); }; USkeletalMeshComponent* M = F->GetMesh();
			for (const FFoot& X : V->Foot) if (In(X.T)) Step(F, X.Bone, X.bHard);
			for (const FWord& X : V->Word) if (In(X.T)) { if (X.bStay) H.Held.AddUnique(X.On); Tell(F, H, X.On); if (X.Len > 0 && !X.Off.IsNone()) H.Later.Add({ Now + X.Len, X.Off }); }
			for (const FPic& X : V->Pic) if (In(X.T))
			{
				if (X.Hang.bOn && (X.Hang.Bone.IsNone() || M->DoesSocketExist(X.Hang.Bone))) { const int32 Nw = ADsField::PlayHung(F, X.Kit, X.Hang, H.Key, X.T); if (Nw && X.Sec > 0) H.Live.Add({ Nw, nullptr, M, Now + X.Sec, true, false, X.bKill }); continue; }
				const FName B = Bone(F, M, X.Bone); const bool bB = !B.IsNone(); const FVector At = bB ? M->GetSocketLocation(B) : M->GetComponentLocation();
				const int32 Nr = ADsField::Play(F, X.Kit, At, FRotator(0, F->GetActorRotation().Yaw - 90, 0), M, B); if (Nr && X.Sec > 0) H.Live.Add({ Nr, nullptr, M, Now + X.Sec, true, false, X.bKill });
				  static const bool bClipLog = FParse::Param(FCommandLine::Get(), TEXT("ClipLog")); if (bClipLog) UE_LOG(LogTemp, Display, TEXT("Ds: %s gives off %s in clip %d at %.3f s on %s, %s: %d"), *F->Chr, *X.Kit, H.Key, X.T, bB ? *B.ToString() : TEXT("-"), *At.ToCompactString(), Nr);
			}
		};
		if (T1 < T0) { if (F->bLoopCur) Span(T0, Len, true); Span(0, T1, false); } else Span(T0, T1, !F->bLoopCur && T1 >= Len - 1e-4);
		FName Hide = NAME_None; for (const FHide& X : V->Hide) if (T1 >= X.A && T1 < X.Z) Hide = X.Part;
		if (Hide != H.Hid) { if (!H.Hid.IsNone()) ShowPart(F->GetMesh(), H.Hid, true); if (!Hide.IsNone()) ShowPart(F->GetMesh(), Hide, false); H.Hid = Hide; }
	}

	static FVector BladeWay(const ADsFighter* F)
	{
		static FVector Way = FVector::ZeroVector; if (!Way.IsZero()) return Way;
		const FDsWep* W = Ds::Wep.Find(20100); UDsFiles* Fs = UDsFiles::Get(F); UStaticMesh* M = W && Fs ? Fs->Weapon(W->Model) : nullptr; if (!M) return FVector::ForwardVector;
		const FBox B = M->GetBoundingBox(); const FVector S = B.GetSize(); const int32 A = S.X > S.Y ? (S.X > S.Z ? 0 : 2) : (S.Y > S.Z ? 1 : 2); Way = FVector::ZeroVector; Way[A] = FMath::Abs(B.Max[A]) > FMath::Abs(B.Min[A]) ? 1 : -1; return Way;
	}

	static UStaticMeshComponent* HeldBlade(ADsFighter* F)
	{
		TArray<UStaticMeshComponent*> Cs; F->GetComponents<UStaticMeshComponent>(Cs); UStaticMeshComponent* Best = nullptr;
		for (UStaticMeshComponent* C : Cs) { if (!C || !C->IsVisible() || !C->GetStaticMesh() || C->GetAttachParent() != F->GetMesh() || C->GetStaticMesh()->GetName().Contains(TEXT("shield"))) continue; if (C->GetAttachSocketName() == TEXT("r_weapon") || C->GetAttachSocketName() == TEXT("sword")) return C; if (!Best) Best = C; }
		return Best;
	}
	static void Burning(ADsFighter* F, FHas& H, bool bNear)
	{
		const ADsEnemy* E = Cast<ADsEnemy>(F); bool bWant = E && E->Info && !F->bDead && !F->IsHidden() && bNear;
		if (bWant) { bWant = false; for (const int32 Id : E->Info->Sp) if (const FDsSp* P = Ds::Sp.Find(Id)) if (P->Fx == 1) bWant = true; }
		if (!bWant || !H.BladeAt.IsValid()) { if (H.Blade) { ADsField::End(F, H.Blade); Burn(HeldBlade(F), false); } H.Blade = 0; }
		if (!bWant) { if (H.BladeAt.IsValid()) H.BladeAt->DestroyComponent(); H.BladeAt = nullptr; return; }
		if (H.Blade) return;

		const TMap<int32, FDsBeh>* Beh = Ds::NBeh.Find(E->Info->Var); if (!Beh) return; const TPair<FName, FVector>* P0 = nullptr, *P1 = nullptr;
		TArray<int32> Js; Beh->GetKeys(Js); Js.Sort();
		for (const int32 J : Js) { const FDsBeh& X = (*Beh)[J]; const FDsAtk* A = X.Ref == 0 ? Ds::Atk.Find(X.Atk) : nullptr; if (!A || A->Phys <= 0) continue; for (const FVector& S : A->Shape) { const auto* P = E->Dmy.Find((int32)S.Y); const auto* Q = E->Dmy.Find((int32)S.Z); if (P && Q && P->Key == Q->Key && !P->Value.Equals(Q->Value, 1)) { P0 = P; P1 = Q; break; } } if (P0) break; }
		if (!P0) return; if (P0->Value.SizeSquared() > P1->Value.SizeSquared()) Swap(P0, P1);
		const FVector Way = P1->Value - P0->Value; const double Len = Way.Size() / 100; const int32 N = 1 + (Len >= 0.201) + (Len >= 0.401) + (Len >= 0.601) + (Len >= 0.801);
		USceneComponent* C = H.BladeAt.Get();
		if (!C) { C = NewObject<USceneComponent>(F, MakeUniqueObjectName(F, USceneComponent::StaticClass(), TEXT("FxAt"))); C->SetupAttachment(F->GetMesh(), P0->Key); C->RegisterComponent(); F->AddInstanceComponent(C); H.BladeAt = C; }
		C->SetRelativeLocationAndRotation(P0->Value, FQuat::FindBetweenNormals(BladeWay(F), Way.GetSafeNormal()));
		H.Blade = ADsField::Play(F, TEXT("turpentine_size") + FString::FromInt(N), C->GetComponentLocation(), C->GetComponentRotation(), C);
		if (H.Blade) Burn(HeldBlade(F), true);
	}

	struct FOwn { TWeakObjectPtr<UStaticMeshComponent> C; FString Kit; int32 Nr = 0; double Till = -1; }; static TMap<TWeakObjectPtr<ADsFighter>, TArray<FOwn>> GOwn;
	static FString OwnKit(const ADsFighter* F, const UStaticMeshComponent* C, bool bSwing)
	{
		if (!C || !C->GetStaticMesh() || !C->IsVisible()) return FString(); const FString N = C->GetStaticMesh()->GetName().ToLower();
		if (bSwing) return N.Contains(TEXT("largeswordofmoonlight")) ? TEXT("large_sword_of_moonlight_swing") : N.Contains(TEXT("reaperscythe")) ? TEXT("player_reaper_scythe_trail") : FString();
		if (N.Contains(TEXT("largeswordofmoonlight"))) return TEXT("large_sword_of_moonlight_aura");
		if (N.Contains(TEXT("stormruler"))) { const UDsParts* Pa = F->GetWorld()->GetSubsystem<UDsParts>(); return Pa && Pa->Here() == TEXT("Storms43") ? TEXT("storm_ruler_aura") : FString(); }
		if (F->Chr == TEXT("c2100") && N == TEXT("wp_spear")) return TEXT("depraved_one_flaming_spear_fx"); if (F->Chr == TEXT("c2110") && N == TEXT("wp_spear_small")) return TEXT("scale_miner_short_spear_fx"); if (F->Chr == TEXT("c2110") && N == TEXT("wp_spear_large")) return TEXT("scale_miner_large_spear_fx"); return FString();
	}
	static void Owned(ADsFighter* F, bool bNear)
	{
		TArray<UStaticMeshComponent*> Cs; if (F->RHand) Cs.Add(F->RHand); if (const ADsEnemy* E = Cast<ADsEnemy>(F)) for (const TObjectPtr<UStaticMeshComponent>& P : E->PartMeshes) if (P) Cs.Add(P); TArray<FOwn>* L = GOwn.Find(F); if (!Cs.Num() && !L) return; const bool bOk = bNear && !F->bDead && !F->IsHidden(); const double Now = F->GetWorld()->GetTimeSeconds();
		if (L) for (int32 i = L->Num() - 1; i >= 0; --i) { FOwn& X = (*L)[i]; const bool bSw = X.Till >= 0; if (bOk && X.C.IsValid() && Cs.Contains(X.C.Get()) && OwnKit(F, X.C.Get(), bSw) == X.Kit && (!bSw || Now < X.Till)) continue; ADsField::End(F, X.Nr); L->RemoveAt(i); }
		if (bOk) for (UStaticMeshComponent* C : Cs) { const FString K = OwnKit(F, C, false); if (K.IsEmpty()) continue; TArray<FOwn>& M = GOwn.FindOrAdd(F); if (M.ContainsByPredicate([C](const FOwn& X) { return X.C.Get() == C && X.Till < 0; })) continue; FOwn O; O.C = C; O.Kit = K; O.Nr = ADsField::Play(F, K, C->GetComponentLocation(), C->GetComponentRotation(), C); if (O.Nr) { UE_LOG(LogTemp, Display, TEXT("Ds: %s has %s on %s"), *F->Chr, *K, *C->GetStaticMesh()->GetName()); M.Add(O); } }
		if (L && !L->Num()) GOwn.Remove(F);
	}
	void Swing(ADsFighter* F, float Left)
	{
		if (!F || !F->RHand) return; UStaticMeshComponent* C = F->RHand; const FString K = OwnKit(F, C, true); if (K.IsEmpty()) return; TArray<FOwn>& M = GOwn.FindOrAdd(F); const double T = F->GetWorld()->GetTimeSeconds() + FMath::Max(0.05f, Left) + 0.12;
		if (FOwn* X = M.FindByPredicate([C](const FOwn& Q) { return Q.C.Get() == C && Q.Till >= 0; })) { X->Till = T; return; } FOwn O; O.C = C; O.Kit = K; O.Till = T; O.Nr = ADsField::Play(F, K, C->GetComponentLocation(), C->GetComponentRotation(), C); if (O.Nr) M.Add(O);
	}

	static void Mark(ADsFighter* F, FHas& H)
	{
		if (!F->IsPlayerControlled()) return; TSet<int32> Now;
		for (int32 i = H.Live.Num() - 1; i >= 0; --i)
		{
			const FOne& X = H.Live[i]; Now.Add(X.Nr); TWeakObjectPtr<USceneComponent>& Mk = H.Mark.FindOrAdd(X.Nr);
			if (Mk.IsValid() && !Mk->IsVisible()) { ADsField::End(F, H.Live[i].Nr); Mk->DestroyComponent(); H.Mark.Remove(X.Nr); H.Live.RemoveAt(i); continue; }
			if (Mk.IsValid() || !X.C.IsValid() || !X.C->GetSkeletalMeshAsset()) continue;
			const FName B = X.G ? Bone(F, X.C.Get(), X.G->Bone) : NAME_None; const FString Kit = X.G ? X.G->Kit : FString(TEXT("clip effect"));
			const FString N = FString::Printf(TEXT("fx %s @ %s %s"), *Kit, *X.C->GetSkeletalMeshAsset()->GetName(), *B.ToString());
			USceneComponent* C = NewObject<USceneComponent>(F, MakeUniqueObjectName(F, USceneComponent::StaticClass(), FName(*N.Replace(TEXT("."), TEXT("_")))));
			C->SetupAttachment(X.C.Get(), B); C->RegisterComponent(); F->AddInstanceComponent(C); Mk = C;
		}
		for (auto It = H.Mark.CreateIterator(); It; ++It) if (!Now.Contains(It.Key())) { if (It.Value().IsValid()) It.Value()->DestroyComponent(); It.RemoveCurrent(); }
	}

	void Rest(ADsFighter* F) { if (FHas* H = F ? Who.Find(F) : nullptr) { for (FOne& X : H->Live) if (X.G) ADsField::End(F, X.Nr); H->Live.RemoveAll([](const FOne& X) { return X.G != nullptr; }); H->On.Reset(); H->Again = 0; } }

	void Tick(ADsFighter* F, float Dt)
	{
		if (!F || !F->GetWorld() || !F->GetMesh()) return; FHas& H = Who.FindOrAdd(F); const double Now = F->GetWorld()->GetTimeSeconds(); Mark(F, H); Shining(F, H);
		for (int32 i = H.Live.Num() - 1; i >= 0; --i) if (H.Live[i].Until >= 0 && Now >= H.Live[i].Until) { if (H.Live[i].bKill) ADsField::Kill(F, H.Live[i].Nr); else ADsField::End(F, H.Live[i].Nr); H.Live.RemoveAt(i); }
		for (int32 i = 0; i < H.Soon.Num();) if (Now >= H.Soon[i].At) { const FSoon S = H.Soon[i]; H.Soon.RemoveAt(i); if (USkeletalMeshComponent* C = S.C.Get()) Begin(F, H, C, *S.G, S.G->Sec > 0 || S.G->Off.Num()); } else ++i;
		for (int32 i = 0; i < H.Later.Num();) if (Now >= H.Later[i].Key) { const FName M = H.Later[i].Value; H.Later.RemoveAt(i); Tell(F, H, M); } else ++i;
		if (F->bDead && !H.bDead) Tell(F, H, DeathBegin); if (!F->bDead && H.bDead) { H.Held.Reset(); H.bShone = false; } H.bDead = F->bDead;
		if ((H.Wait -= Dt) > 0) return; H.Wait = 0.1f; const bool bYou = F->IsPlayerControlled(); if ((bYou && !Ds::Save.bStarted) || !ADsField::Of(F)) return;

		uint32 Wn = 1; for (const USkeletalMeshComponent* C : F->Worn()) Wn = HashCombine(Wn, GetTypeHash(C)); if (F->IsHidden()) Wn = 0;
		const bool bNear = Near(F, H.On.Num() ? 11000 : 10000);
		if (!bYou) Burning(F, H, Near(F, H.Blade ? 11000 : 10000));
		Owned(F, Near(F, 6000));
		const bool bOne = Wn && H.Worn && bNear && F->Chr != TEXT("knight") && F->GetMesh()->IsVisible(); if (bOne) H.Worn = Wn;
		if (Wn != H.Worn || (!bNear && H.On.Num())) { for (FOne& X : H.Live) if (X.G) ADsField::End(F, X.Nr); H.Live.RemoveAll([](const FOne& X) { return X.G != nullptr; }); H.On.Reset(); H.Worn = Wn; }

		const int32 Was = H.Form; H.Form = Form(F); if (bYou && Was == 1 && H.Form == 0 && !F->bDead) Tell(F, H, Embody); if (!Wn || !bNear) return;
		if (H.Held.Num() && --H.Again <= 0) { H.Again = 5; const TArray<FName> Hs = H.Held; for (const FName& M : Hs) Tell(F, H, M); }
		if (!H.bMet) { H.bMet = true; if (H.Form == 3 && !F->bDead) Tell(F, H, TEXT("begin3")); }
		TMap<FName, FName> Want; if (!F->bDead) { Want.Add(Always); if (H.Form) Want.Add(Forms[H.Form], FName(*(TEXT("-") + Forms[H.Form].ToString()))); }
		if (bYou && !F->bDead) for (const int32 Id : Ds::Save.Ring) if (const FBand* R = Book().Ring.Find(Id)) if (R->Life < 0 || F->Hp <= F->HpMax * R->Life / 100) Want.Add(R->On, R->Off);
		static TMap<FName, FName> Ends; for (auto It = H.On.CreateIterator(); It; ++It) if (*It != Always && !Want.Contains(*It)) { const FName M = *It; It.RemoveCurrent(); if (const FName* E = Ends.Find(M)) Tell(F, H, *E); }
		for (const auto& X : Want) if (!H.On.Contains(X.Key)) { H.On.Add(X.Key); Ends.Add(X.Key, X.Value); Tell(F, H, X.Key); }
		static double Swept = 0; if (Now < Swept || Now > Swept + 10) { Swept = Now; for (auto It = Who.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent(); }
	}
}
