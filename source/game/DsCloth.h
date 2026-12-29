#pragma once
#include "CoreMinimal.h"
#include "DsClothData.h"

class USkeletalMesh;
class USkeletalMeshComponent;
struct FCompactPose;

namespace DsCloth
{

	NEXUSUE_API bool On();

	NEXUSUE_API void Warm();

	NEXUSUE_API bool Has(const USkeletalMesh* Mesh);

	class NEXUSUE_API FRun
	{
	public:

		bool Bind(const USkeletalMesh* Mesh, const FString& Chr);

		void Look(const USkeletalMeshComponent* C);

		void Step(FCompactPose& Pose, const FTransform& ToWorld, float Dt);
		bool Any() const { return Runs.Num() > 0; }
		void Reset();
	private:
		struct FPieceRun
		{
			const FPiece* D = nullptr;
			TArray<int32> Bone;
			TArray<FVector> RefP, RefN; FSimState S;
			bool bBones = false, bAwake = true;

			TArray<FQuat> Off; float Turn = 0, Move = 0, Jerk = 0; FName Most; TArray<FBox> Went;
		};
		TArray<FPieceRun> Runs; const USkeletalMesh* For = nullptr; FString ForChr; bool bBound = false;
		const void* BonesFor = nullptr; uint16 BonesSerial = 0; int32 BonesNum = -1; float Far = 0, Told = 0; double Spent = 0; int32 Steps = 0; bool bSeen = true;
	};
}
