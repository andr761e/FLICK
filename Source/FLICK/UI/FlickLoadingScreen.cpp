#include "UI/FlickLoadingScreen.h"
#include "Core/FlickCosmeticCatalog.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Rendering/DrawElements.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace FlickLoadingScreen
{
	FString Path(int32 Index, bool bThumbnail)
	{
		if (!FlickCosmeticCatalog::GetItems(FlickCosmeticCatalog::LoadingScreenCategory).IsValidIndex(Index)) Index = 0;
		return FPaths::ProjectContentDir() / TEXT("UI/Loading") / FString::Printf(TEXT("%02d%s.jpg"), Index, bThumbnail ? TEXT("-small") : TEXT(""));
	}

	static TSharedPtr<FDeferredCleanupSlateBrush> Read(int32 Index, bool bThumbnail)
	{
		check(IsInGameThread());
		if (UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(Path(Index, bThumbnail)))
			return FDeferredCleanupSlateBrush::CreateBrush(Texture);
		return nullptr;
	}

	// All locker tabs are constructed at startup. Only decode thumbnails on a visible tab.
	class SThumbnail final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SThumbnail) {}
			SLATE_ATTRIBUTE(int32, Index)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args)
		{
			Index = Args._Index;
			ChildSlot[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[SNew(SBox).WidthOverride(512).HeightOverride(288)[SAssignNew(Image, SImage).Image(nullptr)]]];
		}
		virtual void Tick(const FGeometry&, double, float) override
		{
			const int32 Next = Index.Get();
			if (Current == Next) return;
			Current = Next;
			Brush = Read(Current, true);
			Image->SetImage(FDeferredCleanupSlateBrush::TrySlateBrush(Brush));
			if (!Index.IsBound()) SetCanTick(false);
		}
	private:
		TAttribute<int32> Index;
		int32 Current = INDEX_NONE;
		TSharedPtr<SImage> Image;
		TSharedPtr<FDeferredCleanupSlateBrush> Brush;
	};

	TSharedRef<SWidget> Thumbnail(TAttribute<int32> Index)
	{
		return SNew(SThumbnail).Index(Index);
	}

	class SLowerShade final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLowerShade) {} SLATE_END_ARGS()
		void Construct(const FArguments&) { SetCanTick(false); }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const float H = Geometry.GetLocalSize().Y;
			FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(),
				{ FSlateGradientStop(FVector2f(0,H*.60f), FLinearColor(0,.004f,.011f,0)),
				  FSlateGradientStop(FVector2f(0,H*.88f), FLinearColor(0,.004f,.011f,.86f)),
				  FSlateGradientStop(FVector2f(0,H), FLinearColor(0,.004f,.011f,.99f)) }, Orient_Horizontal);
			return Layer;
		}
	};

	TSharedRef<SWidget> CardImage(int32 Index)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot()[Thumbnail(Index)]
			+ SOverlay::Slot()[SNew(SLowerShade)];
	}

	TSharedRef<SWidget> Make(int32 Index, const FText& Status, const FText& Tip)
	{
		// MoviePlayer can paint during world teardown. Capture only the immutable
		// brush and resolved text, with no callbacks into the game or file system.
		auto Art = Read(Index, false);
		if (!Art && Index != 0) Art = Read(0, false);
		const FLinearColor TravelCyan(.005f,.84f,1.f);
		const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		FSlateFontInfo Label = FCoreStyle::GetDefaultFontStyle("Bold", 11);
		Label.LetterSpacing = 170;
		return SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds)
			+ SOverlay::Slot()[SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.001f,.005f,.012f))]
			+ SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
				[SNew(SImage).Image_Lambda([Art]() { return FDeferredCleanupSlateBrush::TrySlateBrush(Art); })]]
			+ SOverlay::Slot()[SNew(SLowerShade)]
			+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(48,0,48,38)
			[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0,1,18,1)
				[SNew(SBox).WidthOverride(4)[SNew(SBorder).BorderImage(White).BorderBackgroundColor(TravelCyan)]]
				+ SHorizontalBox::Slot().FillWidth(1)
				[SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(STextBlock).Text(FText::FromString(TEXT("FLICK  //  KNOCKOUT"))).Font(Label).ColorAndOpacity(TravelCyan)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,3,0,5)
					[SNew(STextBlock).Text(Status).Font(FCoreStyle::GetDefaultFontStyle("Bold",26)).ColorAndOpacity(FLinearColor::White)]
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(STextBlock).Text(Tip).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(FLinearColor(.74f,.85f,.92f))]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24,0)
				[SNew(SThrobber).NumPieces(3).Animate(SThrobber::All)]];
	}
}
