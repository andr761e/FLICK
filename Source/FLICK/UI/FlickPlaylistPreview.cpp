#include "UI/FlickPlaylistPreview.h"
#include "Async/Async.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Widgets/Input/SButton.h"

// Same length-prefixed JPEG stream as First Contact, without the PCM preamble.
// No Slate or UObject access on the worker. Dropping a reel discards late results.
struct FFlickPlaylistPreview::FReel
{
	TArray<uint8> Bytes;
	TArray<TArrayView<const uint8>> Frames;

	bool Open(const FString& Path)
	{
		if (!FFileHelper::LoadFileToArray(Bytes, *Path)) return false;
		int32 Cursor = 0;
		for (int32 I = 0; I < FrameCount; ++I)
		{
			if (Cursor > Bytes.Num() - 4) return false;
			int32 Size;
			FMemory::Memcpy(&Size, Bytes.GetData() + Cursor, 4);
			Cursor += 4;
			if (Size <= 0 || Size > Bytes.Num() - Cursor) return false;
			Frames.Emplace(Bytes.GetData() + Cursor, Size);
			Cursor += Size;
		}
		return Cursor == Bytes.Num();
	}
};

FFlickCardClip FFlickPlaylistPreview::Bind(const TSharedRef<SButton>& Button, FName Name)
{
	Button->SetOnHovered(FSimpleDelegate::CreateSP(this, &FFlickPlaylistPreview::Enter, TWeakPtr<SButton>(Button), Name));
	Button->SetOnUnhovered(FSimpleDelegate::CreateSP(this, &FFlickPlaylistPreview::Leave, Name));
	return {AsShared(), Name};
}

void FFlickPlaylistPreview::Enter(TWeakPtr<SButton> Button, FName Name)
{
	if (Owner == Button && Active == Name && Phase != EPhase::Leaving) return;
	Clear();
	Owner = Button;
	Active = Name;
	Phase = EPhase::Zoom;
}

void FFlickPlaylistPreview::Leave(FName Name)
{
	if (Name != Active) return;
	// Stop decoding immediately. Only the last presented picture fades away.
	Reel.Reset();
	Pending.Reset();
	Owner.Reset();
	Phase = EPhase::Leaving;
}

void FFlickPlaylistPreview::Clear()
{
	Reel.Reset();
	Pending.Reset();
	Owner.Reset();
	Active = NAME_None;
	Time = Alpha = 0.f;
	Requested = INDEX_NONE;
	Phase = EPhase::Idle;
}

void FFlickPlaylistPreview::RequestFrame(int32 Frame)
{
	Requested = Frame;
	const FString Path = Frame == 0 ? FPaths::ProjectContentDir() / TEXT("Playlist") / (Active.ToString() + TEXT(".film")) : FString();
	Pending = Async(EAsyncExecution::ThreadPool, [Data = Reel, Path, Frame]() -> TSharedPtr<FImage>
	{
		if (Frame == 0 && !Data->Open(Path)) return nullptr;
		const auto Jpeg = Data->Frames[Frame];
		auto Image = MakeShared<FImage>();
		if (!FImageUtils::DecompressImage(Jpeg.GetData(), Jpeg.Num(), *Image) ||
			Image->SizeX != Width || Image->SizeY != Height || Image->Format != ERawImageFormat::BGRA8)
			return nullptr;
		return Image;
	});
}

void FFlickPlaylistPreview::Tick(float Delta, bool bMenuVisible)
{
	if (!bMenuVisible)
	{
		if (Phase != EPhase::Idle) Clear();
		if (Screen.IsValid())
		{
			Brush.SetResourceObject(nullptr);
			Screen.Reset();
		}
		return;
	}
	if (Phase == EPhase::Idle) return;
	const auto Button = Owner.Pin();
	if (Phase != EPhase::Leaving && (!Button || !Button->IsEnabled() || !Button->IsHovered())) Leave(Active);
	if (Phase == EPhase::Leaving)
	{
		Alpha = FMath::Max(0.f, Alpha - Delta / .12f);
		if (Alpha <= 0.f) Clear();
		return;
	}
	if (Phase == EPhase::Zoom)
	{
		Time += Delta;
		if (Time < .16f) return;
		FModuleManager::LoadModuleChecked<IModuleInterface>(TEXT("ImageWrapper"));
		Reel = MakeShared<FReel>();
		Phase = EPhase::Loading;
		RequestFrame(0);
	}
	if (Pending.IsValid() && Pending.IsReady())
	{
		auto Image = Pending.Get();
		Pending.Reset();
		if (!Image)
		{
			Leave(Active);
			return;
		}
		if (!Screen.IsValid())
		{
			Screen.Reset(UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8));
			if (!Screen.IsValid()) { Clear(); return; }
			Screen->SRGB = true;
			Screen->UpdateResource();
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.SetResourceObject(Screen.Get());
		}
		static FUpdateTextureRegion2D Region(0, 0, 0, 0, Width, Height);
		Screen->UpdateTextureRegions(0, 1, &Region, Width * 4, 4, Image->RawData.GetData(),
			[Image](uint8*, const FUpdateTextureRegion2D*) {});
		if (Phase == EPhase::Loading)
		{
			Time = 0.f;
			Phase = EPhase::Playing;
		}
	}
	if (Phase != EPhase::Playing) return;
	Time += Delta;
	constexpr float Duration = float(FrameCount) / Rate;
	if (Time >= Duration) { Clear(); return; }
	Alpha = FMath::SmoothStep(0.f, .19f, Time) * (1.f - FMath::SmoothStep(Duration - .32f, Duration, Time));
	const int32 Target = FMath::Min(FrameCount - 1, FMath::FloorToInt(Time * Rate));
	if (!Pending.IsValid() && Target > Requested) RequestFrame(Target);
}
