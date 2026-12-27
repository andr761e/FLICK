#pragma once
#include "Core/FlickRankTransition.h"
#include "Core/FlickProgression.h"
#include "UI/FlickRankBadge.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"

// This sits inside the summary, so its clock starts only once the podium has cleared.
class SFlickMilestone : public SCompoundWidget
{
public:
 struct FResult
 {
  FString Match;
  FFlickRatingUpdate Rating;
  int64 StartXP = 0;
  int32 Award = 0;
  double Time = 0;
 };
 SLATE_BEGIN_ARGS(SFlickMilestone) {}
  SLATE_ATTRIBUTE(FResult, Result)
  SLATE_EVENT(FSimpleDelegate, OnPromotion)
 SLATE_END_ARGS()
 void Construct(const FArguments& Args)
 {
  Result = Args._Result;
  OnPromotion = Args._OnPromotion;
  SetVisibility(EVisibility::HitTestInvisible);
  ForceVolatile(true);
  ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
  [SNew(SBox).WidthOverride(184).HeightOverride(184).RenderTransformPivot(FVector2D(.5,.5))
   .RenderTransform_Lambda([this](){
    const float Scale = Age < Reveal ? 1.f - .32f * Smooth(Phase(Age,1.26f,.39f))
      : FlickRankTransition::BadgeScale(Age,1);
    return FSlateRenderTransform(FScale2D(Scale),FVector2D(0,-29+(Age<Reveal?0.f:FlickRankTransition::BadgeOffset(Age,1))));
   })
   [SNew(SFlickRankBadge).Size(184).Progress_Lambda([this](){ return FlickRankTransition::Progress(Rating,Age>=Reveal); })]];
 }
 double XPAge() const { return FMath::Max(0.,Now-XPStart); }
 float Fade() const { return Smooth(Phase(Age,0,.24f))*(1-Smooth(Phase(Age,Duration-.36f,.36f))); }
 float Opacity() const
 {
  // Keep the board covered between consecutive awards.
  if(Leveled() && RankStart>=0 && FMath::Abs(FMath::Abs(RankStart-XPStart)-Duration)<.001)
   return Smooth(Phase(Now-FMath::Min(RankStart,XPStart),0,.24f))*
    (1-Smooth(Phase(Now-FMath::Max(RankStart,XPStart),Duration-.36f,.36f)));
  return Fade();
 }
 virtual void Tick(const FGeometry& G,double Time,float Delta) override
 {
  SCompoundWidget::Tick(G,Time,Delta);
  const FResult R=Result.Get();
  Now=R.Time;
  if (Match!=R.Match)
  {
   Match=R.Match;
   bPromotionPlayed=false;
   Rating={}; Award=0; RankStart=XPStart=-100;
  }

  // Either result can arrive late. Queue only an actual promotion or level gain.
  if (!Rating.bAccepted && R.Rating.bAccepted)
  {
   Rating=R.Rating;
   if (FlickRankTransition::Direction(Rating)>0)
    RankStart=Leveled() ? FMath::Max(Now,XPStart+Duration) : Now;
  }
  if (!Award && R.Award>0)
  {
   Award=R.Award; Base=R.StartXP;
   XPStart=Leveled() ? FMath::Max(Now,RankStart+Duration) : Now;
  }
  Ranked=Now>=RankStart && Now<RankStart+Duration;
  Age=Ranked ? Now-RankStart : Leveled() ? Now-XPStart : -1;
  // The mechanical strike in U07A starts 430 ms into the low swell.
  if (Ranked && !bPromotionPlayed && Age >= Reveal-.430f)
  {
   bPromotionPlayed=true;
   OnPromotion.ExecuteIfBound();
  }
 }
 virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Cull,
  FSlateWindowElementList& Out,int32 Z,const FWidgetStyle& Style,bool Enabled) const override
 {
  float Alpha=Opacity();
  if (Alpha<=0) return Z;
  const FVector2D Center=G.GetLocalSize()*.5;
  const FVector2D Hub=Center-FVector2D(0,29);
  const FLinearColor Accent=Ranked ? FLinearColor(1,.43f,.062f) : FLinearColor(.01f,.82f,1);
  const FLinearColor White(.94f,.99f,1), Soft(.48f,.69f,.8f);
  const auto TintAt=[&](FLinearColor C,float A){return C.CopyWithNewOpacity(A*Alpha)*Style.GetColorAndOpacityTint();};
  const auto Line=[&](TArray<FVector2D> P,FLinearColor C,float A,float W){
   if(A>.001f) FSlateDrawElement::MakeLines(Out,Z,G.ToPaintGeometry(),P,ESlateDrawEffect::None,TintAt(C,A),true,W);
  };
  const auto Text=[&](FString Label,float Y,int32 Size,FLinearColor Color,float A=1.f,int32 Tracking=0){
   if(A<=0)return;
   auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Size);
   Font.LetterSpacing=Tracking;
   const FVector2D Extent=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label,Font);
   FSlateDrawElement::MakeText(Out,Z,G.ToPaintGeometry(Extent,FSlateLayoutTransform(Center+FVector2D(0,Y)-Extent*.5)),
     Label,Font,ESlateDrawEffect::None,TintAt(Color,A));
  };
  const float Hit=Age-Reveal;
  const bool New=Hit>=0;
  const float Charge=Smooth(Phase(Age,.25f,Reveal-.25f));
  const float Burst=Phase(Hit,0,.96f);
  const float Flash=New ? FMath::Square(1-Burst) : 0;
  const float Swap=New ? Smooth(Phase(Hit,0,.18f)) : 1-Smooth(Phase(Age,1.34f,.31f));
  const auto Stop=[&](float Y,FLinearColor C){return FSlateGradientStop(FVector2f(0,Y),TintAt(C,1));};
  FSlateDrawElement::MakeGradient(Out,Z,G.ToPaintGeometry(),
   {Stop(0,{.004f,.018f,.035f}),Stop(238,FLinearColor(.006f,.034f,.064f)+Accent*(.018f+.085f*Flash)),Stop(540,{.001f,.007f,.018f})},Orient_Horizontal);
  ++Z;
  Alpha=Fade();
  for (int32 Side : {-1,1})
  {
   const float X=Side*449;
   Line({Center+FVector2D(0,-269),Center+FVector2D(X,-269),Center+FVector2D(X,269),Center+FVector2D(0,269)},Accent,.54f,1);
   // Catch light at the panel corners as the medal lands.
   for(int32 Edge : {-1,1})
   {
    const FVector2D Corner=Center+FVector2D(X,Edge*269);
    Line({Corner-FVector2D(Side*(52+Flash*112),0),Corner,Corner-FVector2D(0,Edge*16)},Accent,.9f,3);
   }
   const float Reach=Smooth(Phase(Age,0,.52f));
   for (int32 I=0;I<5;++I)
   {
    const float Y=(I-2)*13;
    Line({Hub+FVector2D(Side*148,Y),Hub+FVector2D(Side*(148+Reach*(285-FMath::Abs(Y)*6)),Y)},Accent,I==2?.4f:.09f,1);
   }
   for(int32 I=0;I<3;++I)
   {
    float Xc=Side*(168+I*28+46*(1-Charge)+Burst*44);
    Line({Hub+FVector2D(Xc,18),Hub+FVector2D(Xc+Side*13,0),Hub+FVector2D(Xc,-18)},Accent,(.62f+.38f*Flash)*(1-I*.25f),4);
   }
  }
  auto Ray=[](float A){return FVector2D(FMath::Cos(A),FMath::Sin(A));};
  const auto Arc=[&](float Radius,float Span,float A,float Width){
   TArray<FVector2D> Points;
   for(int32 I=0;I<=100;++I) Points.Add(Hub+Ray(UE_TWO_PI*(Span*I/100-.25f))*Radius);
   Line(MoveTemp(Points),Accent,A,Width);
  };
  Arc(115,1,.14f,12);
  Arc(115,New?1:Charge,.88f-.6f*Burst,3);
  Arc(111+Burst*48,1,Flash*.76f,2);
  for(int32 I=0;I<72;++I)
  {
   const FVector2D D=Ray(UE_TWO_PI*(I/72.f-.25f));
   Line({Hub+D*123,Hub+D*(I%6?127:134)},Accent,I/72.f<Charge?.64f:.16f,1.6f);
   if(!New || Burst>=1) continue;
   const float T=Phase(Hit,(I%5)*.021f,.82f);
   const FVector2D V=Ray(I*2.39996f);
   const FVector2D P=Hub+V*111+FVector2D(V.X*242,V.Y*51)*(1-FMath::Square(1-T))*(.4+(I%9)*.075);
   Line({P,P+V*(13-11*T)},I%3?Accent:White,FMath::Square(1-T),I%2?2:1);
  }
  ++Z;
  Text(Ranked?TEXT("COMPETITIVE"):TEXT("ACCOUNT PROGRESSION"),-217,13,Accent,1,240);
  const auto L=FlickProgression::Level(Base+Award);
  const auto Old=FlickProgression::Level(Base);
  if(Ranked)
  {
   FWidgetStyle ChildStyle=Style;
   ChildStyle.BlendColorAndOpacityTint(FLinearColor(1,1,1,Swap*Alpha));
   Z=SCompoundWidget::OnPaint(Args,G,Cull,Out,Z,ChildStyle,Enabled)+1;
  }
  else
  {
   Text(TEXT("LEVEL"),-82,12,Accent,1,180);
   const int32 Number=New?L.Number:Old.Number;
   Text(FString::FromInt(Number),-20+14*(1-Swap),FMath::Min(74,220/FString::FromInt(Number).Len())+int32(8*Flash),White,Swap);
  }
  const bool Placement=Ranked && Rating.MatchesPlayed==FlickRankRules::PlacementMatchCount;
  const FString Title=Ranked?(New?(Placement?TEXT("PLACEMENTS COMPLETE"):TEXT("RANK UP")):TEXT("RATING UPDATE"))
    :(New?TEXT("LEVEL UP"):TEXT("MATCH XP"));
  Text(Title,144+12*(1-Swap),32,White,Swap,60);
  if(Ranked)
  {
   Text(FString::Printf(TEXT("%s    /    %d MMR    (%+d)"),*FlickRankRules::GetRankLabel(FlickRankTransition::Progress(Rating,New)),
    FlickRankTransition::RatingAt(Rating,Age),Rating.NewRating-Rating.OldRating),201,16,Accent);
  }
  else
  {
   const float Fill=New?L.Fraction()*Smooth(Phase(Hit,.08f,.75f)):FMath::Lerp(Old.Fraction(),1.f,Charge);
   Text(FString::Printf(TEXT("+%d XP EARNED"),Award),197,14,Soft);
   Line({Center+FVector2D(-205,229),Center+FVector2D(205,229)},Accent,.17f,6);
   if(Fill>0)Line({Center+FVector2D(-205,229),Center+FVector2D(-205+410*Fill,229)},Accent,1,6);
  }
  return Z;
 }
private:
 static constexpr float Duration=3.55f, Reveal=FlickRankTransition::RevealSeconds;
 static float Smooth(float T){return FlickRankTransition::Smooth(T);}
 static float Phase(float T,float Start,float Length){return FlickRankTransition::Phase(T,Start,Length);}
 bool Leveled() const {return Award>0 && FlickProgression::Level(Base+Award).Number>FlickProgression::Level(Base).Number;}
 FSimpleDelegate OnPromotion;
 bool bPromotionPlayed=false;
 TAttribute<FResult> Result;
 FString Match;
 FFlickRatingUpdate Rating;
 double Now=0, XPStart=-100, RankStart=-100;
 int64 Base=0;
 int32 Award=0;
 float Age=-1;
 bool Ranked=false;
};

