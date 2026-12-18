#include "Game/FlickGuideFilm.h"
#include "Game/FlickGameInstance.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

bool FFlickGuideFilm::Open(UWorld* World, bool bBob)
{
	const int32 Frames = bBob ? 192 : 360;
	const int32 AudioBytes = Frames * 1600 * 4;
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("FirstContact") /
	                                           (bBob ? TEXT("Bob.film") : TEXT("Opening.film")))))
		return false;
	int32 Cursor = AudioBytes;
	for (int32 I = 0; I < Frames; ++I)
	{
		if (Cursor > Bytes.Num() - 4) return false;
		int32 Size;
		FMemory::Memcpy(&Size, Bytes.GetData() + Cursor, 4);
		Cursor += 4;
		if (Size <= 0 || Size > Bytes.Num() - Cursor) return false;
		Offsets.Add(Cursor);
		Cursor += Size;
	}
	Offsets.Add(Cursor + 4);
	Screen.Reset(UTexture2D::CreateTransient(1280, 720, PF_B8G8R8A8));
	if (!Screen.IsValid()) return false;
	Screen->SRGB = true;
	Screen->UpdateResource();
	if (!Update(0)) return false;
	const auto* Settings = World->GetGameInstance<UFlickGameInstance>();
	if (Settings && !Settings->IsReplayMusicMutedForStreaming())
	{
		auto* Wave = NewObject<USoundWaveProcedural>();
		Wave->SetSampleRate(48000);
		Wave->NumChannels = 2;
		Wave->Duration = Frames / 30.f;
		Wave->QueueAudio(Bytes.GetData(), AudioBytes);
		Sound = UGameplayStatics::SpawnSound2D(World, Wave, Settings->GetMusicVolume() * Settings->GetMasterVolume());
	}
	return true;
}

bool FFlickGuideFilm::Update(float Seconds)
{
	const int32 Index = FMath::FloorToInt(Seconds * 30.f);
	if (!Offsets.IsValidIndex(Index + 1)) return false;
	if (Index == Current) return true;
	Current = Index;
	auto Image = MakeShared<FImage, ESPMode::ThreadSafe>();
	if (!FImageUtils::DecompressImage(Bytes.GetData() + Offsets[Index], Offsets[Index + 1] - Offsets[Index] - 4,
	                                  *Image) ||
	    Image->SizeX != 1280 || Image->SizeY != 720 || Image->Format != ERawImageFormat::BGRA8)
		return false;
	static FUpdateTextureRegion2D Region(0, 0, 0, 0, 1280, 720);
	Screen->UpdateTextureRegions(0, 1, &Region, 1280 * 4, 4, Image->RawData.GetData(),
	                             [Image](uint8*, const FUpdateTextureRegion2D*) {});
	return true;
}

void FFlickGuideFilm::Stop()
{
	if (Sound.IsValid()) Sound->Stop();
}
