#include "UI/FlickMenuArtwork.h"

#include "Rendering/DrawElements.h"
#include "UI/FlickUITheme.h"
#include "UI/FlickArtworkGeometry.h"
#include "Styling/CoreStyle.h"

const TCHAR* FlickMenuArtwork::AssetName(const EFlickMenuArtwork Artwork)
{
	static const TCHAR* Names[] = {
		TEXT("PlayCasualV2"), TEXT("PlayCompetitiveV2"), TEXT("PlayTrainingV2"), TEXT("PlayPrivateV2"),
		TEXT("PracticeSwitchV2"), TEXT("PracticeBob"), TEXT("TrainingTutorialV2"), TEXT("TrainingFreePlayV2"),
		TEXT("TrainingBotV2"), TEXT("TrainingBobV2"), TEXT("FormatDoublesV2"), TEXT("FormatTriplesV2"), TEXT("PlayBackdropV2"),
		TEXT("SettingsBackdropV2"), TEXT("SettingsImpactV2"),
		TEXT("ProfileBackdropV2"), TEXT("ProfileRankStageV2"), TEXT("ProfileFinishTrioV4"),
		TEXT("PracticePrecisionV3"), TEXT("PracticeKnockoutsV3"), TEXT("PracticeSwitchV3"), TEXT("PracticeBobV3"),
		TEXT("TrainingPracticeWideV3"), TEXT("ProfileIdentityBannerV3"), TEXT("ProfileShowcaseFloorV4"), TEXT("ProfilePlacementV4"), TEXT("TrainingBobBotV4")
	};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<uint8>(EFlickMenuArtwork::Count));
	return Names[FMath::Clamp(static_cast<int32>(Artwork), 0, UE_ARRAY_COUNT(Names) - 1)];
}

FVector2f FlickMenuArtwork::AuthoredSize(const EFlickMenuArtwork Artwork)
{
	if (Artwork == EFlickMenuArtwork::ProfileShowcaseFloor) return FVector2f(1448,1086);
	if (Artwork == EFlickMenuArtwork::TrainingPracticeWide || Artwork == EFlickMenuArtwork::ProfileIdentityBanner) return FVector2f(2172,724);
	if (Artwork == EFlickMenuArtwork::BobPockets
		|| Artwork == EFlickMenuArtwork::Backdrop || Artwork == EFlickMenuArtwork::SettingsBackdrop
		|| Artwork == EFlickMenuArtwork::SettingsImpact
		|| Artwork == EFlickMenuArtwork::ProfileBackdrop || Artwork == EFlickMenuArtwork::ProfileRankStage
		|| Artwork == EFlickMenuArtwork::ProfileCustomize || Artwork == EFlickMenuArtwork::ProfilePlacement
		|| Artwork == EFlickMenuArtwork::PracticePrecision || Artwork == EFlickMenuArtwork::PracticeKnockouts
		|| Artwork == EFlickMenuArtwork::PracticeSwitch || Artwork == EFlickMenuArtwork::PracticeBob) return FVector2f(1672, 941);
	if (Artwork == EFlickMenuArtwork::Bob) return FVector2f(1859, 845);
	return Artwork == EFlickMenuArtwork::BobVsBot || Artwork == EFlickMenuArtwork::Triples
		? FVector2f(1862, 845) : FVector2f(1860, 845);
}

void SFlickMenuArtwork::Construct(const FArguments& Args)
{
	Artwork = Args._Artwork;
	Clip = Args._Clip;
	CutSize = Args._CutSize;
	Selected = Args._Selected;
	bShadeForText = Args._ShadeForText;
	TextShadeStart = FMath::Clamp(Args._TextShadeStart,0.f,.95f);
	EdgeFade = Args._EdgeFade;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	SetCanTick(true);
}

void SFlickMenuArtwork::Tick(const FGeometry&, double, float Delta)
{
	if (Clip.Player || Selected.IsSet())
	{
		const float NextOpacity = Clip.Player ? Clip.Player->Opacity(Clip.Name) : 0.f;
		if (NextOpacity != ClipOpacity)
		{
			ClipOpacity = NextOpacity;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
		const bool bZoom = Clip.Player ? Clip.Player->Zoomed(Clip.Name) : Selected.Get();
		const float Next = FMath::FInterpConstantTo(Focus, bZoom ? 1.f : 0.f, Delta, 5.5f);
		if (Next != Focus)
		{
			Focus = Next;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
		if (Brush.GetResourceObject()) return;
	}
	if (!Texture.IsValid())
	{
		const FString Name = FlickMenuArtwork::AssetName(Artwork);
		Texture.Reset(LoadObject<UTexture2D>(nullptr,
			*FString::Printf(TEXT("/Game/UI/MenuArtwork/T_Menu_%s.T_Menu_%s"), *Name, *Name)));
		if (!Texture.IsValid()) { SetCanTick(false); return; }
	}
#if WITH_EDITOR
	// A fresh editor DDC compiles BC7 asynchronously. Don't cache a blank Slate
	// resource forever while that work is pending. Cooked games skip this branch.
	if (Texture.IsValid() && Texture->IsCompiling()) return;
#endif
	if (Texture.IsValid() && !Texture->GetResource()) return;
	Brush.SetResourceObject(Texture.Get());
	SetCanTick(Clip.Player.IsValid() || Selected.IsBound());
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 SFlickMenuArtwork::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
	FSlateWindowElementList& Elements, const int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	if (!Texture.IsValid()) return Layer;
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 0 || Size.Y <= 0) return Layer;
	// Authored aspect ratio, independent of power-of-two cooked mip dimensions.
	const FVector2f AuthoredSize = FlickMenuArtwork::AuthoredSize(Artwork);
	const float SourceAspect = AuthoredSize.X / AuthoredSize.Y;
	const float Aspect = Size.X / Size.Y;
	FVector2f Min(0, 0), Max(1, 1);
	if (Aspect > SourceAspect)
	{
		Min.Y = (1 - SourceAspect / Aspect) * .5f;
		Max.Y = 1 - Min.Y;
	}
	else
	{
		Min.X = (1 - Aspect / SourceAspect) * .5f;
		Max.X = 1 - Min.X;
	}
	const float Ease = FMath::SmoothStep(0.f, 1.f, Focus);
	const FVector2f ZoomInset = (Max - Min) * (.018f * Ease);
	Min += ZoomInset;
	Max -= ZoomInset;
	// Rectangular Slate clipping cannot follow cut corners. Draw the texture on
	// the actual eight-sided polygon, so no image can escape its card frame.
	const float Cut = FMath::Clamp(CutSize, 0.0f, FMath::Min(Size.X, Size.Y) * .24f);
	if (CachedPolygonSize != Size)
	{
		CachedPolygons = FlickArtworkGeometry::FadePolygons(FlickUITheme::GetPanelOutline(Size, Cut), Size, EdgeFade);
		CachedPolygonSize = Size;
	}
	const auto& Transform = Geometry.GetAccumulatedRenderTransform();
	const float Gain = Selected.IsSet() ? .81f + .19f * (Selected.Get() ? 1.f : Ease) : 1.f;
	const FLinearColor Tint = Style.GetColorAndOpacityTint() * FLinearColor(Gain, Gain, Gain, 1.f);
	const ESlateDrawEffect Effect = bParentEnabled && IsEnabled() ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
	auto& Vertices = PaintVertices;
	auto& Indices = PaintIndices;
	Vertices.Reset(); Indices.Reset();
	for (const auto& Polygon : CachedPolygons)
	{
		const SlateIndex Start = static_cast<SlateIndex>(Vertices.Num());
		for (const FVector2D& Point : Polygon)
		{
			const FVector2f Uv = Min + FVector2f(Point / Size) * (Max - Min);
			FLinearColor Color = Tint;
			// Recede behind the playlist header. Keep the warm floor reflections
			// visible below the cards while suppressing the high stadium lights.
			if (Artwork == EFlickMenuArtwork::Backdrop)
			{
				const float Height = Point.Y / Size.Y;
				Color *= FMath::Lerp(FLinearColor(.12f,.19f,.24f), FLinearColor(.52f,.64f,.72f), Height);
			}
			Color.A *= FlickArtworkGeometry::Opacity(Point,Size,EdgeFade);
			Vertices.Add(FSlateVertex::Make(Transform,FVector2f(Point),Uv,Color.ToFColor(true)));
		}
		for (int32 Index = 1; Index + 1 < Polygon.Num(); ++Index)
			Indices.Append({Start,static_cast<SlateIndex>(Start+Index),static_cast<SlateIndex>(Start+Index+1)});
	}
	int32 ImageLayer = Layer;
	if (ClipOpacity < 1.f)
		FSlateDrawElement::MakeCustomVerts(Elements, Layer, Brush.GetRenderingResource(), Vertices, Indices, nullptr, 0, 0, Effect);
	if (ClipOpacity > 0.f && Clip.Player && Clip.Player->Opacity(Clip.Name) > 0.f)
	{
		// Independent cover crop for the film, sharing the still's clipped silhouette.
		constexpr float FilmAspect = float(FFlickPlaylistPreview::Width) / FFlickPlaylistPreview::Height;
		const FVector2f Span = FVector2f(FMath::Min(1.f, Aspect / FilmAspect), FMath::Min(1.f, FilmAspect / Aspect));
		for (auto& Vertex : Vertices)
		{
			const FVector2f Point = (FVector2f(Vertex.TexCoords[0], Vertex.TexCoords[1]) - Min) / (Max - Min);
			const FVector2f UV = FVector2f(.5f,.5f) + (Point - FVector2f(.5f,.5f)) * Span;
			Vertex.TexCoords[0] = UV.X;
			Vertex.TexCoords[1] = UV.Y;
			Vertex.Color.A = FMath::RoundToInt(Vertex.Color.A * ClipOpacity);
		}
		FSlateDrawElement::MakeCustomVerts(Elements, ++ImageLayer, Clip.Player->GetBrush().GetRenderingResource(), Vertices, Indices, nullptr, 0, 0, Effect);
	}
	if (!bShadeForText) return ImageLayer;

	// Soft lower scrim, not an opaque rectangular text band. Each horizontal
	// slice follows the same cut silhouette as the image, including the corners.
	// Protect the left-aligned overline from bright pucks. Keep more of the
	// illustration on the right and leave custom score-strip fades intact.
	const bool bOriginalShade = FMath::IsNearlyEqual(TextShadeStart,.30f);
	const float FadeStartY = FMath::Clamp(static_cast<float>(Size.Y)*(bOriginalShade ? .38f : TextShadeStart),Cut,static_cast<float>(Size.Y)-Cut);
	const float FadeMidY = FMath::Clamp(static_cast<float>(Size.Y)*(bOriginalShade ? .68f : (TextShadeStart+1)*.5f),FadeStartY,static_cast<float>(Size.Y)-Cut);
	const float Rows[] = {0, Cut, FadeStartY, FadeMidY,
		static_cast<float>(Size.Y) - Cut, static_cast<float>(Size.Y)};
	Vertices.Reset(); Indices.Reset();
	for (int32 Row = 0; Row < UE_ARRAY_COUNT(Rows); ++Row)
	{
		const float Y = Rows[Row];
		const float Inset = FMath::Max(0.0f, FMath::Max(Cut - Y, Y - (Size.Y - Cut)));
		const float Fraction = Y / Size.Y;
		const float Alpha = FMath::GetMappedRangeValueClamped(FVector2f(TextShadeStart, 1.f), FVector2f(.01f, .96f), Fraction);
		const float Caption = bOriginalShade ? FMath::SmoothStep(.28f,.68f,Fraction) : 0.f;
		const FLinearColor CaptionInk(.001f, .006f, .011f, Alpha);
		const FColor Left = (CaptionInk.CopyWithNewOpacity(FMath::Min(.97f, Alpha + Caption*.29f)) * Tint).ToFColor(true);
		const FColor Right = (CaptionInk.CopyWithNewOpacity(Alpha - Caption*.08f) * Tint).ToFColor(true);
		Vertices.Add(FSlateVertex::Make(Transform, FVector2f(Inset, Y), FVector2f::ZeroVector, Left));
		Vertices.Add(FSlateVertex::Make(Transform, FVector2f(Size.X - Inset, Y), FVector2f::ZeroVector, Right));
		if (Row > 0)
		{
			const SlateIndex I = static_cast<SlateIndex>((Row - 1) * 2);
			Indices.Append({I, static_cast<SlateIndex>(I + 1), static_cast<SlateIndex>(I + 2),
				static_cast<SlateIndex>(I + 1), static_cast<SlateIndex>(I + 3), static_cast<SlateIndex>(I + 2)});
		}
	}
	FSlateDrawElement::MakeCustomVerts(Elements, ImageLayer + 1, FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))->GetRenderingResource(), Vertices, Indices, nullptr, 0, 0, Effect);
	return ImageLayer + 1;
}
