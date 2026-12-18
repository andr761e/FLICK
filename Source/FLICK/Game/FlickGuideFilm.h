#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/Texture2D.h"
#include "Components/AudioComponent.h"

// First Contact uses 30 fps independent JPEG frames and a stereo 48 kHz PCM bed.
// The game clock also drives playback during fixed-step captures.
class FFlickGuideFilm
{
  public:
	bool Open(UWorld* World, bool bBob);
	bool Update(float Seconds);
	void Stop();
	UTexture2D* Picture() const
	{
		return Screen.Get();
	}

  private:
	TArray<uint8> Bytes;
	TArray<int32> Offsets;
	TStrongObjectPtr<UTexture2D> Screen;
	TWeakObjectPtr<UAudioComponent> Sound;
	int32 Current = INDEX_NONE;
};
