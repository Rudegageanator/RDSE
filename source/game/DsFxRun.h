#pragma once
#include "CoreMinimal.h"
#include "RHIFwd.h"
class FRDGPooledBuffer;

namespace DsFxRun
{
	void Replay(const FString& Frame, int32 Times);

	void Live(const FString& Frame);

	TRefCountPtr<FRDGPooledBuffer> Quads();
	constexpr uint32 QuadCap = 65536, QuadSlots = 8, QuadHeader = 4096, QuadBytes = 512;

	FTextureRHIRef DrawTexture(int32 Slot);
	constexpr uint32 DataW = 4096, DataH = 512;
}
