#pragma once

#include "CoreMinimal.h"
#include "Core/FlickPieceArchetypeRules.h"

// Stable category and item indices preserve the existing profile settings.
// Add new owned appearances to a category's item list; do not reorder entries.
namespace FlickCosmeticCatalog
{
	constexpr int32 PuckCategoryStart = 3;
	// Appended appearance index; historical palette indices never move.
	constexpr int32 RetroArcadeSkin = 6;
	constexpr int32 MidnightOpsSkin = 7;
	FLICK_API bool IsRetroArcade(EFlickPieceArchetype Archetype, int32 Skin);
	constexpr int32 TrailCategory = PuckCategoryStart + FlickPieceArchetypeRules::ArchetypeCount;
	constexpr int32 SpawnCategory = TrailCategory + 1;
	constexpr int32 KnockoutCategory = SpawnCategory + 1;
	// Display under Player Identity, but keep the existing skin/effect IDs stable.
	constexpr int32 LoadingScreenCategory = KnockoutCategory + 1;
	constexpr int32 CategoryCount = LoadingScreenCategory + 1;
	constexpr bool IsEffectCategory(int32 Category) { return Category >= TrailCategory && Category <= KnockoutCategory; }
	FLICK_API int32 LoadLoadingScreen();

	FLICK_API bool IsPuckCategory(int32 Category);
	FLICK_API EFlickPieceArchetype GetPuckArchetype(int32 Category);
	FLICK_API FString GetCategoryName(int32 Category);
	FLICK_API FString GetConfigKey(int32 Category);
	FLICK_API const TArray<FString>& GetItems(int32 Category);
	FLICK_API TArray<int32> LoadPuckSkins();
	FLICK_API TArray<int32> LoadPuckEffects();
	FLICK_API FLinearColor GetPuckSkinColor(int32 Skin);
	// Shared by world effects, locker swatches and identity framing.
	FLICK_API FLinearColor GetCollectionColor(int32 Collection);
	FLICK_API int32 GetCollection(int32 Category, int32 Item);
	FLICK_API FString GetDescription(int32 Category, int32 Item);
}
