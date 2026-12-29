#include "DsFilm.h"
#include "DsWords.h"
#include "DsGive.h"
#include "DsCleanBody.h"
#include "DsCleanLib.h"
#include "DsData.h"
#include "DsEnemy.h"
#include "DsEvents.h"
#include "DsField.h"
#include "DsFiles2.h"
#include "DsFogPage.h"
#include "DsLook.h"
#include "DsParts.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/DecalActor.h"
#include "Components/DecalComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

int32 ADsFilm::Before = 0;
ADsFilm::ADsFilm() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
void ADsFilm::EndPlay(const EEndPlayReason::Type R) { Stop(); Super::EndPlay(R); }

AActor* ADsFilm::Cast_(const FString& M, const FVector& At)
{
	UDsFiles* F = UDsFiles::Get(this); if (!F) return nullptr; FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; AActor* A = GetWorld()->SpawnActor<AActor>(At, FRotator::ZeroRotator, Sp); USkeletalMeshComponent* K = NewObject<USkeletalMeshComponent>(A); K->SetReceivesDecals(false); A->SetRootComponent(K); A->AddInstanceComponent(K);
	const bool bMe = M == TEXT("c0000"), bThing = M.StartsWith(TEXT("o")); const int32 Pers = M.StartsWith(TEXT("p")) ? FCString::Atoi(*M.Mid(1)) : 0;   USkeletalMesh* S = bMe || Pers ? F->Skin(TEXT("knight"), TEXT("char_moves")) : bThing ? DsCleanBody::Load<USkeletalMesh>(*FString::Printf(TEXT("/Game/Ds/obj/%s/SK_%s.SK_%s"), *M, *M, *M)) : F->Skin(M, M + TEXT("_moves"));
	if (!S) UE_LOG(LogTemp, Warning, TEXT("Ds: film has no body %s"), *M); K->SetSkeletalMesh(S); K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; K->RegisterComponent(); K->SetWorldLocation(At); if (!bMe && !Pers) { F->ApplyMaterials(K); if (bThing) F->Dress(K, M); }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const ACharacter* From = bMe && PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (Pers) { if (ADsEvents* E = ADsEvents::Of(GetWorld())) From = E->Who(Pers); if (From) Doubles.AddUnique(const_cast<ACharacter*>(From)); else UE_LOG(LogTemp, Warning, TEXT("Ds: film needs person %d, who is not here"), Pers); }
	else if (!bMe && !bThing) { double Best = 1e18; for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->Chr == M) { const double D2 = FVector::DistSquared(It->GetActorLocation(), At); if (D2 < Best) { Best = D2; From = *It; } } if (From && (M == TEXT("c5120") || M == TEXT("c5130"))) Twins.FindOrAdd(const_cast<ACharacter*>(From)) = false; }

	const bool bOnePiece = (bMe || Pers) && From && From->GetMesh()->IsVisible(); if (bMe || Pers) K->SetVisibility(bOnePiece, false); if (bOnePiece) F->ApplyMaterials(K); if (!From) return A;
	TArray<USkeletalMeshComponent*> Sk; From->GetComponents(Sk); for (USkeletalMeshComponent* C : Sk) if (C != From->GetMesh() && C->GetSkeletalMeshAsset())
	{

		const UDsClothAnim* Cl = Cast<UDsClothAnim>(C->GetAnimInstance()); const bool bWorn = C->LeaderPoseComponent.Get() == From->GetMesh() || (Cl && Cl->Source.Get() == From->GetMesh());
		UE_LOG(LogTemp, Display, TEXT("Ds: film %s part %s worn %d visible %d"), *M, *C->GetSkeletalMeshAsset()->GetName(), bWorn, C->IsVisible());
		if (!bWorn || !C->IsVisible()) continue; USkeletalMeshComponent* N = NewObject<USkeletalMeshComponent>(A); N->SetupAttachment(K); N->SetSkeletalMesh(C->GetSkeletalMeshAsset()); N->SetCollisionEnabled(ECollisionEnabled::NoCollision); N->bUseAttachParentBound = true; N->RegisterComponent(); N->SetLeaderPoseComponent(K); for (int32 i = 0; i < C->GetNumMaterials(); ++i) { N->SetMaterial(i, C->GetMaterial(i)); if (!C->IsMaterialSectionShown(i, 0)) for (int32 L = 0; L < N->GetSkeletalMeshAsset()->GetLODNum(); ++L) N->ShowMaterialSection(i, i, false, L); } }

	{ TArray<UStaticMeshComponent*> St; From->GetComponents(St); for (UStaticMeshComponent* C : St) if (C->GetStaticMesh() && C->IsVisible() && C->GetAttachParent() == From->GetMesh() && C->GetAttachSocketName() != NAME_None) { UStaticMeshComponent* N = NewObject<UStaticMeshComponent>(A); N->SetupAttachment(K, C->GetAttachSocketName()); N->SetStaticMesh(C->GetStaticMesh()); N->SetRelativeTransform(C->GetRelativeTransform()); N->SetCollisionEnabled(ECollisionEnabled::NoCollision); N->RegisterComponent(); for (int32 i = 0; i < C->GetNumMaterials(); ++i) N->SetMaterial(i, C->GetMaterial(i)); } }
	return A;
}

static bool DsFilmIndex(const TArray<uint8>& B, TMap<FString, TPair<int64, int64>>& At)
{
	const int64 N = B.Num(); const uint8* D = B.GetData(); int64 i = N >= 3 && D[0] == 0xEF && D[1] == 0xBB && D[2] == 0xBF ? 3 : 0;
	auto Ws = [&]() { while (i < N && (D[i] == ' ' || D[i] == '\t' || D[i] == '\n' || D[i] == '\r')) ++i; };
	auto Str = [&]() { if (i >= N || D[i] != '"') return false; ++i; while (i < N && D[i] != '"') i += D[i] == '\\' ? 2 : 1; if (i >= N) return false; ++i; return true; };
	Ws(); if (i >= N || D[i] != '{') return false; ++i; Ws(); if (i < N && D[i] == '}') return true;
	for (;;)
	{
		Ws(); const int64 K0 = i; if (!Str()) return false; const FString Key = FString::ConstructFromPtrSize((const ANSICHAR*)D + K0 + 1, int32(i - K0 - 2));
		Ws(); if (i >= N || D[i] != ':') return false; ++i; Ws(); if (i >= N) return false; const int64 V0 = i;
		if (D[i] == '{' || D[i] == '[') { int32 Depth = 0; do { if (i >= N) return false; if (D[i] == '"') { if (!Str()) return false; continue; } if (D[i] == '{' || D[i] == '[') ++Depth; else if (D[i] == '}' || D[i] == ']') --Depth; ++i; } while (Depth > 0); }
		else if (D[i] == '"') { if (!Str()) return false; }
		else while (i < N && D[i] != ',' && D[i] != '}' && D[i] != ' ' && D[i] != '\t' && D[i] != '\n' && D[i] != '\r') ++i;
		if (D[V0] == '{') At.Add(Key, TPair<int64, int64>(V0, i - V0)); else At.Remove(Key);
		Ws(); if (i >= N) return false; if (D[i] == ',') { ++i; continue; } return D[i] == '}';
	}
}
static TSharedPtr<FJsonObject> DsFilmOf(int32 Id)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Ds/Data/film.json"); IFileManager& Fm = IFileManager::Get(); const int64 Size = Fm.FileSize(*Path), Time = Fm.GetTimeStamp(*Path).GetTicks();
	static int64 HadSize = -2, HadTime = -2; static bool bIx = false; static TMap<FString, TPair<int64, int64>> At;
	if (Size != HadSize || Time != HadTime) { HadSize = Size; HadTime = Time; At.Reset(); TArray<uint8> B; bIx = Size >= 0 && FFileHelper::LoadFileToArray(B, *Path) && DsFilmIndex(B, At); if (!bIx) At.Reset(); }
	const FString Key = FString::FromInt(Id); TSharedPtr<FJsonObject> O;
	if (bIx)
	{
		const TPair<int64, int64>* R = At.Find(Key); if (!R) return nullptr; TArray<uint8> Part; Part.SetNumUninitialized(int32(R->Value));
		TUniquePtr<FArchive> Ar(Fm.CreateFileReader(*Path)); if (!Ar) return nullptr; Ar->Seek(R->Key); Ar->Serialize(Part.GetData(), Part.Num()); if (Ar->IsError()) return nullptr;
		const FUTF8ToTCHAR Cv((const ANSICHAR*)Part.GetData(), Part.Num()); const FString Text(Cv.Length(), Cv.Get());
		return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O) ? O : nullptr;
	}
	FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return nullptr; const TSharedPtr<FJsonObject>* Q = nullptr; if (!J->TryGetObjectField(Key, Q)) return nullptr; return *Q;
}

static void DsFilmCut(int32 Id, FJsonObject& O)
{
	struct FCut { int32 Id, Shots, Drop; }; static const FCut Cuts[] = { { 20300, 5, 1 << 4 }, { 30202, 2, 1 << 1 }, { 30300, 4, 1 << 1 }, { 40001, 7, 1 << 6 }, { 60100, 6, 1 << 3 | 1 << 5 }, { 60201, 5, 1 << 2 | 1 << 3 } };
	const FCut* Cut = nullptr; for (const FCut& Q : Cuts) if (Q.Id == Id) Cut = &Q;
	const TArray<TSharedPtr<FJsonValue>>* Sh = nullptr; if (!Cut || !O.TryGetArrayField(TEXT("shots"), Sh) || Sh->Num() != Cut->Shots) return;
	TArray<TPair<double, double>> Gone; for (int32 i = 0; i < Sh->Num(); ++i) if (Cut->Drop >> i & 1) { const TSharedPtr<FJsonObject> H = (*Sh)[i]->AsObject(); const double From = H->GetNumberField(TEXT("s")); Gone.Emplace(From, From + H->GetNumberField(TEXT("l"))); }
	auto Out = [&Gone](double At) { for (const auto& G : Gone) if (At > G.Key - 0.002 && At < G.Value - 0.002) return true; return false; };
	auto New = [&Gone](double At) { double Less = 0; for (const auto& G : Gone) if (At >= G.Value - 0.002) Less += G.Value - G.Key; return At - Less; };
	for (const TCHAR* Name : { TEXT("shots"), TEXT("act") })
	{
		const TArray<TSharedPtr<FJsonValue>>* Src = nullptr; if (!O.TryGetArrayField(Name, Src)) continue; TArray<TSharedPtr<FJsonValue>> Keep;
		for (const auto& V : *Src) { const TSharedPtr<FJsonObject> H = V->AsObject(); const double At = H->GetNumberField(TEXT("s")); if (Out(At)) continue; H->SetNumberField(TEXT("s"), New(At)); Keep.Add(V); }
		O.SetArrayField(Name, Keep);
	}
	const TArray<TSharedPtr<FJsonValue>>* Fd = nullptr; TArray<TSharedPtr<FJsonValue>> Keep;
	if (O.TryGetArrayField(TEXT("fade"), Fd)) { for (const auto& V : *Fd) { TArray<TSharedPtr<FJsonValue>> F = V->AsArray(); if (F.Num() < 3 || Out(F[1]->AsNumber())) continue; F[1] = MakeShared<FJsonValueNumber>(New(F[1]->AsNumber())); Keep.Add(MakeShared<FJsonValueArray>(F)); } O.SetArrayField(TEXT("fade"), Keep); }
	O.SetNumberField(TEXT("len"), New(O.GetNumberField(TEXT("len"))));
}

float ADsFilm::Begin(int32 Id)
{
	const TSharedPtr<FJsonObject> O = DsFilmOf(Id); if (!O) return 0; DsFilmCut(Id, *O); Len = O->GetNumberField(TEXT("len")); Film = Id; Shot = -1;
	for (const auto& V : O->GetArrayField(TEXT("shots"))) { const TSharedPtr<FJsonObject> S = V->AsObject(); FShot& H = Shots.AddDefaulted_GetRef(); H.S = S->GetNumberField(TEXT("s")); H.L = S->GetNumberField(TEXT("l")); double Df = 0; H.bDof = S->TryGetNumberField(TEXT("dof"), Df) && Df != 0; for (const auto& C : S->GetArrayField(TEXT("cam"))) { TArray<float>& K = H.Cam.AddDefaulted_GetRef(); for (const auto& X : C->AsArray()) K.Add(X->AsNumber()); } }
	for (const auto& V : O->GetArrayField(TEXT("fade"))) Fades.Add({ V->AsArray()[0]->AsNumber() != 0, (float)V->AsArray()[1]->AsNumber(), (float)V->AsArray()[2]->AsNumber() });
	for (const auto& V : O->GetArrayField(TEXT("act")))
	{
		const TSharedPtr<FJsonObject> S = V->AsObject(); const TArray<TSharedPtr<FJsonValue>>& P = S->GetArrayField(TEXT("p")); const FVector At(P[0]->AsNumber(), P[1]->AsNumber(), P[2]->AsNumber()); FAct A; A.S = S->GetNumberField(TEXT("s")); A.L = S->GetNumberField(TEXT("l")); A.Old = (int32)S->GetNumberField(TEXT("r")); const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
		if (S->TryGetArrayField(TEXT("path"), L)) for (const auto& X : *L) A.Path.Add(FVector(X->AsArray()[0]->AsNumber(), X->AsArray()[1]->AsNumber(), X->AsArray()[2]->AsNumber()));
		const FString N = S->GetStringField(TEXT("a")); UAnimSequence* Seq = DsCleanBody::Load<UAnimSequence>(*(N + TEXT(".") + FPaths::GetBaseFilename(N))); if (!Seq) { UE_LOG(LogTemp, Warning, TEXT("Ds: film has no move %s"), *N); Acts.AddDefaulted();   continue; }
		AActor* B = Cast_(S->GetStringField(TEXT("m")), At); if (!B) { Acts.AddDefaulted(); continue; } A.A = B; A.Skin = Cast<USkeletalMeshComponent>(B->GetRootComponent()); A.Skin->PlayAnimation(Seq, false); A.Skin->SetPlayRate(0); { TArray<USkeletalMeshComponent*> Sk; B->GetComponents(Sk); for (USkeletalMeshComponent* K : Sk) K->SetBoundsScale(60);   } B->SetActorHiddenInGame(true); Acts.Add(A); if (A.Old) Hidden.AddUnique(A.Old);
	}
	for (const auto& V : O->GetArrayField(TEXT("snd"))) if (V->AsArray().Num() > 1 && V->AsArray()[1]->AsNumber() > 0.01) Late.Add({ V->AsArray()[0]->AsString().Replace(TEXT("#"), *FString::FromInt(FMath::Clamp(Ds::Save.Voice, 0, 5))), (float)V->AsArray()[1]->AsNumber() });
	else if (UAudioComponent* C = DsSnd::Play(this, DsWords::VoiceFile(TEXT("Ds/film_snd"), V->AsArray()[0]->AsString()), FVector::ZeroVector, 1, 0)) Snd.Add(C);

	{ static TSharedPtr<FJsonObject> Vo; static bool bVo = false; if (!bVo) { bVo = true; FString Tx; if (FFileHelper::LoadFileToString(Tx, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/film_vo.json")))) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Tx), Vo); }
	  const TSharedPtr<FJsonObject>* Fs = nullptr; const TArray<TSharedPtr<FJsonValue>>* L = nullptr; if (Vo && Vo->TryGetObjectField(TEXT("films"), Fs) && (*Fs)->TryGetArrayField(FString::FromInt(Id), L)) for (const auto& V : *L) if (V->AsArray().Num() > 1)
		Late.Add({ TEXT("../film_snd_vo/") + V->AsArray()[0]->AsString().Replace(TEXT("#"), *FString::FromInt(FMath::Clamp(Ds::Save.Voice, 0, 5))), FMath::Max(0.011f, (float)V->AsArray()[1]->AsNumber()) }); }

	DsSound::Event(this, FString::Printf(TEXT("cutscene_scn%06d_00"), Id));

	const TArray<TSharedPtr<FJsonValue>>* X = nullptr; ADsLook* Look = ADsLook::Get(GetWorld());
	if (!Look && O->HasField(TEXT("lamp"))) { Look = GetWorld()->SpawnActor<ADsLook>(); Bare = Look; }
	bool bApart = false; if (Look && O->TryGetArrayField(TEXT("lamp"), X)) for (const auto& V : *X) if (V->AsArray()[4]->AsNumber() > 1) bApart = true;
	if (bApart)
	{

		for (FAct& A : Acts) if (AActor* B = A.A.Get()) { TArray<UPrimitiveComponent*> Pr; B->GetComponents(Pr); for (UPrimitiveComponent* P : Pr) P->SetLightingChannels(false, true, false); }
		for (TActorIterator<AActor> It(GetWorld()); It; ++It) { TArray<ULightComponent*> Li; It->GetComponents(Li); for (ULightComponent* C : Li) if (C->LightingChannels.bChannel0 && !C->LightingChannels.bChannel1) { C->SetLightingChannels(true, true, C->LightingChannels.bChannel2); Lent.Add(C); } }
	}
	if (Look && O->TryGetArrayField(TEXT("lamp"), X)) for (const auto& V : *X)
	{
		const auto& A = V->AsArray(); ULocalLightComponent* C = Look->Add(A[2]->AsString()); if (!C) continue; FLight& L = Lights.AddDefaulted_GetRef(); L.L = C; L.On = A[0]->AsNumber(); L.Off = A[1]->AsNumber(); L.I = C->Intensity; for (const auto& K : A[3]->AsArray()) L.K.Add(FVector2f(K->AsArray()[0]->AsNumber(), K->AsArray()[1]->AsNumber()));
		const int32 Who = (int32)A[4]->AsNumber(); if (Who == 1) C->SetLightingChannels(false, false, true); else if (Who == 2) C->SetLightingChannels(false, true, false); else if (Who == 0 && bApart) C->SetLightingChannels(true, true, false);
		if (A.Num() > 9) { L.Act = (int32)A[5]->AsNumber(); L.Bone = FName(*A[6]->AsString()); L.At = FVector(A[7]->AsNumber(), A[8]->AsNumber(), A[9]->AsNumber()); } C->SetVisibility(false);
	}
	if (O->TryGetArrayField(TEXT("fx"), X) && X->Num() && !ADsField::Of(this)) GetWorld()->SpawnActor<ADsField>()->Init(TEXT("Nexus"));
	if (O->TryGetArrayField(TEXT("fx"), X)) for (const auto& V : *X)
	{
		const auto& A = V->AsArray(); FFx& N = Fxs.AddDefaulted_GetRef(); N.S = A[0]->AsNumber(); N.Kit = A[1]->AsString(); N.At = FVector(A[2]->AsNumber(), A[3]->AsNumber(), A[4]->AsNumber()); if (A.Num() < 15) continue;
		N.Size = A[6]->AsNumber(); N.Act = (int32)A[8]->AsNumber(); N.Bone = FName(*A[9]->AsString()); N.Turn = FQuat(A[10]->AsNumber(), A[11]->AsNumber(), A[12]->AsNumber(), A[13]->AsNumber()).GetNormalized(); N.End = A[14]->AsNumber(); if (A.Num() > 15 && A[15]->Type == EJson::Array) N.Dcl = A[15]->AsArray(); if (A.Num() > 16) N.Grow = A[16]->AsNumber();
		if (A[7]->Type == EJson::Array && A[7]->AsArray().Num() == 2)
		{
			const auto& P = A[7]->AsArray(); const bool bHead = P[0]->AsString() == TEXT("head"); int32 Worn = Ds::Save.Arm[bHead ? 0 : 1]; if (Worn <= 0) Worn = bHead ? 100000 : 200000;
			bool bOk = false; for (const auto& Pn : P[1]->AsArray()) if ((int32)Pn->AsNumber() == Worn) bOk = true;
			UE_LOG(LogTemp, Display, TEXT("Ds: film effect %s %s (worn %s %d)"), *N.Kit, bOk ? TEXT("plays") : TEXT("left out"), *P[0]->AsString(), Worn); if (!bOk) { Fxs.Pop(); continue; }
		}
	}
	if (O->TryGetArrayField(TEXT("body"), X)) for (const auto& V : *X)
	{
		const auto& A = V->AsArray(); auto N = [&](int32 i) { return FVector(A[i]->AsNumber(), A[i + 1]->AsNumber(), A[i + 2]->AsNumber()); }; const FString M = A[0]->AsString(), Mf = M + TEXT(".") + FPaths::GetBaseFilename(M); UStaticMesh* Sm = LoadObject<UStaticMesh>(nullptr, *Mf, nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Sm) Sm = DsCleanLib::Thing(Mf);   if (!Sm) { UE_LOG(LogTemp, Warning, TEXT("Ds: film has no thing %s"), *M); continue; }
		AStaticMeshActor* B = GetWorld()->SpawnActor<AStaticMeshActor>(); B->SetMobility(EComponentMobility::Movable); UStaticMeshComponent* C = B->GetStaticMeshComponent(); C->SetStaticMesh(Sm); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); B->SetActorTransform(FTransform(FRotationMatrix::MakeFromXY(N(4), N(7)).ToQuat(), N(1), N(10))); B->SetActorHiddenInGame(true); FBody& Bo = Bodies.AddDefaulted_GetRef(); Bo.A = B; Bo.On = A[13]->AsNumber(); if (A.Num() > 15) { Bo.Off = A[14]->AsNumber(); Bo.bShade = A[15]->AsNumber() != 0; if (Bo.bShade) C->SetCastShadow(true); }
	}
	if (O->TryGetArrayField(TEXT("sub"), X)) for (const auto& V : *X) { const auto& A = V->AsArray(); Subs.Add({ (float)A[0]->AsNumber(), (float)A[1]->AsNumber(), A[2]->AsString() }); }
	for (const TCHAR* Nm : { TEXT("hide"), TEXT("hush") }) if (O->TryGetArrayField(Nm, X)) for (const auto& V : *X)
	{
		const auto& A = V->AsArray(); FGone G; G.At = FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); G.R = A[3]->AsNumber(); G.From = A[4]->AsNumber(); G.To = A[5]->AsNumber(); G.bFx = Nm[2] == TEXT('s');
		if (!G.bFx) { for (TActorIterator<AActor> It(GetWorld()); It; ++It) if (!It->IsHidden() && !It->IsA<APawn>() && It->FindComponentByClass<UMeshComponent>() && FVector::Dist(It->GetActorLocation(), G.At) < G.R) G.A.Add(*It); UE_LOG(LogTemp, Display, TEXT("Ds: film hides %d things at %s"), G.A.Num(), *G.At.ToCompactString()); } Gones.Add(G);
	}
	Steps.Reset(); if (O->TryGetArrayField(TEXT("step"), X)) for (const auto& V : *X) Steps.Add(V->AsNumber());
	double Pt = -1; if (O->TryGetNumberField(TEXT("portal"), Pt)) { Portal = Pt; if (Look) for (const TCHAR* N : { TEXT("Spot_portal"), TEXT("Spot_portal_bloom") }) Look->Switch(N, false); }
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; if (Shots.ContainsByPredicate([](const FShot& S) { return S.bDof; })) if (UMaterialInterface* Md = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/film/M_filmdof.M_filmdof"))) { Dof = UMaterialInstanceDynamic::Create(Md, this); Cam->GetCameraComponent()->PostProcessSettings.AddBlendable(Dof, 1); Cam->GetCameraComponent()->PostProcessBlendWeight = 1; } PC->SetViewTarget(Cam); if (PC->GetPawn()) PC->GetPawn()->SetActorHiddenInGame(true);
	if (ADsEvents* E = ADsEvents::Of(GetWorld())) for (int32 H : Hidden) if (ADsObj* Th = E->Thing(H)) Th->SetActorHiddenInGame(true); for (const auto& D : Doubles) if (D.IsValid()) D->SetActorHiddenInGame(true); bRun = true; ++Running; T = 0; Real = 0; bWait = DsFogPage::Left() > 0; if (bWait) for (UAudioComponent* C : Snd) C->SetPaused(true); UE_LOG(LogTemp, Display, TEXT("Ds: film %d plays, %.1f s, %d shots, %d actors"), Id, Len, Shots.Num(), Acts.Num()); Tick(0); return Len;
}

int32 ADsFilm::Running = 0;

void ADsFilm::Tick(float Dt)
{
	Super::Tick(Dt); if (!bRun) return;

	if (bWait) { if (DsFogPage::Left() > 0) Dt = 0; else { bWait = false; for (UAudioComponent* C : Snd) if (C) C->SetPaused(false); Real = 0; } }

	if (!bWait) { const double Now = FPlatformTime::Seconds(); const double Rd = Real > 0 ? Now - Real : Dt; Real = Now; if (Dt > 0 && Rd > 0 && Rd <= 2.0) Dt = (float)Rd; }
	T += Dt; const APlayerController* Pc = GetWorld()->GetFirstPlayerController(); if (T > 1 && Pc && (Pc->WasInputKeyJustPressed(EKeys::Escape) || Pc->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))) { Stop(); return; } const FShot* S = &Shots[0]; for (const FShot& X : Shots) if (T >= X.S) S = &X;
	if (const int32 k = int32(S - Shots.GetData()); k != Shot) { Shot = k; if (UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>()) Pa->Force(FString::Printf(TEXT("scn%06d_%02d"), Film, k)); }
	if (S->Cam.Num())
	{
		const float K = FMath::Max(0.f, T - S->S) * 30; const int32 I = FMath::Min((int32)K, S->Cam.Num() - 1), N = FMath::Min(I + 1, S->Cam.Num() - 1); const float F = I == N ? 0 : K - I; const TArray<float>& A = S->Cam[I], &B = S->Cam[N]; auto V = [&](int32 i) { return FMath::Lerp(FVector(A[i], A[i + 1], A[i + 2]), FVector(B[i], B[i + 1], B[i + 2]), F); };
		const FVector2D View = GEngine && GEngine->GameViewport ? [] { FVector2D Z; GEngine->GameViewport->GetViewportSize(Z); return Z; }() : FVector2D(16, 9); const float Asp = View.Y > 0 ? View.X / View.Y : 16 / 9.f; Cam->SetActorLocationAndRotation(V(1), FRotationMatrix::MakeFromXZ(V(4), V(7)).Rotator()); Cam->GetCameraComponent()->SetFieldOfView(FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FMath::Lerp(A[10], B[10], F)) / 2) * Asp)));
		if (Dof) { const bool bD = S->bDof && A.Num() > 16 && B.Num() > 16; const FVector Nr = bD ? V(11) : FVector(0, 0, 1), Fr = bD ? V(14) : FVector(0, 0, 1); Dof->SetVectorParameterValue(TEXT("Near"), FLinearColor(Nr.X, Nr.Y, Nr.Z, 0)); Dof->SetVectorParameterValue(TEXT("Far"), FLinearColor(Fr.X, Fr.Y, Fr.Z, 0)); }
	}
	for (auto& W : Twins) if (AActor* D = W.Key.Get()) if (!D->IsHidden()) { D->SetActorHiddenInGame(true); W.Value = true; }
	for (FAct& A : Acts) if (A.A.IsValid() && A.Skin.IsValid())
	{
		DsGive::Veil(A.Skin.Get(), !A.A->IsHidden());
		const bool bOn = T >= A.S && T < A.S + A.L; A.A->SetActorHiddenInGame(!bOn); if (!bOn) continue; A.Skin->SetPosition(T - A.S, false); if (!A.Path.Num()) continue;
		const float K = (T - A.S) * 30; const int32 I = FMath::Clamp((int32)K, 0, A.Path.Num() - 1), N = FMath::Min(I + 1, A.Path.Num() - 1); A.A->SetActorLocation(FMath::Lerp(A.Path[I], A.Path[N], FMath::Clamp(K - I, 0.f, 1.f)));
	}
	for (FLight& L : Lights) if (ULocalLightComponent* C = L.L.Get())
	{
		const bool bOn = T >= L.On && T < L.Off; if (C->IsVisible() != bOn) C->SetVisibility(bOn); if (bOn && Acts.IsValidIndex(L.Act) && Acts[L.Act].Skin.IsValid()) C->SetWorldLocation(Acts[L.Act].Skin->GetSocketTransform(L.Bone).TransformPositionNoScale(L.At)); if (!bOn || L.K.Num() < 2) continue;
		float V = L.K.Last().Y; const float Q = T - L.On; for (int32 i = 0; i + 1 < L.K.Num(); ++i) if (Q < L.K[i + 1].X) { V = FMath::Lerp(L.K[i].Y, L.K[i + 1].Y, FMath::Clamp((Q - L.K[i].X) / FMath::Max(L.K[i + 1].X - L.K[i].X, 0.001f), 0.f, 1.f)); break; } C->SetIntensity(L.I * FMath::Max(0.f, V));
	}
	TGuardValue<float> Wide(ADsField::Within, 1e7f);
	for (FFx& X : Fxs)
	{
		if (X.bDone) { if (X.Nr && X.End > 0 && T >= X.End) ADsField::End(this, X.Nr); continue; } if (T < X.S) continue; X.bDone = true; if (X.End > X.S + 0.05 && T >= X.End) continue;
		USkeletalMeshComponent* On = Acts.IsValidIndex(X.Act) ? Acts[X.Act].Skin.Get() : nullptr; if (X.Act >= 0 && !On) continue;
		if (X.Kit.StartsWith(TEXT("decal:")))
		{
			const FVector P = On ? On->GetSocketTransform(X.Bone).TransformPositionNoScale(X.At) : X.At;
			for (const auto& Bv : X.Dcl)
			{
				const auto& B = Bv->AsArray(); if (B.Num() < 16) continue; auto F = [&](int32 i) { return (float)B[i]->AsNumber(); }; auto V3 = [&](int32 i) { return FVector(F(i), F(i + 1), F(i + 2)); };
				const FString M = B[0]->AsString(); const FString Mp = FString::Printf(TEXT("/Game/Ds/dcl/MI_%s.MI_%s"), *M, *M); UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *Mp, nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Mi) Mi = DsCleanLib::Surface(Mp); if (!Mi) { UE_LOG(LogTemp, Warning, TEXT("Ds: film decal %s missing"), *M); continue; }
				const FRotator Rt = FRotationMatrix::MakeFromXY(V3(10), V3(7)).Rotator(); ADecalActor* D = GetWorld()->SpawnActor<ADecalActor>(P + V3(13), Rt); if (!D) continue; D->SetActorRotation(Rt);   UDecalComponent* C = D->GetDecal(); C->SetDecalMaterial(Mi);
				C->DecalSize = FVector(F(3) * 50 * 4 / 3, F(2) * 50, F(1) * 50);
				C->SetDecalColor(FLinearColor(FMath::RoundToFloat(F(1) * 100) * 128, FMath::RoundToFloat(F(2) * 100) * 128, FMath::RoundToFloat(F(3) * 100) * 128, 1)); C->MarkRenderStateDirty(); UE_LOG(LogTemp, Display, TEXT("Ds: film decal %s at %s"), *M, *D->GetActorLocation().ToString());
			}
			continue;
		}
		TGuardValue<float> Gw(ADsField::Grow, X.Grow);
		if (!On) { X.Nr = ADsField::Play(this, X.Kit, X.At, X.Turn.Rotator(), nullptr, NAME_None, X.Size); continue; }
		const FTransform W = On->GetSocketTransform(X.Bone); X.Nr = ADsField::Play(this, X.Kit, W.TransformPositionNoScale(X.At), (W.GetRotation() * X.Turn).Rotator(), On, X.Bone, X.Size);
	}
	while (Steps.Num() && T >= Steps[0])
	{

		const double St = Steps[0]; Steps.RemoveAt(0);
		for (FAct& A : Acts) if (A.A.IsValid() && A.Skin.IsValid() && !A.A->IsHidden() && St >= A.S && St < A.S + A.L)
		{
			USkeletalMeshComponent* Sk = A.Skin.Get(); static const FName Lf(TEXT("l_foot")), Rf(TEXT("r_foot")); if (!Sk->DoesSocketExist(Lf) || !Sk->DoesSocketExist(Rf)) break;
			const FVector Fl = Sk->GetSocketLocation(Lf), Fr = Sk->GetSocketLocation(Rf), Fo = Fl.Z < Fr.Z ? Fl : Fr; FHitResult H; FCollisionQueryParams Q(NAME_None, true, A.A.Get()); Q.bReturnFaceIndex = true;
			if (!GetWorld()->LineTraceSingleByChannel(H, Fo + FVector(0, 0, 40), Fo - FVector(0, 0, 120), ECC_Visibility, Q)) break;
			const FString G = ADsField::Ground(GetWorld(), H); const FString K = G == TEXT("water_ankle") ? TEXT("footstep_water_puddle_dry_soft") : G.StartsWith(TEXT("stone")) ? TEXT("footstep_") + G + TEXT("_dry_soft") : FString();
			if (!K.IsEmpty()) ADsField::Play(this, K, H.ImpactPoint, FRotator(0, A.A->GetActorRotation().Yaw - 90, 0)); UE_LOG(LogTemp, Display, TEXT("Ds: film step %.2f on %s: %s"), St, *G, *K); break;
		}
	}
	for (int32 i = Late.Num() - 1; i >= 0; --i) if (T >= Late[i].S) { if (UAudioComponent* C = DsSnd::Play(this, DsWords::VoiceFile(TEXT("Ds/film_snd"), Late[i].F), FVector::ZeroVector, 1, 0)) Snd.Add(C); Late.RemoveAt(i); }
	for (FGone& G : Gones) { const bool bG = T >= G.From && T < G.To; if (bG == G.bNow) continue; G.bNow = bG; if (G.bFx) ADsField::Hush(this, G.At, G.R, bG); for (const auto& A : G.A) if (A.IsValid()) A->SetActorHiddenInGame(bG); }
	for (FBody& B : Bodies) if (AActor* A = B.A.Get()) { const bool bOn = T >= B.On && T < B.Off; if (B.bShade) { if (UPrimitiveComponent* C = Cast<UPrimitiveComponent>(A->GetRootComponent())) if ((bool)C->bCastHiddenShadow != bOn) C->SetCastHiddenShadow(bOn); } else if (A->IsHidden() == bOn) A->SetActorHiddenInGame(!bOn); }
	if (Portal >= 0 && T >= Portal) { Portal = -1; if (ADsLook* Look = ADsLook::Get(GetWorld())) for (const TCHAR* N : { TEXT("Spot_portal"), TEXT("Spot_portal_bloom") }) Look->Switch(N, true); }
	if (FParse::Param(FCommandLine::Get(), TEXT("FilmLog"))) { static int32 Was = -1; if (Was != (int32)T) { Was = (int32)T; for (FAct& A : Acts) if (A.A.IsValid() && A.Skin.IsValid() && !A.A->IsHidden()) { const FVector P = A.Skin->GetSocketLocation(TEXT("pelvis")); UE_LOG(LogTemp, Display, TEXT("Ds: FILM %.1f body %s"), T, *P.ToString()); for (FLight& L : Lights) if (ULocalLightComponent* C = L.L.Get()) if (C->IsVisible()) UE_LOG(LogTemp, Display, TEXT("Ds: FILM   lamp %s way %s power %g reach %g far %.0f cos %.2f"), *C->GetComponentLocation().ToString(), *C->GetForwardVector().ToString(), C->Intensity, C->AttenuationRadius, FVector::Dist(P, C->GetComponentLocation()), (P - C->GetComponentLocation()).GetSafeNormal() | C->GetForwardVector()); } } }
	if (T >= Len) Stop();
}

void ADsFilm::Stop()
{
	if (!bRun) return; bRun = false; for (auto& W : Twins) if (AActor* D = W.Key.Get()) if (W.Value) D->SetActorHiddenInGame(false); Twins.Reset(); Running = FMath::Max(0, Running - 1); if (UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>()) Pa->Force(FString()); for (FGone& G : Gones) if (G.bNow) { if (G.bFx) ADsField::Hush(this, G.At, G.R, false); for (const auto& A : G.A) if (A.IsValid()) A->SetActorHiddenInGame(false); } for (const auto& C : Lent) if (C.IsValid()) C->SetLightingChannels(true, false, C->LightingChannels.bChannel2); for (const auto& D : Doubles) if (D.IsValid()) D->SetActorHiddenInGame(false); Gones.Reset(); Lent.Reset(); Doubles.Reset(); Late.Reset();
	for (FLight& L : Lights) if (L.L.IsValid()) if (AActor* A = L.L->GetOwner()) A->Destroy(); for (FFx& X : Fxs) ADsField::End(this, X.Nr); for (FBody& B : Bodies) if (B.A.IsValid()) B.A->Destroy(); Lights.Reset(); Fxs.Reset(); Bodies.Reset(); if (Bare.IsValid()) Bare->Destroy();
	for (FAct& A : Acts) if (A.A.IsValid()) A.A->Destroy(); Acts.Reset(); for (UAudioComponent* C : Snd) if (C) C->FadeOut(1, 0); if (ADsEvents* E = ADsEvents::Of(GetWorld())) for (int32 H : Hidden) if (ADsObj* X = E->Thing(H)) X->SetActorHiddenInGame(!X->bShown);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->GetPawn()) { PC->SetViewTarget(PC->GetPawn()); const ADsPlayer* Pp = Cast<ADsPlayer>(PC->GetPawn()); if (!Pp || !Pp->bComing) PC->GetPawn()->SetActorHiddenInGame(false); }   if (Cam) Cam->Destroy(); SetLifeSpan(1.5f); T = 0;
}

FString ADsFilm::Said(const UWorld* W) { for (TActorIterator<ADsFilm> It(W); It; ++It) if (It->bRun) for (const FSub& S : It->Subs) if (It->T >= S.S && It->T < S.S + S.L) return S.T; return FString(); }

bool ADsFilm::Body(const UWorld* W, FVector& At)
{
	for (TActorIterator<ADsFilm> It(W); It; ++It) { if (!It->bRun) continue; for (const FAct& A : It->Acts) if (A.A.IsValid() && A.Skin.IsValid() && !A.A->IsHidden()) { At = A.A->GetActorLocation(); return true; } } return false;
}

float ADsFilm::Dark(const UWorld* W)
{
	for (TActorIterator<ADsFilm> It(W); It; ++It) { if (!It->bRun) continue; float D = 0; for (const FFade& F : It->Fades) if (It->T >= F.S) { const float K = FMath::Clamp((It->T - F.S) / FMath::Max(F.L, 0.01f), 0.f, 1.f); D = F.bOut ? K : 1 - K; } return D; } return -1;
}
