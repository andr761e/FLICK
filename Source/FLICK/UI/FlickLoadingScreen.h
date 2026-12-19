#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

namespace FlickLoadingScreen
{
	FString Path(int32 Index, bool bThumbnail);
	TSharedRef<SWidget> Thumbnail(TAttribute<int32> Index);
	TSharedRef<SWidget> CardImage(int32 Index);
	TSharedRef<SWidget> Make(int32 Index, const FText& Status, const FText& Tip);
}
