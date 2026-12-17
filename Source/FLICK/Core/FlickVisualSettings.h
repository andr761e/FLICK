#pragma once

#include "CoreMinimal.h"

// Per-machine options beyond UGameUserSettings' scalability groups.
namespace FlickVisualSettings
{
	// Free-play replay preference: 0 Classic, 1 Dramatic, 2 Tactical.
	FLICK_API int32 GetTrainingReplayStyle();
	FLICK_API void SetTrainingReplayStyle(int32 Style);
	FLICK_API int32 GetRenderScale();
	FLICK_API void SetRenderScale(int32 Percent);
	FLICK_API bool IsHardwareLumenEnabled();
	FLICK_API void SetHardwareLumenEnabled(bool bEnabled);
	FLICK_API void ApplySaved();
	FLICK_API bool UsesMph();
	FLICK_API void SetUsesMph(bool bEnabled);
	FLICK_API bool IsFpsVisible();
	FLICK_API void SetFpsVisible(bool bVisible);
	// Local interface preferences; never affect selection or replicated gameplay.
	FLICK_API int32 GetPuckHoverSize();
	FLICK_API void SetPuckHoverSize(int32 Size);
	FLICK_API int32 GetPuckHoverDetail(); // 0 off, 1 name, 2 type, 3 name + type.
	FLICK_API void SetPuckHoverDetail(int32 Detail);
	FLICK_API bool IsColorBlindAssistEnabled();
	FLICK_API void SetColorBlindAssistEnabled(bool bEnabled);
	// 0 colour rings, 1 solid ally/dashed enemy, 2 patterns plus relationship labels.
	FLICK_API int32 GetPuckIndicatorStyle();
	FLICK_API void SetPuckIndicatorStyle(int32 Style);
	// Stable palette indices; the first six preserve existing saved preferences.
	constexpr int32 OpponentRingColorCount = 18;
	FLICK_API int32 GetOpponentRingColor();
	FLICK_API void SetOpponentRingColor(int32 Color);
	FLICK_API FLinearColor GetOpponentRingPaletteColor(int32 Color);
	FLICK_API FText GetOpponentRingColorName(int32 Color);
	FLICK_API FLinearColor GetOpponentRingTint();
}
