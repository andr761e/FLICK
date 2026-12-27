#pragma once

#include "Core/FlickCosmeticCatalog.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

// Protect compact home text without shading the artwork in Customize.
class SFlickNameShade final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlickNameShade) {} SLATE_END_ARGS()
	void Construct(const FArguments&) { SetCanTick(false); SetVisibility(EVisibility::HitTestInvisible); }
	FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const float W = G.GetLocalSize().X;
		const FLinearColor Shade(.001f,.004f,.009f,.68f*Style.GetColorAndOpacityTint().A);
		FSlateDrawElement::MakeGradient(Out,Layer,G.ToPaintGeometry(),
			{FSlateGradientStop(FVector2f(0,0),Shade), FSlateGradientStop(FVector2f(.47f*W,0),Shade),
			 FSlateGradientStop(FVector2f(W,0),Shade.CopyWithNewOpacity(0))}, Orient_Vertical);
		return Layer;
	}
};

// A single stroke alphabet for both the large locker badges and compact nameplates.
class SFlickTagInsignia final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlickTagInsignia) : _Item(0), _Color(FLinearColor::White) {}
		SLATE_ATTRIBUTE(int32, Item)
		SLATE_ATTRIBUTE(FLinearColor, Color)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args) { Item = Args._Item; Color = Args._Color; SetCanTick(false); }
	FVector2D ComputeDesiredSize(float) const override { return FVector2D(24,24); }
	int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const float Unit = G.GetLocalSize().X / 24.f;
		const FLinearColor StrokeColor = Color.Get() * Style.GetColorAndOpacityTint();
		auto Stroke = [&](TArray<FVector2D> Points, bool Light=false)
		{
			for (auto& P : Points) P *= Unit;
			FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,
				StrokeColor.CopyWithNewOpacity(.13f*StrokeColor.A),true,6*Unit);
			FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,
				Light ? FMath::Lerp(StrokeColor,FLinearColor::White,.65f) : StrokeColor,true,FMath::Max(1.3f,2.1f*Unit));
		};
		auto Ring = [&](float R)
		{
			TArray<FVector2D> Points;
			for (int32 I=0; I<=24; ++I) Points.Add(FVector2D(12,12) + FVector2D(R,0).GetRotated(I*15.f));
			Stroke(MoveTemp(Points));
		};
		switch (Item.Get())
		{
		case 0: Stroke({{3,4},{11,12},{3,20}}); Stroke({{12,4},{20,12},{12,20}},true); break;
		case 1: Ring(7); Stroke({{12,1},{12,9}}); Stroke({{12,15},{12,23}}); Stroke({{1,12},{9,12}}); Stroke({{15,12},{23,12}}); break;
		case 2: Stroke({{2,5},{12,14},{22,5}}); Stroke({{5,14},{12,21},{19,14}},true); break;
		case 3: Stroke({{2,20},{12,3},{22,20},{2,20}}); Stroke({{8,20},{15,10}},true); break;
		case 4: Ring(9); Stroke({{1,12},{16,12},{12,8}},true); break;
		case 5: Stroke({{2,19},{11,6},{21,18},{21,11}}); Stroke({{4,3},{18,3}},true); break;
		case 6: Stroke({{3,5},{12,2},{21,5},{19,16},{12,22},{5,16},{3,5}}); Stroke({{9,10},{12,7},{12,16}},true); break;
		case 7: Stroke({{3,4},{3,21},{20,21}}); Stroke({{21,3},{8,16},{8,9}},true); Stroke({{8,16},{15,16}},true); break;
		case 8: Stroke({{2,20},{2,7},{8,12},{12,4},{16,12},{22,7},{22,20},{2,20}}); break;
		case 9: Stroke({{2,5},{7,5},{17,19},{22,19}}); Stroke({{2,19},{7,19},{17,5},{22,5}},true); break;
		case 10: Ring(8); Stroke({{4,2},{13,4},{8,11}},true); break;
		case 11: Stroke({{2,12},{9,19},{22,5}}); Stroke({{2,5},{9,12},{16,5}},true); break;
		case 12: for (int I=0; I<3; ++I) { const FVector2D D=FVector2D(0,10).GetRotated(I*60); Stroke({FVector2D(12,12)-D,FVector2D(12,12)+D}); } break;
		case 13: Stroke({{2,12},{12,2},{22,12},{12,22},{2,12}}); Stroke({{12,3},{12,21}},true); break;
		case 14: Stroke({{2,18},{12,4},{22,18},{16,18},{12,13},{8,18},{2,18}}); break;
		case 15: Stroke({{13,2},{5,14},{12,14},{10,22},{20,9},{13,9},{13,2}}); break;
		case 16: Stroke({{12,2},{3,12},{12,22}}); Stroke({{12,6},{18,12},{12,18}},true); Stroke({{16,2},{22,9}}); break;
		default: Ring(8); Stroke({{2,22},{22,2},{14,2}},true); break;
		}
		return Layer+1;
	}
private:
	TAttribute<int32> Item;
	TAttribute<FLinearColor> Color;
};

// Geometry is in 100-unit square coordinates. Keep the centre clear for Steam avatars.
class SFlickAvatarTrim final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlickAvatarTrim) : _Item(0) {}
		SLATE_ATTRIBUTE(int32, Item)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args) { Item = Args._Item; SetCanTick(false); }
	FVector2D ComputeDesiredSize(float) const override { return FVector2D(100,100); }
	int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const int32 Id = Item.Get();
		const FVector2D Scale = G.GetLocalSize() * .01f;
		const int32 Set = FlickCosmeticCatalog::GetCollection(2,Id);
		const FLinearColor FrostColor(.04f,.82f,1.f), Silver(.48f,.65f,.78f), Lime(.54f,1.f,.04f);
		const FLinearColor Accent = Set != INDEX_NONE ? FlickCosmeticCatalog::GetCollectionColor(Set)
			: Id == 2 ? Lime : Id == 1 ? FrostColor : Silver;
		auto Line = [&](TArray<FVector2D> P, FLinearColor C, float W, int32 Z)
		{
			for (auto& V : P) V *= Scale;
			FSlateDrawElement::MakeLines(Out,Layer+Z,G.ToPaintGeometry(),P,ESlateDrawEffect::None,
				C * Style.GetColorAndOpacityTint(),true,FMath::Max(1.f,float(W*Scale.X)));
		};
		if (Id>=3 && Id<=6)
		{
			// Preserve the sculpted PNG frames, with a pair of specular edge glints.
			Line({{21,5},{33,5}},FLinearColor(1,1,1,.65f),1.2f,1);
			Line({{67,95},{79,95}},FLinearColor(1,1,1,.5f),1.2f,1);
			return Layer+1;
		}
		const TArray<FVector2D> Rim={{12,5},{88,5},{95,12},{95,88},{88,95},{12,95},{5,88},{5,12},{12,5}};
		Line(Rim,FLinearColor(.004f,.011f,.023f),9,0);
		Line(Rim,Accent.CopyWithNewOpacity(.45f),5,1);
		Line(Rim,FLinearColor(.008f,.025f,.045f),3,2);
		for (int Corner=0; Corner<4; ++Corner)
		{
			const FLinearColor C = Set==2 && (Corner==0 || Corner==2) ? FrostColor : Accent;
			auto Trim = [&](TArray<FVector2D> Points, float W, bool Bright=false)
			{
				for (auto& V : Points)
				{
					if (Corner&1) V.X=100-V.X;
					if (Corner&2) V.Y=100-V.Y;
				}
				Line(Points,Bright ? FMath::Lerp(C,FLinearColor::White,.65f) : C,W,3);
			};
			Trim({{5,21},{5,12},{12,5},{24,5}},3);
			Trim({{5,12},{12,5}},1.4f,true);
			if (Id==1 || Set==0)
			{
				Trim({{8,17},{8,27},{4,31},{4,42}},1.8f);
				Trim({{28,5},{35,5},{38,8},{45,8}},1.5f);
				if (Set==0) Trim({{4,35},{10,41},{4,47}},2,true);
			}
			else if (Set==1)
			{
				Trim({{5,24},{9,31},{5,38},{9,45}},2.6f);
				Trim({{29,5},{39,5},{45,10},{50,5}},2.4f,true);
				Trim({{43,3},{50,3}},2);
			}
			else if (Id==2)
			{
				for (int I=0; I<3; ++I) Trim({{3,26+7.*I},{8,30+7.*I}},2.6f,I==0);
				Trim({{31,4},{39,9},{43,4},{50,10}},2.5f);
			}
			else if (Set==2)
			{
				Trim({{8,26},{3,37},{8,46}},2.4f);
				Trim({{26,8},{33,3},{46,3}},2,true);
			}
		}
		return Layer+3;
	}
private:
	TAttribute<int32> Item;
};
