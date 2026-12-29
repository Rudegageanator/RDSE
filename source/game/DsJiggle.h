#pragma once
#include "CoreMinimal.h"

class ADsFighter;
struct FDsBlow;
struct FCompactPose;

namespace DsJiggle
{
	struct FClip;

	struct FNow { const FClip* A = nullptr; const FClip* B = nullptr; float W = 0, T = 0; };

	struct FThrown { FNow L[2]; };

	void Hit(const ADsFighter* V, const ADsFighter* From, const FDsBlow& B, const FVector& Where, int32 Kind);

	bool Now(const ADsFighter* V, FThrown& Out);

	struct FWay { FWay(const FVector& A0, const FVector& B0, const FVector& A1, const FVector& B1, const FVector& At); explicit FWay(const FVector& Way); ~FWay(); };

	class FRun
	{
	public:
		void Add(FCompactPose& Pose, const FThrown& N) { for (const FNow& L : N.L) if (L.A) One(Pose, L); }
	private:
		void One(FCompactPose& Pose, const FNow& N);
		TMap<const FClip*, TArray<int32>> Ix; const void* BonesFor = nullptr; uint16 BonesSerial = 0;
	};
}
