#include "DsFall.h"
#include "DsData.h"
#include "DsParts.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	struct FDsPlane { FString Part; int32 Kind = 0; FVector A, B, C; };
	const TArray<FDsPlane>& PlanesOf(const FString& World)
	{
		static TMap<FString, TArray<FDsPlane>> All; static bool bRead = false;
		if (!bRead)
		{
			bRead = true; TArray<FString> L, W; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fall.txt")));
			for (const FString& S : L)
			{
				W.Reset(); S.ParseIntoArrayWS(W); if (W.Num() < 12) continue; auto D = [&W](int32 i) { return FCString::Atod(*W[i]); };
				FDsPlane P; P.Part = W[1]; P.Kind = FCString::Atoi(*W[2]); P.A = FVector(D(3), D(4), D(5)); P.B = FVector(D(6), D(7), D(8)); P.C = FVector(D(9), D(10), D(11)); All.FindOrAdd(W[0]).Add(P);
			}
		}
		static const TArray<FDsPlane> None; const TArray<FDsPlane>* R = All.Find(World); return R ? *R : None;
	}

	bool HeightAt(const FDsPlane& P, const FVector& At, double& Z)
	{
		const double D = (P.B.Y - P.C.Y) * (P.A.X - P.C.X) + (P.C.X - P.B.X) * (P.A.Y - P.C.Y); if (FMath::Abs(D) < 1e-3) return false;
		const double U = ((P.B.Y - P.C.Y) * (At.X - P.C.X) + (P.C.X - P.B.X) * (At.Y - P.C.Y)) / D, V = ((P.C.Y - P.A.Y) * (At.X - P.C.X) + (P.A.X - P.C.X) * (At.Y - P.C.Y)) / D, W = 1 - U - V;
		if (U < -1e-4 || V < -1e-4 || W < -1e-4) return false; Z = U * P.A.Z + V * P.B.Z + W * P.C.Z; return true;
	}
	template <class F> void Over(const UObject* Context, const FVector& At, F Do)
	{
		const UWorld* W = Context ? Context->GetWorld() : nullptr; if (!W) return; const UDsParts* Pa = W->GetSubsystem<UDsParts>(); const FString Here = Pa ? Pa->Here() : FString();
		for (const FDsPlane& P : PlanesOf(Ds::MapName(W))) { double Z; if ((Here.IsEmpty() || P.Part == Here) && HeightAt(P, At, Z)) Do(P.Kind, Z); }
	}
}

int32 DsFall::Cross(const UObject* Context, const FVector& From, const FVector& To)
{
	int32 R = 0; if (To.Z >= From.Z) return 0;
	Over(Context, To, [&](int32 Kind, double Z) { if (Z < From.Z && Z >= To.Z) R |= Kind == 15 ? 2 : 1; }); return R;
}

bool DsFall::Below(const UObject* Context, const FVector& At)
{
	bool b = false; Over(Context, At, [&](int32 Kind, double Z) { b |= Kind == 15 && Z < At.Z; }); return b;
}
