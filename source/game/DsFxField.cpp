#include "DsFxField.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TArray<FDsFxField>& DsFieldsMut()
{
	static TArray<FDsFxField> All; static bool bRead = false;
	if (bRead) return All;
	bRead = true;
	FString Js; if (!FFileHelper::LoadFileToString(Js, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/vfield.json")))) { UE_LOG(LogTemp, Warning, TEXT("Ds: vfield.json missing (tools/vfield_pack.py)")); return All; }
	TSharedPtr<FJsonObject> Root; const TSharedRef<TJsonReader<>> Rd = TJsonReaderFactory<>::Create(Js);
	if (!FJsonSerializer::Deserialize(Rd, Root) || !Root.IsValid()) return All;
	const TArray<TSharedPtr<FJsonValue>>* Fs = nullptr; if (!Root->TryGetArrayField(TEXT("fields"), Fs)) return All;
	auto V3 = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K) { FVector R = FVector::ZeroVector; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (O->TryGetArrayField(K, A) && A->Num() == 3) R = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); return R; };
	for (const TSharedPtr<FJsonValue>& Vv : *Fs)
	{
		const TSharedPtr<FJsonObject> O = Vv->AsObject(); if (!O.IsValid()) continue;
		FDsFxField F; F.Name = O->GetStringField(TEXT("name")); F.Kind = O->GetStringField(TEXT("kind")); F.Src = O->GetStringField(TEXT("src"));
		F.W = O->GetIntegerField(TEXT("w")); F.H = O->GetIntegerField(TEXT("h")); F.D = O->GetIntegerField(TEXT("d"));
		F.Offset = int64(O->GetNumberField(TEXT("offset"))); F.Bytes = int64(O->GetNumberField(TEXT("bytes"))); F.bRepeat = O->GetStringField(TEXT("wrap")) == TEXT("repeat");
		const TArray<TSharedPtr<FJsonValue>>* U = nullptr; if (O->TryGetArrayField(TEXT("users"), U)) for (const auto& X : *U) F.Users.Add(X->AsString().ToLower());
		const TArray<TSharedPtr<FJsonValue>>* Bx = nullptr;
		if (O->TryGetArrayField(TEXT("boxes"), Bx)) for (const auto& X : *Bx) { const TSharedPtr<FJsonObject> Q = X->AsObject(); if (!Q.IsValid()) continue; FDsFxField::FPlace Bb; Bb.Level = Q->GetStringField(TEXT("level")); Bb.Centre = V3(Q, TEXT("centre_ue_cm")); Bb.Size = V3(Q, TEXT("size_ue_cm")); F.Boxes.Add(Bb); }
		if (F.W > 0 && F.H > 0 && F.D > 0 && F.Bytes == int64(F.W) * F.H * F.D * 4) All.Add(MoveTemp(F));
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: vector fields: %d in vfield.json"), All.Num());
	return All;
}

const TArray<FDsFxField>& FDsFxField::All() { return DsFieldsMut(); }

bool FDsFxField::Load() const
{
	if (Voxels.Num() == Bytes) return true;
	TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*(FPaths::ProjectContentDir() / TEXT("Ds/Data/vfield.bin"))));
	if (!Ar || Ar->TotalSize() < Offset + Bytes) { UE_LOG(LogTemp, Warning, TEXT("Ds: vfield.bin too short for %s"), *Name); return false; }
	TArray<uint8>& Vx = const_cast<TArray<uint8>&>(Voxels); Vx.SetNumUninitialized(Bytes);
	Ar->Seek(Offset); Ar->Serialize(Vx.GetData(), Bytes); return !Ar->IsError();
}

FVector4f FDsFxField::Sample(const FVector3f& Uvw) const
{
	if (!Load()) return FVector4f(0.5f, 0.5f, 0.5f, 0.5f);
	const int32 S[3] = { W, H, D }; int32 I0[3], I1[3]; float G[3];
	for (int k = 0; k < 3; ++k)
	{
		float P = Uvw[k] * S[k] - 0.5f;
		if (!bRepeat) P = FMath::Clamp(P, 0.f, float(S[k] - 1));
		const float Fl = FMath::FloorToFloat(P); G[k] = P - Fl; int32 A = int32(Fl), Bn = A + 1;
		if (bRepeat) { A = ((A % S[k]) + S[k]) % S[k]; Bn = ((Bn % S[k]) + S[k]) % S[k]; } else { A = FMath::Clamp(A, 0, S[k] - 1); Bn = FMath::Clamp(Bn, 0, S[k] - 1); }
		I0[k] = A; I1[k] = Bn;
	}
	FVector4f R(0, 0, 0, 0);
	for (int c = 0; c < 8; ++c)
	{
		const int32 X = (c & 1) ? I1[0] : I0[0], Y = (c & 2) ? I1[1] : I0[1], Z = (c & 4) ? I1[2] : I0[2];
		const float Wt = ((c & 1) ? G[0] : 1 - G[0]) * ((c & 2) ? G[1] : 1 - G[1]) * ((c & 4) ? G[2] : 1 - G[2]);
		const uint8* P = Voxels.GetData() + ((int64(Z) * H + Y) * W + X) * 4;
		R += FVector4f(P[0], P[1], P[2], P[3]) * (Wt / 255.f);
	}
	return R;
}

bool FDsFxField::SampleWorld(const FVector& At, int32 B, FVector4f& Out) const
{
	if (!Boxes.IsValidIndex(B)) return false;
	const FPlace& Bx = Boxes[B]; const FVector Lo = Bx.Centre - Bx.Size * 0.5;
	const FVector Q = (At - Lo) / Bx.Size.ComponentMax(FVector(1, 1, 1));
	const FVector3f Uvw(float(Q.X), float(Q.Z), float(Q.Y));
	Out = Sample(Uvw); return true;
}

FVector3f FDsFxField::DecodeWind(const FVector4f& Raw, float Strength)
{
	const float E = FMath::Exp2(255.f * Raw.W - 127.f) * Strength;
	return FVector3f(2.f * Raw.X - 1.f, 2.f * Raw.Y - 1.f, 2.f * Raw.Z - 1.f) * E;
}

bool FDsFxField::WindAt(const FVector& At, int32 B, FVector& OutUe, float Strength) const
{
	FVector4f Raw; if (!SampleWorld(At, B, Raw)) return false;
	const FVector3f G = DecodeWind(Raw, Strength);
	OutUe = FVector(G.X, G.Z, G.Y) * 100.0; return true;
}

void FDsFxField::Unload() const { TArray<uint8>& Vx = const_cast<TArray<uint8>&>(Voxels); Vx.Empty(); }

void FDsFxField::UnloadAll() { for (const FDsFxField& F : All()) F.Unload(); }

const FDsFxField* FDsFxField::Find(const FString& FieldName)
{
	for (const FDsFxField& F : All()) if (F.Name.Equals(FieldName, ESearchCase::IgnoreCase)) return &F;
	return nullptr;
}

const FDsFxField* FDsFxField::WindOf(const FString& Level, int32* BoxIndex)
{
	for (const FDsFxField& F : All()) for (int32 b = 0; b < F.Boxes.Num(); ++b) if (F.Boxes[b].Level == Level) { if (BoxIndex) *BoxIndex = b; return &F; }
	return nullptr;
}

TArray<const FDsFxField*> FDsFxField::OfEffect(const FString& Cprt)
{
	TArray<const FDsFxField*> R; const FString L = Cprt.ToLower();
	for (const FDsFxField& F : All()) if (F.Users.Contains(L)) R.Add(&F);
	return R;
}
