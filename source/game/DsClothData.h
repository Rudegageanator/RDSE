#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

namespace DsCloth
{
	struct FInfl { int32 Bone = -1; FVector L = FVector::ZeroVector; double W = 0; FVector N = FVector::ZeroVector; };
	struct FRefV { int32 First = 0, Num = 0; };

	struct FMmdInf { int32 Tri = 0; float W = 0; FVector X = FVector::XAxisVector, Y = FVector::YAxisVector, Z = FVector::ZAxisVector, O = FVector::ZeroVector; };
	struct FRefM { int32 Sim = -1; TArray<FMmdInf> I; FVector P = FVector::ZeroVector, N = FVector::ZAxisVector; };
	struct FLink { int32 A = 0, B = 0; float Rest = 0, Comp = -1, SA = 0, SB = 0; };
	struct FStr { int32 A = 0, B = 0; float Rest = 0, S = 0; };
	struct FRange { int32 P = 0, Ref = 0; float Max = 0, MinN = 0, MaxN = 0; bool bMin = false, bMax = false; };
	struct FBonePlane { int32 P = 0, Bone = -1; FVector N = FVector::ZeroVector; float D = 0, S = 1; };

	struct FField { int32 Res = 0, Rim = 0; double S = 1, M[3][4], Inv[3][3]; TArray<uint8> H; };

	struct FShape { int32 Bone = -1; uint8 Kind = 0; FVector A = FVector::ZeroVector, B = FVector::ZeroVector; float RA = 0, RB = 0; TArray<FVector4> Pl; TSharedPtr<FField, ESPMode::ThreadSafe> F; };

	struct FDef { int32 Bone = -1; int32 T[3] = {0, 0, 0}; FVector A[3]; FVector L = FVector::ZeroVector; float W = 1; };

	struct FBend { int32 P[4] = {0, 0, 0, 0}; float W[4] = {0, 0, 0, 0}, M[4] = {0, 0, 0, 0}, R = 0; };

	struct FVol { int32 P = 0; float K = 0; FVector V = FVector::ZeroVector; };

	struct FBLink { int32 A = 0, B = 0; float Min = 0, Max = 0, SMin = 0, SMax = 0, MA = 0, MB = 0; };
	enum : uint8 { KLink, KCLink, KStretch, KRange, KPlanes, KBend, KVolume, KBLink };

	struct FSet { int32 Id = 0; uint8 Kind = 0; int32 First = 0, Num = 0; float Stiff = 1; bool bNormal = false; int32 F0 = 0, FN = 0; float H2 = 0; bool bClamp = false, bRest = false; };
	struct FPiece
	{
		FString File, Sim; TArray<FName> Bones; int32 N = 0;
		TArray<FVector> Pos; TArray<uint8> Fixed; TArray<float> Rad, Fric; FVector G = FVector::ZeroVector; float Damp = 0; int32 Sub = 1, Iter = 1; TArray<int32> Order;
		TArray<FInfl> Infl; TArray<FRefV> Refs; TArray<FIntPoint> Move; TArray<int32> RefOf;
		TArray<FLink> Links; TArray<FStr> Str; TArray<FRange> Ranges; TArray<FBonePlane> Planes; TArray<FBend> Bends; TArray<FVol> Vol; TArray<FBLink> BLinks; TArray<FSet> Sets;

		bool bAdapt = false;
		TArray<FShape> Shapes; TArray<uint32> Mask; TArray<FDef> Def;

		TArray<FRefM> RefM; TArray<int32> Tris; int32 SimIndex = 0;

		TArray<int32> Need;

		TArray<int32> Solid;

		TArray<uint8> Lock;

		float D0 = 200, D1 = 4500;
	};

	struct FSimState { TArray<FVector> X, V, RP, RN, O0, O1, Out; TArray<FTransform> Bt, Bs; FTransform At; double Late = 0; bool bInit = false; };

	void ReadPiece(const TSharedPtr<FJsonObject>& O, FPiece& P);

	void Simulate(const FPiece& P, FSimState& S, const FTransform& ToWorld, TFunctionRef<bool(int32, FTransform&)> Bone, const TArray<FVector>& RefP, const TArray<FVector>& RefN, float Step, double Sc);
}
