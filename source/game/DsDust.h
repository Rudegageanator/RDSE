#pragma once
#include "CoreMinimal.h"
class ULocalLightComponent;

struct FDsDust
{
	static constexpr int32 Most = 12;

	struct FLight { int32 Lamp = -1; uint32 Id = 0; float K = 0, Fg = 0; uint32 Open = 0; FVector At = FVector::ZeroVector; FVector3f Col = FVector3f::ZeroVector; float I = 1, R = 1, Pow = 0; float E[8] = {}; };

	static FORCEINLINE float Fell(const FLight& Q, float D2, float Least) { if (Q.Lamp < 0) return 1; const float X = D2 / (Q.R * Q.R); if (X >= 1) return 0; return Q.Pow > 0 ? FMath::Pow(1 - X, Q.Pow) : FMath::Square(1 - X * X) / FMath::Max(Least, D2 * 1e-4f); }

	struct FNode { FVector P = FVector::ZeroVector; FVector3f G0 = FVector3f::ZeroVector, G1 = FVector3f::ZeroVector; };
	TArray<FLight, TInlineAllocator<Most>> L; TArray<FNode, TInlineAllocator<8>> N; FVector SunDir = FVector::DownVector, SunE = FVector::ZeroVector; FBox Box = FBox(ForceInit); double Told = -99;   bool bFog = false; float Gs = 0.4f;   float Wide = 100;

	static constexpr float Up = 64.f;

	struct FHere { FVector3f G0, G1; int32 Num = 0; FVector3f E[Most], To[Most]; };

	int32 Share(const FVector& P, float (&W)[8]) const
	{
		const int32 Nn = N.Num() < 8 ? FMath::Min(N.Num(), 1) : 8; W[0] = 1; for (int32 i = 1; i < 8; ++i) W[i] = 0;
		if (Nn == 8)
		{

			const FVector S = Box.GetSize(), F = (P - Box.Min) / FVector(FMath::Max(S.X, 1.0), FMath::Max(S.Y, 1.0), FMath::Max(S.Z, 1.0));
			const float X = FMath::Clamp(float(F.X) * 2 - 0.5f, 0.f, 1.f), Y = FMath::Clamp(float(F.Y) * 2 - 0.5f, 0.f, 1.f), Z = FMath::Clamp(float(F.Z) * 2 - 0.5f, 0.f, 1.f);
			for (int32 i = 0; i < 8; ++i) W[i] = ((i & 1) ? X : 1 - X) * ((i & 2) ? Y : 1 - Y) * ((i & 4) ? Z : 1 - Z);
		}
		return Nn;
	}

	void At(const FVector& P, FHere& O) const
	{
		float W[8]; const int32 Nn = Share(P, W); O.G0 = O.G1 = FVector3f::ZeroVector; O.Num = 0; for (int32 i = 0; i < Nn; ++i) { O.G0 += N[i].G0 * W[i]; O.G1 += N[i].G1 * W[i]; }
		for (const FLight& Q : L)
		{
			float E = 0; for (int32 i = 0; i < Nn; ++i) E += Q.E[i] * W[i]; E *= Q.K * Q.I; if (E <= 0 || O.Num >= Most) continue;
			if (Q.Lamp < 0) { O.E[O.Num] = Q.Col * E; O.To[O.Num++] = FVector3f(Q.At); continue; }
			const FVector3f T(Q.At - P); const float D2 = T.SizeSquared(); E *= Fell(Q, D2, 1); if (E <= 0) continue; O.E[O.Num] = Q.Col * E; O.To[O.Num++] = T * FMath::InvSqrt(FMath::Max(D2, 1.f));
		}
	}

	FVector3f Fog(const FVector& P, const FVector3f& V) const
	{
		float W[8]; const int32 Nn = Share(P, W); FVector3f R = FVector3f::ZeroVector; for (int32 i = 0; i < Nn; ++i) R += N[i].G0 * W[i];
		for (const FLight& Q : L)
		{
			float E = 0; for (int32 i = 0; i < Nn; ++i) E += Q.E[i] * W[i]; E *= Q.Fg * Q.I; if (E <= 0) continue; float C, G = Gs;
			if (Q.Lamp < 0) C = FVector3f(Q.At) | V; else { const FVector3f T(Q.At - P); const float D2 = T.SizeSquared(); E *= Fell(Q, D2, 16); C = (T | V) * FMath::InvSqrt(FMath::Max(D2, 1.f)); G = 0.3f; }
			const float X = FMath::Max(1e-3f, 1 + G * G - 2 * G * C); R += Q.Col * (E * (1 - G * G) / (4 * UE_PI * X * FMath::Sqrt(X)));
		}
		return R;
	}

	static FORCEINLINE FVector3f On(const FHere& H, const FVector3f& Nn, float K)
	{
		const float A = 1 - FMath::Abs(K); FVector3f R = H.G0 * FMath::Max(0.f, 1 + (K < 0 ? -(H.G1 | Nn) : (H.G1 | Nn)));
		for (int32 i = 0; i < H.Num; ++i) R += H.E[i] * FMath::Square(A / (1.01f + K * (H.To[i] | Nn)));
		return R;
	}
};
