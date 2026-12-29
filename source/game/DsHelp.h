#pragma once
#include "CoreMinimal.h"
class UDsMenu; class UTexture2D;

namespace DsHelp
{
	bool IsOpen();
	void Open();
	void Close();

	void Draw(UDsMenu* M, float Dt);

	int32 PictureNum();

	UTexture2D* Picture(UDsMenu* M, int32 I, bool bThumb = false);
	FString PictureName(int32 I);
}
