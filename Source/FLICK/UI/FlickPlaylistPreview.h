#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class SButton;
class FFlickPlaylistPreview;

struct FFlickCardClip
{
	TSharedPtr<FFlickPlaylistPreview> Player;
	FName Name;
};

// One player across the Play menu. Only a new mouse enter arms a new screening.
class FFlickPlaylistPreview : public TSharedFromThis<FFlickPlaylistPreview>
{
public:
	FFlickCardClip Bind(const TSharedRef<SButton>& Button, FName Name);
	void Tick(float Delta, bool bMenuVisible);
	float Opacity(FName Name) const { return Name == Active ? Alpha : 0.f; }
	bool Zoomed(FName Name) const { return Name == Active && Phase != EPhase::Idle && Phase != EPhase::Leaving; }
	const FSlateBrush& GetBrush() const { return Brush; }

	static constexpr int32 Width = 880, Height = 400, FrameCount = 180, Rate = 60;
private:
	enum class EPhase : uint8 { Idle, Zoom, Loading, Playing, Leaving };
	void Enter(TWeakPtr<SButton> Button, FName Name);
	void Leave(FName Name);
	void Clear();
	void RequestFrame(int32 Frame);
	struct FReel;
	TSharedPtr<FReel> Reel;
	TFuture<TSharedPtr<struct FImage>> Pending;
	TWeakPtr<SButton> Owner;
	TStrongObjectPtr<UTexture2D> Screen;
	FSlateBrush Brush;
	FName Active;
	EPhase Phase = EPhase::Idle;
	float Time = 0.f;
	float Alpha = 0.f;
	int32 Requested = INDEX_NONE;
};
