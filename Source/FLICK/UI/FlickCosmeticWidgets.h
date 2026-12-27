#pragma once

#include "Core/FlickCosmeticCatalog.h"
#include "Core/FlickTrailStyle.h"
#include "Core/FlickSpawnStyle.h"
#include "Core/FlickKnockoutStyle.h"
#include "Core/FlickVisualSettings.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

// Small, bounded native previews: no render targets, extra scenes or asset dependencies.
class SFlickCosmeticSwatch final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlickCosmeticSwatch) : _Category(2), _Item(0) {}
		SLATE_ATTRIBUTE(int32, Category)
		SLATE_ATTRIBUTE(int32, Item)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args)
	{
		Category = Args._Category; Item = Args._Item;
		SetCanTick(false); ForceVolatile(true);
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FlickCosmeticCatalog::IsEffectCategory(Category.Get()) ? FVector2D(140,65) : FVector2D(110,88); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& WidgetStyle, bool bEnabled) const override
	{
		const int32 Selected = Item.Get();
		const int32 Group = FlickCosmeticCatalog::GetCollection(Category.Get(), Selected);
		const FLinearColor Accent = (Category.Get() == FlickCosmeticCatalog::TrailCategory ? FlickTrailStyle::Get(Selected).Primary
			: Category.Get() == FlickCosmeticCatalog::SpawnCategory ? FlickSpawnStyle::Get(Selected).Primary
			: Category.Get() == FlickCosmeticCatalog::KnockoutCategory ? FlickKnockoutStyle::Get(Selected).Primary
			: Group != INDEX_NONE ? FlickCosmeticCatalog::GetCollectionColor(Group)
			: Selected == 2 ? FLinearColor(1.0f, 0.3f, 0.04f) : Selected == 1 ? FLinearColor(0.02f, 0.7f, 1.0f)
			: FLinearColor(0.38f, 0.47f, 0.52f)) * WidgetStyle.GetColorAndOpacityTint();
		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		// Keep slow symbol motion precise even on a long-running system.
		const float Time = FMath::Fmod(FPlatformTime::Seconds(), 4.0 * UE_DOUBLE_PI);
		const bool bSymbol = FlickCosmeticCatalog::IsEffectCategory(Category.Get());
		const auto Highlight = [](FLinearColor C) { return FMath::Lerp(C, FLinearColor::White, .47f); };
		const auto Line = [&](const TArray<FVector2D>& Points, const FLinearColor& Color, float Width = 1.4f)
		{
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, Color.CopyWithNewOpacity(Color.A * (bSymbol ? .14f : .07f)), true, Width + 6.0f);
			FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, Color, true, bSymbol ? FMath::Max(1.65f, Width) : Width);
		};
		const auto Arc = [&](FVector2D Origin, float Radius, float Start, float End, FLinearColor Color, float Width = 1.4f, float Flatten = 1.0f)
		{
			TArray<FVector2D> Points;
			const int32 Steps = FMath::Clamp(FMath::CeilToInt(Radius * (End-Start) * .34f), 12, 56);
			Points.Reserve(Steps + 1);
			for (int32 Index = 0; Index <= Steps; ++Index)
			{
				const float Angle = FMath::Lerp(Start, End, Index / float(Steps));
				Points.Add(Origin + FVector2D(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius * Flatten));
			}
			Line(Points, Color, Width);
		};
		const float Radius = FMath::Min(Size.X * 0.27f, Size.Y * 0.36f);
		if (Category.Get() == FlickCosmeticCatalog::TrailCategory)
		{
			if (Selected == 0)
			{
				Arc(Center, 13.0f, 0.0f, 2.0f * PI, Accent, 1.4f);
				Line({Center - FVector2D(9, 9), Center + FVector2D(9, 9)}, Accent, 1.4f);
				return Layer + 2;
			}
			const auto& Trail = FlickTrailStyle::Get(Selected);
			for (int32 Lane = 0; Lane < Trail.Lanes; ++Lane)
			{
				TArray<FVector2D> Points;
				for (int32 Index = 0; Index < 36; ++Index)
				{
					const float T = Index / 35.0f;
					float Y = (Lane - (Trail.Lanes - 1) * .5f) * (Selected == 7 ? 3 : 2.2f);
					if (Selected == 2 || Selected == 4 || Selected == 5 || Selected == 9 || Selected == 12)
						Y += FMath::Sin(T * 8 - Time * 2 + Lane * 2) * 6 * (1-T);
					if (Selected == 6) Y += FMath::Sin(Index * 39 + Lane * 7 + Time * 6) * 7 * (1-T);
					Points.Add(FVector2D(Size.X * (.09f + .62f * T), Center.Y + Y * (1.32f-.55f*T) + 6.f - 10.f*T));
				}
				const FLinearColor Color = Selected == 7 ? FlickTrailStyle::Rainbow(Lane / 7.0f)
					: FMath::Lerp(Accent, Trail.Secondary, Lane / float(Trail.Lanes - 1));
				Line(Points, Color.CopyWithNewOpacity(Selected == 9 || Selected == 12 ? .5f : .8f),
					Lane == 0 ? (Selected == 9 || Selected == 12 ? 7.f : 3.f) : 1.f);
			}
			const FVector2D Head(Size.X*.8f, Center.Y-4);
			Arc(Head + FVector2D(0,5), 13, 0, PI, Accent, 2.5f, .52f);
			Arc(Head, 13, 0, 2*PI, Highlight(Accent), 2.f, .52f);
			Arc(Head, 6, 0, 2*PI, Accent, 2.5f, .52f);
			const float Glint = FMath::Frac(Time / PI);
			const FVector2D P0(Size.X*(.09f+.62f*Glint),Center.Y+6-10*Glint);
			Line({P0-FVector2D(8,-1), P0}, Highlight(Accent).CopyWithNewOpacity(FMath::Sin(Glint*PI)),2.3f);
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const FVector2D P(Size.X * (.14f + Index*.09f), Center.Y + (Index % 2 ? -1 : 1) * (14 + Index % 3 * 3 + 2*FMath::Sin(Time*2+Index)));
				const FLinearColor Color = Selected == 7 ? FlickTrailStyle::Rainbow(Index / 6.0f) : Trail.Secondary;
				if (Selected == 11)
					Line({P + FVector2D(0,3), P + FVector2D(-3,0), P + FVector2D(-3,-2), P + FVector2D(-1,-3),
						P, P + FVector2D(1,-3), P + FVector2D(3,-2), P + FVector2D(3,0), P + FVector2D(0,3)}, Color, 1.f);
				else if (Selected == 10)
					Line({P, P + FVector2D(3,0), P + FVector2D(3,3), P + FVector2D(0,3), P}, Color, 2.f);
				else if (Selected == 3)
					Line({P + FVector2D(0,-3), P + FVector2D(2,0), P + FVector2D(0,3), P + FVector2D(-2,0), P + FVector2D(0,-3)}, Color, 1.f);
				else
				{
					Line({P - FVector2D(2,0), P + FVector2D(2,0)}, Color, 1.f);
					if (Selected == 8 || Selected == 9) Line({P - FVector2D(0,3), P + FVector2D(0,3)}, Color, 1.f);
				}
			}
		}
		else if (Category.Get() == FlickCosmeticCatalog::SpawnCategory)
		{
			using EPattern = FlickSpawnStyle::EPattern;
			const auto& Spawn = FlickSpawnStyle::Get(Selected);
			const FVector2D Base(Center.X, Size.Y*.76f);
			if (Selected == 0)
			{
				Arc(Base, Radius*.5f, 0, 2*PI, Accent, 2.f, .4f);
				Line({Base-FVector2D(0,30),Base-FVector2D(0,12)},Accent,1.5f);
				Line({Base-FVector2D(6,18),Base-FVector2D(0,12),Base+FVector2D(6,-18)}, Highlight(Accent), 2.f);
				return Layer+2;
			}
			Arc(Base, Radius*1.35f, 0, 2*PI, Accent, 2.f, .28f);
			Arc(Base, Radius*1.35f, Time, Time+1.35f, Highlight(Accent), 2.6f, .28f);
			Arc(Base, Radius*.6f, 0, 2*PI, Spawn.Secondary, 2.f, .3f);
			if (Spawn.Pattern == EPattern::Sparks || Spawn.Pattern == EPattern::Gold)
			{
				for (int32 I=0; I<9; ++I)
				{
					const float U = FMath::Frac(Time/PI + I*.382f);
					const FVector2D P = Base + FVector2D((I-4)*(4+5*U),-7-U*36);
					const float W = (Spawn.Pattern == EPattern::Gold ? 5 : 3)*FMath::Sin(PI*U);
					Line({P-FVector2D(0,W),P+FVector2D(0,W)}, Highlight(Accent),2.f);
					if (Spawn.Pattern == EPattern::Gold) Line({P-FVector2D(W,0),P+FVector2D(W,0)}, Spawn.Secondary);
				}
				return Layer+2;
			}
			if (Spawn.Pattern == EPattern::Galaxy)
			{
				const FVector2D Origin = Base-FVector2D(0,28);
				for (int32 Arm = 0; Arm < 3; ++Arm)
				{
					TArray<FVector2D> Points;
					for (int32 I = 0; I < 36; ++I)
					{
						const float T = I/35.f, A = T*7 + Arm*2*PI/3 + Time*.5f;
						Points.Add(Origin+FVector2D(FMath::Cos(A),FMath::Sin(A)*.65f)*(3+T*Radius));
					}
					Line(Points,FMath::Lerp(Accent,Spawn.Secondary,Arm/2.f),1.8f);
				}
				Line({Origin-FVector2D(0,5),Origin+FVector2D(0,5)},Spawn.Secondary,1.2f);
				Line({Origin-FVector2D(5,0),Origin+FVector2D(5,0)},Accent,1.2f);
				return Layer+2;
			}
			for (int32 I = 0; I < 5; ++I)
			{
				const float Phase = I/5.f;
				const FLinearColor C = Spawn.Pattern == EPattern::Prism ? FlickSpawnStyle::Spectrum(Phase)
					: FMath::Lerp(Accent,Spawn.Secondary,Phase);
				if (Spawn.Pattern == EPattern::Ice)
				{
					const FVector2D P = Base+FVector2D((I-2)*9,0);
					Line({P-FVector2D(4,0), P-FVector2D(0,22+I%3*10),P+FVector2D(4,0)},C,1.8f);
				}
				else if (Spawn.Pattern == EPattern::Lightning)
				{
					const FVector2D P = Base+FVector2D((I-2)*9,0);
					Line({P,P+FVector2D(-5,-12),P+FVector2D(3,-22),P+FVector2D(-2,-34),
						Base-FVector2D(0,49)},C,1.4f);
				}
				else if (Spawn.Pattern == EPattern::Fire || Spawn.Pattern == EPattern::Spirit )
				{
					TArray<FVector2D> Points;
					for (int32 J = 0; J < 24; ++J)
					{
						const float T = J/23.f;
						Points.Add(Base+FVector2D(FMath::Sin(T*9+I*1.3f-Time*2)*Radius*(1-T)*.76f,-T*48));
					}
					Line(Points,C.CopyWithNewOpacity(.7f),I%2 ? 1.f : 2.5f);
				}
				else if (Spawn.Pattern == EPattern::Portal || Spawn.Pattern == EPattern::Pulse)
				{
					const bool bPortal = Spawn.Pattern == EPattern::Portal;
					const float A = (bPortal && I%2 ? -Time : Time)+I;
					Arc(Base-FVector2D(0,8+I*9),Radius*(bPortal ? 1.f-I*.1f : .68f),A,A+PI*(bPortal ? 1.53f : 2.f),C,2.f,.3f);
				}
				else if (Spawn.Pattern == EPattern::Hearts || Spawn.Pattern == EPattern::Pixel)
				{
					const FVector2D P = Base+FVector2D((I-2)*10,-12-I%3*12);
					if (Spawn.Pattern == EPattern::Hearts)
						Line({P+FVector2D(0,4),P+FVector2D(-4,0),P+FVector2D(-4,-3),P+FVector2D(-2,-4),
							P,P+FVector2D(2,-4),P+FVector2D(4,-3),P+FVector2D(4,0),P+FVector2D(0,4)},C,1.2f);
					else Line({P,P+FVector2D(4,0),P+FVector2D(4,-4),P+FVector2D(0,-4),P},C,2.f);
				}
				else
				{
					const FVector2D P = Base+FVector2D((I-2)*9,0);
					Line({P,P-FVector2D(0,45)},C.CopyWithNewOpacity(.65f),I%2 ? 1.f : 2.f);
				}
			}
		}
		else
		{
			using EPattern = FlickKnockoutStyle::EPattern;
			const auto& Look = FlickKnockoutStyle::Get(Selected);
			const EPattern Pattern = Look.Pattern;
			const float Pulse = .5f+.5f*FMath::Sin(2*Time);
			Arc(Center+FVector2D(0,16),Radius*1.3f,0,2*PI,Accent.CopyWithNewOpacity(.36f),1.6f,.28f);
			Arc(Center,4+Pulse,0,2*PI,Highlight(Accent),2.6f);
			if (Pattern == EPattern::Shock || Pattern == EPattern::Water)
			{
				for (int32 I=0; I<3; ++I)
				{
					const float U=FMath::Frac(Time/PI+I/3.f);
					Arc(Center, 7+U*30, 0, 2*PI, Look.Secondary.CopyWithNewOpacity(1-U*U),2.4f,Pattern==EPattern::Shock?.76f:.48f);
				}
				if (Pattern==EPattern::Shock) return Layer+2;
			}
			if (Pattern == EPattern::Galaxy || Pattern == EPattern::Vortex || Pattern == EPattern::Arcane)
			{
				for (int32 Arm = 0; Arm < 3; ++Arm)
				{
					TArray<FVector2D> Points;
					for (int32 I = 0; I < 32; ++I)
					{
						const float T = I/31.f, A = T*7+Arm*2*PI/3+(Pattern == EPattern::Vortex ? Time : -Time);
						Points.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A)*.65f)*(3+T*Radius));
					}
					Line(Points,FMath::Lerp(Accent,Look.Secondary,Arm/2.f),2.f);
				}
			}
			else for (int32 I = 0; I < 10; ++I)
			{
				const float A = I*2*PI/10;
				const FVector2D D(FMath::Cos(A),FMath::Sin(A)*.8f), Side(-D.Y,D.X);
				const FVector2D P = Center+D*(Radius+2*FMath::Sin(Time*2+I));
				const FLinearColor C = Pattern == EPattern::Prism || Pattern == EPattern::Confetti
					|| Pattern == EPattern::Hologram ? FlickKnockoutStyle::Spectrum(I/10.f)
					: FMath::Lerp(Accent,Look.Secondary,I/10.f);
				if (Pattern == EPattern::Lightning)
					Line({Center+D*3,Center+D*Radius*.4f+Side*4,Center+D*Radius*.7f-Side*3,P},C,1.8f);
				else if (Pattern == EPattern::Ice || Pattern == EPattern::Hologram)
					Line({P-D*6,P+Side*3,P+D*6,P-Side*3,P-D*6},C,1.5f);
				else if (Pattern == EPattern::Hearts)
					Line({P+FVector2D(0,4),P+FVector2D(-4,0),P+FVector2D(-4,-3),P+FVector2D(-2,-4),
						P,P+FVector2D(2,-4),P+FVector2D(4,-3),P+FVector2D(4,0),P+FVector2D(0,4)},C,1.3f);
				else if (Pattern == EPattern::Pixel || Pattern == EPattern::Confetti)
					Line({P,P+FVector2D(4,0),P+FVector2D(4,4),P+FVector2D(0,4),P},C,1.8f);
				else if (Pattern == EPattern::Toxic || Pattern == EPattern::Water || Pattern == EPattern::Smoke)
					Arc(P,3+I%3,0,2*PI,C.CopyWithNewOpacity(.7f),1.4f);
				else if (Pattern == EPattern::Spirit || Pattern == EPattern::Fire)
				{
					TArray<FVector2D> Points;
					for (int32 J = 0; J < 20; ++J)
					{
						const float T = J/19.f;
						Points.Add(Center+D*(3+Radius*T)+Side*FMath::Sin(T*8-Time*2)*3);
					}
					Line(Points,C,2.f);
				}
				else if (Pattern == EPattern::Comic || Pattern == EPattern::Prism)
					Line({Center+D*10-Side*4,P+D*(I%2?0:6),Center+D*10+Side*4},C,2.f);
				else
				{
					Line({Center+D*8,P},C,I%2 ? 1.8f : 3.f);
					if (Pattern != EPattern::Basic) Line({P+D*3,P+D*6},Highlight(C),2.f);
				}
			}
		}
		return Layer + 2;
	}
private:
	TAttribute<int32> Category, Item;
};
