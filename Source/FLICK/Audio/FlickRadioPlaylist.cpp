#include "Audio/FlickRadioPlaylist.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"

namespace FlickRadioPlaylist
{
    struct FSong { const TCHAR* Title; const TCHAR* Style; int32 Seconds; };
    static constexpr FSong Songs[] = {
        {TEXT("SLIPSTREAM"), TEXT("Electro House"), 180},
        {TEXT("DAYBREAK"), TEXT("Drum & Bass"), 180},
        {TEXT("SWITCHBACK"), TEXT("UK Garage"), 180},
        {TEXT("HOTWIRE"), TEXT("Electro Funk"), 180},
    };
    static_assert(UE_ARRAY_COUNT(Songs) == TrackCount);

    const TCHAR* GetTitle(int32 Track) { return Songs[FMath::Clamp(Track, 0, TrackCount-1)].Title; }
    const TCHAR* GetStyle(int32 Track) { return Songs[FMath::Clamp(Track, 0, TrackCount-1)].Style; }
    float GetDuration(int32 Track) { return Track >= 0 && Track < TrackCount ? Songs[Track].Seconds : 0; }

    // Packaged stereo PCM16, extracted losslessly from the approved WAV masters.
    TArray<int16> Load(int32 Track, float ReviewDuration)
    {
        const float Duration = GetDuration(Track);
        if (!Duration || ReviewDuration < 0) return {};
        const FString Path = FPaths::ProjectContentDir() / TEXT("Audio/Radio") / (FString(GetTitle(Track)) + TEXT(".pcm"));
        TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path));
        if (!File || File->TotalSize() != int64(Songs[Track].Seconds) * SampleRate * 4) return {};
        const float Seconds = ReviewDuration > 0 ? FMath::Min(ReviewDuration, Duration) : Duration;
        TArray<int16> Samples;
        Samples.SetNumUninitialized(FMath::RoundToInt(Seconds * SampleRate) * 2);
        File->Serialize(Samples.GetData(), Samples.Num() * sizeof(int16));
        if (File->IsError()) return {};
        return Samples;
    }
}
