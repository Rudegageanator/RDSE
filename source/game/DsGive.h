#pragma once
#include "CoreMinimal.h"
class ADsFighter; class UStaticMesh;

namespace DsGive
{
	void Words(ADsFighter* F, TArray<FName>& Out); void Swing(ADsFighter* F, float Left); bool EdgesOf(const FString& Mesh, TArray<FVector3f>& Out, float& Mult, FVector3f& Half);
	  void Rest(ADsFighter* F);
	void Veil(class USkeletalMeshComponent* M, bool bShade);
	  void Tick(ADsFighter* F, float Dt);
	  void Clip(ADsFighter* F, double T0, double T1, int32 Key);
	  void Say(ADsFighter* F, FName Message);
	  void Step(ADsFighter* F, FName Bone, bool bHard, bool bWetFoot = false, bool bWetGround = false);
	  bool Feet(const FString& Chr);
	  void Goods(ADsFighter* F, int32 Id);
	  int32 Form(const ADsFighter* F);
	  int32 Size(const UStaticMesh* M);
	  int32 Blade(ADsFighter* F, const FString& Kit);   void Swung(ADsFighter* F);   void Unblade(int32 Nr);   void Burn(class UStaticMeshComponent* C, bool bOn, FName Layer = TEXT("FireBlend"));
}
