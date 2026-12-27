#pragma once
#include "CoreMinimal.h"

namespace FlickRadioPlaylist
{
    constexpr int32 TrackCount = 4;
    constexpr int32 SampleRate = 48000;
    const TCHAR* GetTitle(int32 Track);
    const TCHAR* GetStyle(int32 Track);
    float GetDuration(int32 Track);
    TArray<int16> Load(int32 Track, float ReviewDuration = 0.0f);
}
