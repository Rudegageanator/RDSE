#pragma once
#include "CoreMinimal.h"

namespace DsFace
{
	struct FOpt { int32 Pic = -1; const TCHAR* Shape = TEXT(""); const TCHAR* Also = TEXT(""); float K = 0; };
	struct FSlide { int32 Cat = 0; const TCHAR* Shape = TEXT(""); const TCHAR* Neg = TEXT(""); float Min = 0, Max = 1, ShowMin = 0, ShowMax = 100, Step = 1; bool bMenu = false; const TCHAR* Also = TEXT(""); float K = 0; const TCHAR* Label = TEXT(""); };
	struct FTone { int32 Pic = -1; int32 Head[2] = { 1, 2 }; FVector3f Tint = FVector3f(1); };
	struct FHair { int32 Pic = -1; const TCHAR* Model = TEXT(""); const TCHAR* Hat = TEXT(""); const TCHAR* Helm = TEXT(""); const TCHAR* Mask = TEXT(""); float Alpha = 0; };
	struct FBrow { int32 Pic = -1; const TCHAR* Mask = TEXT(""); const TCHAR* Nml = TEXT(""); float Size = 0.5f, Ty = 0, Alpha = 0; };

	struct FIris { int32 Pic = -1; const TCHAR* Tex = TEXT(""); const TCHAR* Nml = TEXT(""); float Size = 0.5f; FVector3f White = FVector3f(1); };

	struct FDecal { int32 Group = -1, Pic = -1; const TCHAR* Col = TEXT(""); const TCHAR* Nml = TEXT(""); const TCHAR* Rgh = TEXT(""); const TCHAR* Mask = TEXT(""); float Size = 0.5f, Ty = 0.25f, Alpha = 0, NmlK = 0; FVector3f Tint = FVector3f(1); };
	struct FLook { int32 Pic = -1; int32 Part[6] = {}; float Slide[28] = {}; int32 Tone = 0, Iris = 0; FVector3f ColA = FVector3f(1), ColB = FVector3f(1); int32 Hair = 0, Side = 0, Must = 0, Chin = 0, Brow = 0, Teeth = 0; FVector3f HairCol = FVector3f(1), SideCol = FVector3f(1), MustCol = FVector3f(1), ChinCol = FVector3f(1), BrowCol = FVector3f(1), TeethCol = FVector3f(1), SkinTint = FVector3f(1); int32 Decal[4] = {}; FVector3f DecalAt[4] = { FVector3f(0, 0.25f, 0.5f), FVector3f(0, 0.25f, 0.5f), FVector3f(0, 0.25f, 0.5f), FVector3f(0, 0.25f, 0.5f) }; int32 Voice = 0, Walk = 0; };

	struct FRange { float S0 = 0, S1 = 1, V0 = 0, V1 = 1; };
	struct FBook
	{
		  TArray<FOpt> Part[6]; TArray<FSlide> Slide; TArray<FTone> Tone; TArray<FHair> Hair, Side, Must, Chin, Teeth; TArray<FBrow> Brow; TArray<FIris> Iris; TArray<FDecal> Decal;   TArray<FLook> Look; FRange Range[9];
		  TArray<FString> Own;
	};

	const FBook& Book();
	struct FCover { int32 Hair = 3, Beard = 0; };
	FCover Cover(int32 Model, bool bFemale);
	const FString* Under(const FString& Full, int32 Kind);
}

class AActor;

namespace DsFaceAnim
{

	struct FBone { FName Name; FTransform T; };

	NEXUSUE_API bool Say(AActor* Who, const FString& Voice);

	NEXUSUE_API bool Play(AActor* Who, const FString& Key, bool bLoop = false);

	NEXUSUE_API bool Idle(AActor* Who, const FString& Speaker);

	NEXUSUE_API bool Chain(AActor* Who, const FString& First, const FString& Then);

	NEXUSUE_API void Stop(AActor* Who);

	NEXUSUE_API bool Bones(const AActor* Who, TArray<FBone>& Out, float& Weight);

	NEXUSUE_API void Warm();
}
class USkeletalMesh; class USkeletalMeshComponent;

namespace DsFaceRide
{

	struct FRider { int32 Bone = -1, Joint = -1; FTransform Rest, Up; };
	struct FPart { const USkeletalMesh* Mesh = nullptr; bool bFemale = false; uint32 Sum = 0; TArray<FRider> Riders;   TMap<int32, FTransform> Local; };

	NEXUSUE_API bool Has(const USkeletalMesh* M);

	NEXUSUE_API void Place(FPart& P, const USkeletalMesh* M, const USkeletalMeshComponent* Face, bool bFemale);

	NEXUSUE_API void Warm();
}
