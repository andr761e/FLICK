#include "UI/FlickGameLayerPrivate.h"
#include "Engine/Texture2D.h"

namespace
{
	class SGuideVector : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGuideVector) {}
			SLATE_ARGUMENT(TWeakObjectPtr<AFlickGameMode>, Mode)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Mode=Args._Mode; }
		FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
		int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
			int32 Layer,const FWidgetStyle&,bool) const override
		{
			FVector A,B;
			float Power;
			if (!Mode.IsValid() || !Mode->GuideAim(A,B,Power) || !Power || Mode->GuideAge()<2) return Layer;
			auto* PC=Mode->GetWorld()->GetFirstPlayerController();
			FVector2D P,Q;
			int32 W=0,H=0;
			if (!PC || !PC->ProjectWorldLocationToScreen(A,P) || !PC->ProjectWorldLocationToScreen(B,Q)) return Layer;
			PC->GetViewportSize(W,H);
			if (!W || !H) return Layer;
			const FVector2D Scale=FVector2D(G.GetLocalSize())/FVector2D(W,H);
			P*=Scale; Q*=Scale;
			const FVector2D D=(Q-P).GetSafeNormal(), N(-D.Y,D.X);
			const float T=FMath::SmoothStep(2.f,4.9f,Mode->GuideAge());
			Q=P+D*FMath::Min(300.,FVector2D::Distance(P,Q))*(.45f+.55f*T);
			const auto Line=[&](TArray<FVector2D> V,FLinearColor C,float Thickness){
				FSlateDrawElement::MakeLines(Out,++Layer,G.ToPaintGeometry(),V,ESlateDrawEffect::None,C,true,Thickness);
			};
			Line({P,Q},Ink,8);
			Line({P,Q},Ice,3);
			Line({Q-D*18+N*10,Q,Q-D*18-N*10},Paper,4);
			const FVector2D Cursor=P-D*Power*170*T;
			Line({P,Cursor},Brand,4);
			Line({Cursor-N*8,Cursor+N*8},Paper,5);
			FSlateDrawElement::MakeText(Out,++Layer,G.ToPaintGeometry(FVector2f(100,30),FSlateLayoutTransform(FVector2f(Cursor+N*16))),
				FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100*Power*T)),UiFont(16,true),ESlateDrawEffect::None,Paper);
			return Layer;
		}
	private:
		TWeakObjectPtr<AFlickGameMode> Mode;
	};
}

TSharedRef<SWidget> SFlickGameLayer::BuildTutorialOverlay()
{
	using Label=TFunction<FString(AFlickGameMode&)>;
	using Action=TFunction<void(AFlickGameMode&)>;
	auto Text=[this](Label L,int32 Size,FLinearColor C){
		return SNew(STextBlock).Font(UiFont(Size,true)).ColorAndOpacity(C)
			.Text_Lambda([this,L](){return GameMode.IsValid()?FText::FromString(L(*GameMode.Get())):FText::GetEmpty();});
	};
	auto Button=[this,Text](Label L, Action A,bool Primary=false){
		return SNew(SButton).ButtonStyle(Primary?&PrimaryButtonStyle:&CompactMenuButtonStyle).ContentPadding(FMargin(16,10))
			.HAlign(HAlign_Center).OnClicked_Lambda([this,A](){
				if (GameMode.IsValid()) {GameMode->PlayMenuSound(true); A(*GameMode.Get());}
				return FReply::Handled();
			})[Text(L,13,Primary?Ice:Paper)];
	};
	auto Fixed=[](FString Name)->Label {return [Name](auto&){return Name;};};
	auto Motion=Button([](auto& M)->FString{return M.IsGuideReduced()?TEXT("MOTION   /   REDUCED"):TEXT("MOTION   /   CINEMATIC");},
		[](auto& M){M.ToggleGuideMotion();});
	auto Chapters=SNew(SUniformGridPanel).SlotPadding(FMargin(4));
	for (int32 I=0;I<8;++I)
		Chapters->AddSlot(I%2,I/2)[Button(Fixed(FString::Printf(TEXT("%02d    /    %s"),I+1,AFlickGameMode::GuideTitle(I))),
			[this,I](auto& M){bGuideLibrary=false; M.BeginGuide(I);})];
	auto Menu=SNew(SVerticalBox)
		+SVerticalBox::Slot().AutoHeight()[Text(Fixed(TEXT("FLICK    /    KNOCKOUT                                          TRAINING")),14,Cyan)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,10)[Text(Fixed(TEXT("FIRST CONTACT")),48,Paper)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)[Text(Fixed(TEXT("Learn the flick. Control the arena. Win your first round.")),16,Muted)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
		[Button([](auto& M)->FString{return M.GuideCheckpoint()?FString::Printf(TEXT("RESUME    /    CHAPTER %02d"),M.GuideCheckpoint()+1):FString(TEXT("BEGIN TUTORIAL"));},
			[this](auto& M){bGuideLibrary=false; M.BeginGuide(M.GuideCheckpoint());},true)]
		+SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda([this](){return bGuideLibrary?EVisibility::Visible:EVisibility::Collapsed;})[Chapters]]
		+SVerticalBox::Slot().AutoHeight().Padding(0,10)
		[SNew(SBox).Visibility_Lambda([this](){return bGuideLibrary?EVisibility::Visible:EVisibility::Collapsed;})
			[Button(Fixed(TEXT("BOB    /    TABLE SCHOOL")),[this](auto& M){bGuideLibrary=false; M.BeginGuide(0,true);})]]
		+SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
			+SHorizontalBox::Slot().FillWidth(1)[Motion]
			+SHorizontalBox::Slot().FillWidth(1).Padding(10,0,0,0)
			[Button([this](auto&)->FString{return bGuideLibrary?TEXT("BACK"):TEXT("SKIP INTRODUCTION");},
				[this](auto& M){bGuideLibrary=false; M.GuideAction(0);})]];
	auto PanelBox=[](float Width,TSharedRef<SWidget> Body){
		return SNew(SBox).WidthOverride(Width)[SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(Ink.CopyWithNewOpacity(.94f)).AccentColor(Cyan).UseAccentForOutline(true)
			.CutSize(14).BorderWidth(1).Padding(FMargin(30,24))[Body]];
	};
	auto BobOffer=[this](){
		return bGuideLibrary && (SelectedTrainingActivity==EFlickTrainingActivity::BobBotMatch
			|| SelectedTrainingActivity==EFlickTrainingActivity::FreePlay);
	};
	auto Table=SNew(SVerticalBox)
		+SVerticalBox::Slot().AutoHeight()[Text(Fixed(TEXT("FLICK    /    BOB")),14,Cyan)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,10)[Text(Fixed(TEXT("TABLE SCHOOL")),42,Paper)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)[Text(Fixed(TEXT("Learn the striker, corner pockets and angled shots.")),16,Muted)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)
		[Button(Fixed(TEXT("LEARN BOB")),[this](auto& M){
			bGuideLibrary=false;
			SelectedTrainingActivity=EFlickTrainingActivity::None;
			M.BeginGuide(0,true);
		},true)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)
		[Button([this](auto&)->FString{return SelectedTrainingActivity==EFlickTrainingActivity::FreePlay?TEXT("GO TO FREE PLAY"):TEXT("PLAY AGAINST BOT");},
			[this](auto& M){
				bGuideLibrary=false;
				M.SelectMatchVariant(EFlickMatchVariant::Bob);
				if (SelectedTrainingActivity==EFlickTrainingActivity::FreePlay) M.StartTrainingMode();
				else { SelectedTrainingActivity=EFlickTrainingActivity::None; M.StartTrainingBotMatch(); }
			})];
	auto End=SNew(SVerticalBox)
		+SVerticalBox::Slot().AutoHeight()[Text([](auto& M)->FString{return M.GuideReward()?TEXT("FIRST CONTACT    /    +250 XP"):TEXT("FLICK    /    TRAINING");},15,Ice)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,14)[Text([](auto& M){return M.GetTutorialTitle();},32,Paper)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)[Button(Fixed(TEXT("PLAY CASUAL")),[this](auto& M){
			M.ReturnToMainMenu(); M.OpenModeSelect(); SelectedPlayPlaylist=EFlickPlayPlaylist::Casual; SelectedPlayFormat=0;},true)]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)[Button(Fixed(TEXT("CONTINUE TRAINING")),[this](auto& M){
			M.ReturnToMainMenu(); M.OpenModeSelect(); SelectedPlayPlaylist=EFlickPlayPlaylist::Training; SelectedTrainingActivity=EFlickTrainingActivity::None;})]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)[Button(Fixed(TEXT("CUSTOMIZE PUCKS")),[this](auto& M){
			M.ReturnToMainMenu(); M.OpenProfile(); SelectedProfileTab=EFlickProfileTab::Customization;})]
		+SVerticalBox::Slot().AutoHeight().Padding(0,4)[Button(Fixed(TEXT("MAIN MENU")),[](auto& M){M.ReturnToMainMenu();})];
	auto Lesson=SNew(SOverlay)
		+SOverlay::Slot()[SNew(SGuideVector).Mode(GameMode).Visibility(EVisibility::HitTestInvisible)]
		+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(28,26)
		[PanelBox(425,SNew(SVerticalBox)
			+SVerticalBox::Slot().AutoHeight()[Text([](auto& M){return M.GuideStatus();},12,Ice)]
			+SVerticalBox::Slot().AutoHeight().Padding(0,6,0,12)[Text([](auto& M){return FString::Printf(TEXT("%02d   %s"),M.GetTutorialStageNumber(),*M.GetTutorialTitle());},23,Paper)]
			+SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(4)[SNew(SProgressBar).FillColorAndOpacity(Cyan)
				.Percent_Lambda([this]()->TOptional<float>{return GameMode.IsValid()?float(GameMode->GetTutorialStageNumber())/GameMode->GetTutorialStageCount():0.f;})]])]
		+SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(28,26)
		[SNew(SHorizontalBox)
			+SHorizontalBox::Slot().AutoWidth()[SNew(SBox).Visibility_Lambda([this](){return GameMode.IsValid() && !GameMode->GuideLocked()?EVisibility::Visible:EVisibility::Collapsed;})
				[Button([](auto& M)->FString{return M.UsesGuidePad()?TEXT("Y   SHOW ME"):TEXT("H   SHOW ME");},[](auto& M){M.GuideAction(3);})]]
			+SHorizontalBox::Slot().AutoWidth().Padding(6,0)[Button(Fixed(TEXT("RETRY")),[](auto& M){M.GuideAction(2);})]
			+SHorizontalBox::Slot().AutoWidth()[SNew(SBox).Visibility_Lambda([this](){return GameMode.IsValid() && GameMode->IsGuideRequired()?EVisibility::Collapsed:EVisibility::Visible;})[Button(Fixed(TEXT("SKIP   >")),[](auto& M){M.GuideAction(1);})]]]
		+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28,26)[BuildPowerMeter()]
		+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,26)
		[PanelBox(828,SNew(SVerticalBox)
			+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Text([](auto& M){return M.GetTutorialObjective();},19,Paper)]
			+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,6,0,0)[Text([](auto& M){return M.GetTutorialHint();},15,Ice)])];
	GuideBrush.DrawAs=ESlateBrushDrawType::Image;
	GuideBrush.ImageSize=FVector2D(1280,720);
	return SNew(SOverlay).Visibility_Lambda([this](){
		if (!GameMode.IsValid()) return EVisibility::Collapsed;
		const auto Screen=GameMode->GetFrontendScreen();
		return (GameMode->IsGuideWelcome() && !GameMode->IsGuideRequired()) || (bGuideLibrary && Screen==EFlickFrontendScreen::ModeSelect) ||
			(GameMode->IsGuide() && Screen==EFlickFrontendScreen::Playing && !GameMode->IsCinematicReplayActive())
			?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;
	})
	+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(72,0)
	[SNew(SBox).Visibility_Lambda([this,BobOffer](){return GameMode.IsValid() && !GameMode->IsGuide() && !BobOffer()?EVisibility::Visible:EVisibility::Collapsed;})[PanelBox(634,Menu)]]
	+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(72,0)
	[SNew(SBox).Visibility_Lambda([BobOffer](){return BobOffer()?EVisibility::Visible:EVisibility::Collapsed;})[PanelBox(634,Table)]]
	+SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this](){return GameMode.IsValid() && GameMode->IsGuide() && !GameMode->IsGuideFilm() && !GameMode->IsTutorialComplete()?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;})[Lesson]]
	+SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(60,0)
	[SNew(SBox).Visibility_Lambda([this](){return GameMode.IsValid() && GameMode->IsGuide() && GameMode->IsTutorialComplete()?EVisibility::Visible:EVisibility::Collapsed;})[PanelBox(510,End)]]
	+SOverlay::Slot()[SNew(SOverlay).Visibility_Lambda([this](){return GameMode.IsValid() && GameMode->IsGuideFilm()?EVisibility::Visible:EVisibility::Collapsed;})
		+SOverlay::Slot()[SNew(SBorder).Padding(0).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor::Black)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image_Lambda([this](){
				GuideBrush.SetResourceObject(GameMode.IsValid()?GameMode->GuidePicture():nullptr); return &GuideBrush;})]]]
		+SOverlay::Slot().VAlign(VAlign_Top).HAlign(HAlign_Left).Padding(48,34)
			[Text([](auto& M)->FString{return M.IsGuideBob()?TEXT("BOB    /    TABLE SCHOOL"):TEXT("FLICK    /    FIRST CONTACT");},20,Ice)]
		+SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Right).Padding(48,30)
			[SNew(SBox).Visibility_Lambda([this](){return GameMode.IsValid() && GameMode->IsGuideRequired()?EVisibility::Collapsed:EVisibility::Visible;})[Button(Fixed(TEXT("SKIP INTRO    >")),[](auto& M){M.GuideAction(1);})]]];
}

