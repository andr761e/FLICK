#include "UI/FlickCareerWidgets.h"
// main menu, profile, social, shop
#include "UI/FlickGameLayerPrivate.h"
#include "UI/FlickSavedReplays.h"
#include "Misc/Paths.h"
#include "UI/FlickCosmeticWidgets.h"
#include "UI/FlickIdentityWidgets.h"
#include "UI/FlickLockerStyle.h"
#include "UI/FlickProfileStyle.h"
#include "UI/FlickProfileWidgets.h"
#include "UI/FlickPlaylistWidgets.h"

static TAutoConsoleVariable<int32> CVarFlickMainMenuBackdrop(
	TEXT("flick.MainMenuBackdrop"), 0,
	TEXT("Show the full-screen main-menu tint and decorative backdrop (0 = off, 1 = on)."),
	ECVF_Default);

namespace
{
	TSharedRef<SWidget> SocialAction(const FString& Label, FOnClicked Click,
		const FButtonStyle* ButtonStyle, FLinearColor Accent = Cyan, bool bPrimary = false)
	{
		TSharedRef<SButton> Button = SNew(SButton).ButtonStyle(ButtonStyle)
			.ContentPadding(0).OnClicked(Click).Tag(FName(*FString(TEXT("SocialAction_") + Label)));
		const TWeakPtr<SButton> WeakButton = Button;
		Button->SetContent(SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).CutSize(7).UseAccentForOutline(true)
			.BackgroundColor_Lambda([WeakButton, bPrimary]()
			{ const auto B = WeakButton.Pin(); return bPrimary ? (B && (B->IsHovered() || B->HasKeyboardFocus()) ? BrandHover : Brand) : Ink; })
			.AccentColor_Lambda([WeakButton, Accent, bPrimary]()
			{ const auto B = WeakButton.Pin(); return bPrimary || (B && (B->IsHovered() || B->HasKeyboardFocus())) ? Brand : Accent.CopyWithNewOpacity(.6f); })
			.Padding(FMargin(10, 6))
			[SNew(SHorizontalBox)
			 + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			 [SNew(STextBlock).Text(FText::FromString(Label)).Font(UiFont(9, true)).ColorAndOpacity(bPrimary ? Ink : Paper)]
			 + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
			 [SNew(SBox).WidthOverride(14).HeightOverride(14)
			  [SNew(FlickPlaylistWidgets::SCardArrow).Divider(false).Color(bPrimary ? Ink : Accent)]]]);
		return Button;
	}

	const FSlateBrush* GetCosmeticImageBrush(const int32 Category, const int32 Index)
	{
		static const TCHAR* BannerFiles[] = {
			TEXT("Arena.png"), TEXT("Glacier.png"),
			TEXT("Blue ice.png"), TEXT("cold.png"), TEXT("Crystal.png"), TEXT("Fire red.png"),
			TEXT("Red crystal.png"), TEXT("Robotic.png"), TEXT("rock.png"), TEXT("tundra.png"),
			TEXT("CryoCircuit.png"), TEXT("SolarForge.png"), TEXT("PhaseRift.png")};
		static const TCHAR* BorderFiles[] = {
			TEXT("gold.png"), TEXT("ice.png"), TEXT("purple crystal.png"), TEXT("robotic.png")};
		const bool bBanner = Category == 0;
		const int32 AssetIndex = Index - (bBanner ? 1 : 3); // Carbon uses the cooked profile artwork.
		if (Category != 0 && Category != 2) return nullptr;
		if (AssetIndex < 0 || AssetIndex >= (bBanner ? UE_ARRAY_COUNT(BannerFiles) : UE_ARRAY_COUNT(BorderFiles))) return nullptr;
		static TMap<FString, TSharedPtr<FSlateDynamicImageBrush>> Brushes;
		const FString Path = FPaths::ProjectContentDir() / TEXT("UI") /
			(bBanner ? TEXT("Banners") : TEXT("Avatar borders")) /
			(bBanner ? BannerFiles[AssetIndex] : BorderFiles[AssetIndex]);
		if (!Brushes.Contains(Path))
		{
			Brushes.Add(Path, MakeShared<FSlateDynamicImageBrush>(FName(*Path),
				!bBanner ? FVector2D(1254, 1254) : Index == 13 ? FVector2D(2170, 725) : FVector2D(2172, 724)));
		}
		return Brushes[Path].Get();
	}

	FLinearColor GetBannerTagColor(const int32 Index)
	{
		const int32 Collection = FlickCosmeticCatalog::GetCollection(1, Index);
		if (Collection != INDEX_NONE) return FMath::Lerp(FlickCosmeticCatalog::GetCollectionColor(Collection), FLinearColor::White, 0.3f);
		const FLinearColor Colors[] = {
			Brand, Cyan, Orange, FLinearColor(0.82f, 0.58f, 1.0f),
			FLinearColor(1.0f, 0.78f, 0.25f), Cyan, Paper, Orange,
			FLinearColor(0.5f, 0.95f, 0.72f), FLinearColor(0.82f, 0.58f, 1.0f), Brand, Paper};
		return Colors[FMath::Clamp(Index, 0, UE_ARRAY_COUNT(Colors) - 1)];
	}

	FSlateFontInfo GetBannerTagFont(const int32 Index, const int32 Size)
	{
		FSlateFontInfo Font = DisplayFont(Size, Index == 0 || Index == 2 || Index == 4 || Index == 9 || Index == 15);
		Font.LetterSpacing = 70;
		return Font;
	}

	FLinearColor GetBannerBackground(const int32 Index)
	{
		return Index == 2 ? FLinearColor(0.018f, 0.075f, 0.105f, 0.97f)
			: Index == 1 ? FLinearColor(0.045f, 0.065f, 0.04f, 0.97f)
			: FLinearColor::FromSRGBColor(FColor(14, 23, 25, 247));
	}
	TSharedRef<SWidget> IdentityTag(TAttribute<int32> Item, int32 Size)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			.HAlign(HAlign_Left).VAlign(VAlign_Center)
			[SNew(SHorizontalBox)
			 + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,Size*.55f,0)
			 [SNew(SBox).WidthOverride(Size*1.65f).HeightOverride(Size*1.65f)
			  [SNew(SFlickTagInsignia).Item(Item).Color_Lambda([Item]() { return GetBannerTagColor(Item.Get()); })]]
			 + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			 [SNew(STextBlock).Text_Lambda([Item]() { return FText::FromString(FlickCosmeticCatalog::GetItems(1)[Item.Get()]); })
			  .Font_Lambda([Item, Size]() { return GetBannerTagFont(Item.Get(),Size); })
			  .ShadowOffset(FVector2D(0,1)).ShadowColorAndOpacity(FLinearColor::Black)
			  .ColorAndOpacity_Lambda([Item]() { return GetBannerTagColor(Item.Get()); })]];
	}

	TSharedRef<SWidget> IdentityOverlay(TSharedRef<SWidget> Avatar, TAttribute<FText> Name,
		TAttribute<int32> TagIndex, bool bLarge)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot().Padding(bLarge ? FMargin(0) : FMargin(7,4))[SNew(SFlickNameShade)]
			+ SOverlay::Slot().Padding(bLarge ? FMargin(18,12,100,12) : FMargin(12,9))
			[SNew(SHorizontalBox)
			 + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,bLarge ? 16 : 10,0)
			 [Avatar]
			 + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			 [SNew(SVerticalBox)
			  + SVerticalBox::Slot().AutoHeight()
			  [SNew(STextBlock).Text(Name).ToolTipText(Name).Font(bLarge ? DisplayFont(26) : UiFont(15,true))
			   .ColorAndOpacity(Paper).ShadowOffset(FVector2D(1,1))
			   .ShadowColorAndOpacity(FLinearColor::Black).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]
			  + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,bLarge ? 6 : 3,0,0)
			  [SNew(SFlickAngularBorder).BackgroundColor(FLinearColor(.002f,.009f,.018f,.87f))
			   .CutSize(4).Padding(FMargin(6,2)).DrawNeutralOutline(false).AccentColor(FLinearColor::Transparent)
			   [IdentityTag(TagIndex,bLarge ? 15 : 10)]]]];
	}

	TSharedRef<SWidget> CarbonArt(TAttribute<int32> Item, float Cut)
	{
		return SNew(SFlickMenuArtwork).Artwork(EFlickMenuArtwork::ProfileIdentityBanner).CutSize(Cut)
			.Visibility_Lambda([Item]() { return Item.Get()==0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; });
	}

	// Explicit art bounds keep the brush's native size out of Slate's desired-size pass.
	TSharedRef<SWidget> FullBanner(TAttribute<int32> Item, float Width)
	{
		return SNew(SBox).WidthOverride(Width).HeightOverride(Width/3.f)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
			 [SNew(SBox).WidthOverride(Width).HeightOverride_Lambda([Item, Width]() -> FOptionalSize
			  {
				  const auto* Art = GetCosmeticImageBrush(0, Item.Get());
				  return Art ? Width * Art->GetImageSize().Y / Art->GetImageSize().X : Width/3.f;
			  })
			  [SNew(SOverlay)
			   + SOverlay::Slot()[SNew(SImage).Image_Lambda([Item]() { return GetCosmeticImageBrush(0,Item.Get()); })]
			   + SOverlay::Slot()[CarbonArt(Item,0)]]]];
	}

	TSharedRef<SWidget> AvatarFrame(TAttribute<int32> Item)
	{
		return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
			+ SOverlay::Slot()[SNew(SImage).Image_Lambda([Item]() { return GetCosmeticImageBrush(2,Item.Get()); })]
			+ SOverlay::Slot()[SNew(SFlickAvatarTrim).Item(Item)];
	}
}

TSharedRef<SWidget> SFlickGameLayer::BuildStartupOverlay()
{
	// The movie-player splash owns the startup logo. Once the frontend is ready,
	// only fade its dark backdrop so a second copy cannot linger over the menu.
	return SNew(SBorder)
		.BorderImage(WhiteBrush())
		.BorderBackgroundColor(FLinearColor(0.0f, 0.002f, 0.006f, 1.0f));
}

TSharedRef<SWidget> SFlickGameLayer::BuildDisplayPuckSelector()
{
	const auto Cycle = [this](int32 Direction) { if (auto* Sessions = GetDisplayedSessionSubsystem()) Sessions->CycleShowcaseArchetype(Direction); return FReply::Handled(); };
	return SNew(SBox).WidthOverride(280).HeightOverride(42)
		.RenderTransform_Lambda([this]() { return FSlateRenderTransform(FVector2D(0, IsDisplayedPartyActive() || bPartyTrayPreview ? -70.f : 0.f)); })
	[
			SNew(SFlickAngularBorder).HomeSurface(true).BackgroundColor(Panel).AccentColor(Cyan.CopyWithNewOpacity(.7f)).UseAccentForOutline(true).BorderWidth(.8f).CutSize(10).Padding(FMargin(12, 4))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(TEXT("DISPLAY PUCK"))).Font(UiFont(9, true)).ColorAndOpacity(Muted)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 0, 0)[SNew(STextBlock).Text(FText::FromString(TEXT("//"))).Font(UiFont(10)).ColorAndOpacity(Cyan)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[SNew(SButton).ButtonStyle(&TransparentButtonStyle).ContentPadding(FMargin(8, 0)).ToolTipText(FText::FromString(TEXT("Previous display puck")))
				.OnClicked_Lambda([Cycle]() { return Cycle(-1); })[SNew(STextBlock).Text(FText::FromString(TEXT("<"))).Font(UiFont(16, true)).ColorAndOpacity(Brand)]]
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[SNew(STextBlock).Text_Lambda([this]() { const auto* Sessions = GetDisplayedSessionSubsystem(); return FText::FromString(GetPieceArchetypeName(Sessions ? Sessions->GetShowcaseArchetype() : EFlickPieceArchetype::Standard)); }).Font(UiFont(10, true)).ColorAndOpacity(Paper)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)[SNew(SButton).ButtonStyle(&TransparentButtonStyle).ContentPadding(FMargin(8, 0)).ToolTipText(FText::FromString(TEXT("Next display puck")))
				.OnClicked_Lambda([Cycle]() { return Cycle(1); })[SNew(STextBlock).Text(FText::FromString(TEXT(">"))).Font(UiFont(16, true)).ColorAndOpacity(Brand)]]
		]
	];
}

TSharedRef<SWidget> SFlickGameLayer::BuildMainMenu()
{
	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility_Lambda([]() { return CVarFlickMainMenuBackdrop.GetValueOnGameThread() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.08f))
		]
		+ SOverlay::Slot()
		[
			SNew(SFlickInterfaceBackdrop)
			.Visibility_Lambda([]() { return CVarFlickMainMenuBackdrop.GetValueOnGameThread() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Opacity(0.9f)
		]
		+ SOverlay::Slot()
		[
			SAssignNew(MainMenuDiagonalPanel, SFlickDiagonalPanel)
			.Visibility_Lambda([this]() { return bLightingPreview ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.PanelColor(FlickHomeSurface::Midnight)
			.EdgeColor(FlickMainMenuStyle::Ice.CopyWithNewOpacity(0.68f))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(TAttribute<FMargin>::CreateLambda([]() { return FMargin(FlickMainMenuStyle::LeftPadding, 72.f + GetMainMenuVerticalInset(), 0, 0); }))
		[
			SNew(SDPIScaler).DPIScale_Lambda([]() { return GetMainMenuColumnScale(); })
			.Visibility_Lambda([this]() { return bLightingPreview ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(-5.0f, 7.0f, 0.0f, 0.0f)
			[
				SNew(SBox)
				.WidthOverride(400.0f)
				.HeightOverride(133.0f)
				[
					SNew(SScaleBox)
					.Stretch(EStretch::ScaleToFit)
					.StretchDirection(EStretchDirection::DownOnly)
					[
						SNew(SFlickLogoWidget)
						.VectorPath(TEXT("UI/FlickKnockoutWordmark.svg"))
						.TexturePath(TEXT("/Game/UI/FlickKnockoutWordmark.FlickKnockoutWordmark"))
						.DesiredSize(FVector2D(2048.0f, 683.0f))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[SNew(STextBlock).Text(FText::FromString(TEXT("Small move. Big consequences."))).Font(WordmarkTaglineFont(15)).ColorAndOpacity(Muted)
				.Visibility_Lambda([this]() { return GameMode.IsValid() && GameMode->GetFrontendScreen() == EFlickFrontendScreen::Profile ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })]
			]
		]

		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility_Lambda([this]()
			{
				// A joined party client has no local authority GameMode, but should
				// still retain the normal frontend rather than seeing only the arena.
				if (!GameMode.IsValid()) return EVisibility::Visible;
				if (GameMode->GetFrontendScreen() == EFlickFrontendScreen::MainMenu) return EVisibility::Visible;
				return EVisibility::Collapsed;
			})
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(TAttribute<FMargin>::CreateLambda([]() { return FMargin(FlickMainMenuStyle::LeftPadding, FlickMainMenuStyle::NavigationTop + GetMainMenuVerticalInset(), 0, 0); }))
		[
			SNew(SDPIScaler).DPIScale_Lambda([]() { return GetMainMenuColumnScale(); })
			[
			SNew(SBox)
			.WidthOverride(MainMenuStackMetrics::StackWidth)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 0.0f, 0.0f, MainMenuStackMetrics::Gap)
				[
					SNew(SBox).WidthOverride(MainMenuStackMetrics::GetRowWidth(0))
					[
						MakeMainMenuButton(TEXT("PLAY"), FOnClicked::CreateLambda([this]()
						{
							if (IsDisplayedPartyActive() && !IsLocalDisplayedPartyLeader()) return FReply::Handled();
							if (!GameMode.IsValid()) return FReply::Handled();
							SelectedPlayPlaylist = EFlickPlayPlaylist::None;
							SelectedTrainingActivity = EFlickTrainingActivity::None;
							if (GameMode.IsValid()) GameMode->OpenModeSelect();
							return FReply::Handled();
						}), true, false, MainMenuStackMetrics::GetRowHeight(0))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(MainMenuStackMetrics::GetRowLeft(1), 0.0f, 0.0f, MainMenuStackMetrics::Gap)
				[
					SNew(SBox)
					.WidthOverride(MainMenuStackMetrics::GetRowWidth(1))
					[
						MakeMainMenuButton(TEXT("LINEUPS"), FOnClicked::CreateLambda([this]()
						{
							if (GameMode.IsValid()) GameMode->OpenLoadout(); else RemotePartyScreen = EFlickFrontendScreen::Loadout;
							return FReply::Handled();
						}), false, false, MainMenuStackMetrics::GetRowHeight(1))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(MainMenuStackMetrics::GetRowLeft(2), 0.0f, 0.0f, MainMenuStackMetrics::Gap)
				[
					SNew(SBox).WidthOverride(MainMenuStackMetrics::GetRowWidth(2))
					[
						MakeMainMenuButton(TEXT("PROFILE"), FOnClicked::CreateLambda([this]()
						{
							SelectedProfileTab = EFlickProfileTab::Overview;
							if (GameMode.IsValid()) GameMode->OpenProfile(); else RemotePartyScreen = EFlickFrontendScreen::Profile;
							return FReply::Handled();
						}), false, false, MainMenuStackMetrics::GetRowHeight(2))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(MainMenuStackMetrics::GetRowLeft(3), 0.0f, 0.0f, MainMenuStackMetrics::Gap)
				[
					SNew(SBox).WidthOverride(MainMenuStackMetrics::GetRowWidth(3))
					[
						MakeMainMenuButton(TEXT("ITEM SHOP"), FOnClicked::CreateLambda([this]()
						{
							if (GameMode.IsValid()) GameMode->OpenItemShop(); else RemotePartyScreen = EFlickFrontendScreen::ItemShop;
							return FReply::Handled();
						}), false, false, MainMenuStackMetrics::GetRowHeight(3))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(MainMenuStackMetrics::GetRowLeft(4), 0.0f, 0.0f, MainMenuStackMetrics::Gap)
				[
					SNew(SBox).WidthOverride(MainMenuStackMetrics::GetRowWidth(4))
					[
						MakeMainMenuButton(TEXT("SETTINGS"), FOnClicked::CreateLambda([this]()
						{
							if (GameMode.IsValid()) GameMode->OpenSettings(); else RemotePartyScreen = EFlickFrontendScreen::Settings;
							return FReply::Handled();
						}), false, false, MainMenuStackMetrics::GetRowHeight(4))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(MainMenuStackMetrics::GetRowLeft(5), 0.0f, 0.0f, 0.0f)
				[
					SAssignNew(MainMenuQuitCard, SBox).WidthOverride(MainMenuStackMetrics::GetRowWidth(5))
					[
						MakeMainMenuButton(TEXT("QUIT"), FOnClicked::CreateLambda([this]()
						{
							if (GameMode.IsValid()) GameMode->QuitGame();
							return FReply::Handled();
						}), false, true, MainMenuStackMetrics::GetRowHeight(5))
					]
				]
				]
			]
			]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(TAttribute<FMargin>::CreateLambda([]() { return FMargin(0, 0, 0, FlickMainMenuStyle::SelectorBottom + GetMainMenuVerticalInset()); }))
		[SNew(SBox).Visibility_Lambda([this]() { return bLightingPreview ? EVisibility::Collapsed : EVisibility::Visible; })[BuildDisplayPuckSelector()]]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(TAttribute<FMargin>::CreateLambda([]() { return FMargin(52, 0, 0, 28.f + GetMainMenuVerticalInset()); }))
		[
			SNew(SDPIScaler).DPIScale_Lambda([]() { return GetMainMenuColumnScale(); })
			[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
			SAssignNew(MainMenuProfileCard, SBox).WidthOverride(410.0f).HeightOverride(82.0f)
			[
				SNew(SFlickMainMenuPanel).HomeSurface(true)
				.BackgroundColor_Lambda([this]() { return GetBannerBackground(SelectedBannerStyle); })
				.Premium(true)
				.ImageBrush_Lambda([this]() { return GetCosmeticImageBrush(0, SelectedBannerStyle); })
				.AccentColor_Lambda([this]() { return SelectedAvatarBorder == 1 ? Cyan : FlickMainMenuStyle::Lime; })
				.CutSize(10.0f).BorderWidth(1.15f).Padding(0)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[CarbonArt(TAttribute<int32>::CreateLambda([this]() { return SelectedBannerStyle; }),10)]
					+ SOverlay::Slot()[IdentityOverlay(BuildIdentityAvatar(62), TAttribute<FText>::CreateLambda([this]() {
						const auto* Sessions = GetDisplayedSessionSubsystem();
						return FText::FromString(Sessions ? Sessions->GetLocalDisplayName() : TEXT("LOCAL PLAYER"));
					}), TAttribute<int32>::CreateLambda([this]() { return SelectedBannerTag; }), false)]]
			]
			]
            + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)
            [SNew(SBox).WidthOverride(410).HeightOverride(44)
             [SNew(SFlickAngularBorder).HomeSurface(false).BackgroundColor(FLinearColor(.006f,.025f,.04f,.97f)).AccentColor(Cyan.CopyWithNewOpacity(.42f)).CutSize(8).Padding(FMargin(10,5))
              [SNew(SHorizontalBox)
               + SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0)
                [SNew(SBox).WidthOverride(46)[SNew(SFlickAngularBorder).HomeSurface(false).BackgroundColor(FLinearColor(.015f,.12f,.17f)).AccentColor(Cyan).CutSize(6).Padding(1)
                 [SNew(STextBlock).Text_Lambda([this]() { auto* C=PlayerController.IsValid()?PlayerController->GetGameInstance()->GetSubsystem<UFlickProgressionSubsystem>():nullptr;return FText::AsNumber(C?C->GetLevel().Number:1); }).Font(DisplayFont(22)).ColorAndOpacity(Paper).Justification(ETextJustify::Center)]]]
               + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(SVerticalBox)
                 + SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                  + SHorizontalBox::Slot().FillWidth(1)[SNew(STextBlock).Text(FText::FromString(TEXT("ACCOUNT LEVEL"))).Font(UiFont(9,true)).ColorAndOpacity(Cyan)]
                  + SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text_Lambda([this]() { auto* C=PlayerController.IsValid()?PlayerController->GetGameInstance()->GetSubsystem<UFlickProgressionSubsystem>():nullptr;const auto L=C?C->GetLevel():FlickProgression::FLevel();return FText::FromString(FString::Printf(TEXT("%s XP TO NEXT"),*FText::AsNumber(L.Required-L.Progress).ToString())); }).Font(UiFont(8)).ColorAndOpacity(Muted)]]
                 + SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)[SNew(SBox).HeightOverride(5)
                  [SNew(SProgressBar).Percent_Lambda([this]() { auto* C=PlayerController.IsValid()?PlayerController->GetGameInstance()->GetSubsystem<UFlickProgressionSubsystem>():nullptr;return C?C->GetLevel().Fraction():0.f; }).FillColorAndOpacity(Cyan).BorderPadding(FVector2D::ZeroVector)]]
                ]
              ]]]
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 44.0f)
		[
			SAssignNew(MainMenuPartyTray, SBox).HeightOverride(78.0f)
			.Visibility_Lambda([this]() { return IsDisplayedPartyActive() || bPartyTrayPreview ? EVisibility::Visible : EVisibility::Collapsed; })
			.RenderTransform_Lambda([this]()
			{
				const float Progress = FMath::Clamp(PartyTrayElapsed / 0.38f, 0.0f, 1.0f);
				const float Eased = 1.0f - FMath::Pow(1.0f - Progress, 3.0f);
				const FVector2D LocalFrameSize = MainMenuDiagonalPanel.IsValid()
					? MainMenuDiagonalPanel->GetCachedGeometry().GetLocalSize() : LayerLocalSize;
				return FSlateRenderTransform(FVector2D(
					GetMainMenuDiagonalBottomEdgeX(LocalFrameSize) + 12.0f,
					(1.0f - Eased) * 86.0f));
			})
			[
				SNew(SFlickMainMenuPanel).HomeSurface(true)
				.Premium(true)
				.BackgroundColor(FlickUITheme::Panel)
				.AccentColor(Brand)
				.CutSize(10.0f)
				.BorderWidth(1.15f)
				.Padding(FMargin(11.0f, 7.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBox).WidthOverride(22.0f).HeightOverride(2.0f)
							[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Brand)]
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(7.0f, 0.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("PARTY  //  %d MEMBERS"), bPartyTrayPreview ? 2 : GetDisplayedPartyMemberCount())); }).Font(UiFont(9, true)).ColorAndOpacity(Brand)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[BuildMainMenuPartyMember(0)]
						+ SHorizontalBox::Slot().AutoWidth().Padding(5.0f, 0.0f)[BuildMainMenuPartyMember(1)]
						+ SHorizontalBox::Slot().AutoWidth()[BuildMainMenuPartyMember(2)]
						+ SHorizontalBox::Slot().AutoWidth().Padding(5.0f, 0.0f)[BuildMainMenuPartyMember(3)]
						+ SHorizontalBox::Slot().AutoWidth()[BuildMainMenuPartyMember(4)]
						+ SHorizontalBox::Slot().AutoWidth().Padding(5.0f, 0.0f, 0.0f, 0.0f)[BuildMainMenuPartyMember(5)]
					]
				]
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, FlickMainMenuStyle::RightInset, 0.0f)
		[
			SNew(SBox).WidthOverride(FlickMainMenuStyle::RightColumnWidth)
			[BuildChallengePreview()]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
		.Padding(TAttribute<FMargin>::CreateLambda([]() { return FMargin(0, FlickMainMenuStyle::StatusTop + GetMainMenuVerticalInset(), FlickMainMenuStyle::RightInset, 0); }))
		[BuildHomeStatusPanel()]
			+ SOverlay::Slot()
			[
				SNew(SButton)
				.ButtonStyle(&TransparentButtonStyle)
				.ContentPadding(FMargin(0.0f))
				.Visibility_Lambda([this]() { return bSocialPanelOpen ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([this]()
				{
					bSocialPanelOpen = false;
					return FReply::Handled();
				})
				[
					SNew(SSpacer)
				]
			]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Fill)
		// The main-menu footer is 32 units tall; leave a small visual gap above it.
		.Padding(0.0f, 18.0f, 20.0f, 48.0f)
		[
			SNew(SBox)
			.WidthOverride(468.0f)
			.Visibility_Lambda([this]()
			{
				return bSocialPanelOpen ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				BuildSocialPanel()
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return bChallengesOpen ? EVisibility::Visible : EVisibility::Collapsed; })
			[BuildChallengesPanel()]
		]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildMainMenuFooter()
{
	return SNew(SBox)
		.HeightOverride(24.0f).RenderOpacity(.6f)
		.Clipping(EWidgetClipping::ClipToBounds)
		.Visibility_Lambda([this]()
		{
			return GetScreenVisibility(EFlickFrontendScreen::MainMenu) == EVisibility::Collapsed
				? EVisibility::Collapsed
				: EVisibility::HitTestInvisible;
		})
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FlickUITheme::Panel).Padding(0.0f)
			]
			+ SOverlay::Slot().VAlign(VAlign_Top)
			[
				SNew(SBox).HeightOverride(1.0f)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Cyan.CopyWithNewOpacity(0.42f))]
			]
			+ SOverlay::Slot().VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				.RenderTransform_Lambda([this]()
				{
					const float ViewportWidth = FMath::Max(LayerLocalSize.X, 1.0f);
					const double TravelDistance = static_cast<double>(ViewportWidth) + 1900.0;
					const float Offset = static_cast<float>(FMath::Fmod(FooterTickerElapsed * 55.0, TravelDistance));
					return FSlateRenderTransform(FVector2D(ViewportWidth - 120.0f - Offset, 0.0f));
				})
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("FLICK NETWORK  "))).Font(UiFont(8, true)).ColorAndOpacity(Muted)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("//"))).Font(UiFont(8, true)).ColorAndOpacity(Brand)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("  BUILD YOUR LINEUP. MASTER THE ANGLE. OWN THE TABLE.     "))).Font(UiFont(8, true)).ColorAndOpacity(Muted)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("//"))).Font(UiFont(8, true)).ColorAndOpacity(Brand)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("     COMPETITIVE SEASON PREVIEW COMING SOON     "))).Font(UiFont(8, true)).ColorAndOpacity(Muted)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("//"))).Font(UiFont(8, true)).ColorAndOpacity(Brand)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(TEXT("     FLICK NETWORK  //  BUILD YOUR LINEUP. MASTER THE ANGLE. OWN THE TABLE."))).Font(UiFont(8, true)).ColorAndOpacity(Muted)]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildIdentityAvatar(float Size, int32 BorderIndex)
{
	const auto Avatar = [this]() { auto* S = GetDisplayedSessionSubsystem(); return S ? S->GetLocalAvatarBrush() : nullptr; };
	const auto Puck = [this]() { const auto* S = GetDisplayedSessionSubsystem();
		return S ? S->GetShowcaseArchetype() : EFlickPieceArchetype::Standard; };
	const auto Border = TAttribute<int32>::CreateLambda([this,BorderIndex]() {
		return BorderIndex == INDEX_NONE ? SelectedAvatarBorder : BorderIndex;
	});
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
		[SNew(SOverlay)
		 + SOverlay::Slot().Padding(Size*.07f)
		 [SNew(SFlickPuckThumbnail).View(EFlickPuckThumbnailView::Locker).CutSize(Size*.05f)
		  .Visibility_Lambda([Avatar]() { return Avatar() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		  .Archetype_Lambda(Puck).Skin_Lambda([this,Puck]() { return SelectedPuckSkins[static_cast<int32>(Puck())]; })]
		 + SOverlay::Slot().Padding(Size*.08f)[SNew(SImage).Image_Lambda(Avatar)]
		 + SOverlay::Slot()[AvatarFrame(Border)]];
}

TSharedRef<SWidget> SFlickGameLayer::BuildProfileIdentityCard(const bool bExpanded)
{
	const auto Banner = TAttribute<int32>::CreateLambda([this]() { return SelectedBannerStyle; });
	const auto TagIndex = TAttribute<int32>::CreateLambda([this]() { return SelectedBannerTag; });
	const auto Name = [this]() { const auto* Sessions=GetDisplayedSessionSubsystem();
		return FText::FromString(Sessions ? Sessions->GetLocalDisplayName() : TEXT("LOCAL PLAYER")); };
	const auto Showcase = [this]() { const auto* Sessions = GetDisplayedSessionSubsystem();
		return Sessions ? Sessions->GetShowcaseArchetype() : EFlickPieceArchetype::Standard; };
	if (bExpanded)
	{
		return SNew(SFlickAngularBorder).HomeSurface(true).Tag(TEXT("ProfileIdentityCard")).RefinedSurface(true)
			.BackgroundColor(FlickProfileStyle::Surface).AccentColor(Cyan.CopyWithNewOpacity(.75f))
			.UseAccentForOutline(true).CutSize(16).Padding(1.5f)
			[SNew(SOverlay)
				+ SOverlay::Slot().VAlign(VAlign_Bottom)
				[SNew(SBox).HeightOverride(304)
					[SNew(SOverlay)
						+ SOverlay::Slot()[SNew(SFlickMenuArtwork).Tag(TEXT("ProfileShowcaseStage")).Artwork(EFlickMenuArtwork::ProfileShowcaseFloor).CutSize(14.5f).EdgeFade(FMargin(0,144,0,0))]
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,26)
						[SNew(SBox).WidthOverride(224).HeightOverride(44)[SNew(FlickProfileWidgets::SContactShadow)]]
						// Keep the full 4:3 cutout below the tag, even for the tall Toppler.
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)
						[SNew(SBox).WidthOverride(316).HeightOverride(237)
							[SNew(SFlickPuckThumbnail).Tag(TEXT("ProfileShowcase")).View(EFlickPuckThumbnailView::ProfileCutout).CutSize(14.5f)
							.Archetype_Lambda(Showcase).Skin_Lambda([this,Showcase]() { return SelectedPuckSkins[static_cast<int32>(Showcase())]; })]]]]
				+ SOverlay::Slot().Padding(22)
				[SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(SBox).HeightOverride(132)
						[SNew(SFlickMainMenuPanel).HomeSurface(true).Premium(true).CutSize(11).Padding(0)
							.BackgroundColor_Lambda([this]() { return GetBannerBackground(SelectedBannerStyle); })
							.ImageBrush_Lambda([this]() { return GetCosmeticImageBrush(0,SelectedBannerStyle); }).AccentColor(Cyan.CopyWithNewOpacity(.6f))
							[SNew(SOverlay)
								+ SOverlay::Slot()[CarbonArt(Banner,11)]
								+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(7)
								[BuildIdentityAvatar(116)]]]]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,14,0,6)
					[SNew(SBox).HeightOverride(40).VAlign(VAlign_Center)
						[SNew(STextBlock).Text_Lambda(Name).ToolTipText_Lambda(Name).Font(DisplayFont(29)).ColorAndOpacity(Paper)
							.ShadowOffset(FVector2D(1,1)).ShadowColorAndOpacity(FLinearColor::Black)
							.OverflowPolicy(ETextOverflowPolicy::Ellipsis)]]
					+ SVerticalBox::Slot().AutoHeight()
					[IdentityTag(TagIndex,12)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,19,0,0)
					[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Cyan.CopyWithNewOpacity(.24f))]]]];
	}
	// Keep the full illustration in frame and use the same foreground as Home.
	return SNew(SFlickAngularBorder).BackgroundColor(FLinearColor(.003f,.013f,.024f,.96f))
		.AccentColor(Cyan.CopyWithNewOpacity(.55f)).UseAccentForOutline(true).CutSize(14).Padding(16)
		[SNew(SOverlay)
		 + SOverlay::Slot()[FullBanner(Banner,540)]
		 + SOverlay::Slot()[IdentityOverlay(BuildIdentityAvatar(112),TAttribute<FText>::CreateLambda(Name),TagIndex,true)]];
}

TSharedRef<SWidget> SFlickGameLayer::BuildProfile()
{
	TSharedRef<SVerticalBox> LockerCategories = SNew(SVerticalBox);
	TSharedRef<SOverlay> LockerContents = SNew(SOverlay);
	for (int32 Category = 0; Category < FlickCosmeticCatalog::CategoryCount; ++Category)
	{
		const FString CategoryName = FlickCosmeticCatalog::GetCategoryName(Category);
		if (Category == 0 || Category == FlickCosmeticCatalog::PuckCategoryStart || Category == FlickCosmeticCatalog::TrailCategory)
		{
			if (Category != 0)
				LockerCategories->AddSlot().AutoHeight().Padding(12, 8, 12, 10)
				[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Hairline.CopyWithNewOpacity(.45f))]];
			LockerCategories->AddSlot().AutoHeight().Padding(12, 0, 0, 7)
			[SNew(STextBlock).Text(FText::FromString(Category == 0 ? TEXT("PLAYER IDENTITY  //")
				: Category == FlickCosmeticCatalog::TrailCategory ? TEXT("EFFECTS  //") : TEXT("PUCK APPEARANCES  //")))
				.Font(DisplayFont(10)).ColorAndOpacity(Cyan)];
		}
		const bool bLoading = Category == FlickCosmeticCatalog::LoadingScreenCategory;
		if (!bLoading)
			LockerCategories->AddSlot().AutoHeight().Padding(0, 0, 0, 1)[BuildLockerCategory(Category)];
		if (Category == 2)
			LockerCategories->AddSlot().AutoHeight().Padding(0, 0, 0, 1)[BuildLockerCategory(FlickCosmeticCatalog::LoadingScreenCategory)];

		TSharedRef<SGridPanel> Items = SNew(SGridPanel);
		const TArray<FString>& Names = FlickCosmeticCatalog::GetItems(Category);
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			if (bLoading || FlickCosmeticCatalog::IsPuckCategory(Category))
			{
				const int32 Across = bLoading ? 2 : 3;
				Items->AddSlot(Index % Across, Index / Across)
					.Padding(0, 0, Index % Across == Across - 1 ? 0.f : FlickLockerStyle::CardGap, FlickLockerStyle::CardGap)
					[BuildLockerShowcaseCard(Category, Index)];
				continue;
			}
			const bool bWide = Category == 0 || Category == 1;
			const int32 Columns = bWide ? 2 : 3;
			const float CardWidth = bWide ? 246.f : Category == 2 ? 154.f : 140.f;
			const float CardHeight = bWide ? 132.0f : Category == 2 ? 150.0f : 112.0f;
			TSharedRef<SWidget> Preview = SNew(SBox);
			if (Category == 0)
			{
				Preview = FullBanner(Index,CardWidth);
			}
			else if (Category == 1)
			{
				const FLinearColor Accent = GetBannerTagColor(Index);
				Preview = SNew(SBox).HeightOverride(94)
					[SNew(SFlickAngularBorder).BackgroundColor(FLinearColor(.003f,.009f,.018f) + Accent*.026f)
					 .AccentColor(Accent.CopyWithNewOpacity(.55f)).UseAccentForOutline(true).CutSize(8).Padding(10)
					 [SNew(SVerticalBox)
					  + SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
					  [SNew(SHorizontalBox)
					   + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(18,0,12,0)
					   [SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Accent.CopyWithNewOpacity(.35f))]]
					   + SHorizontalBox::Slot().AutoWidth()
					   [SNew(SBox).WidthOverride(32).HeightOverride(32)[SNew(SFlickTagInsignia).Item(Index).Color(Accent)]]
					   + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(12,0,18,0)
					   [SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Accent.CopyWithNewOpacity(.35f))]]]
					  + SVerticalBox::Slot().AutoHeight().Padding(0,5,0,2)
					  [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
					   [SNew(STextBlock).Text(FText::FromString(Names[Index])).Font(GetBannerTagFont(Index,15)).ColorAndOpacity(Accent)]]]];
			}
			else if (Category == 2)
			{
				Preview = BuildIdentityAvatar(108,Index);
			}
			else
			{
				Preview = SNew(SBox).HeightOverride(65.0f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SFlickCosmeticSwatch).Category(Category).Item(Index)
				];
			}
			TSharedRef<SButton> Button = SNew(SButton).ButtonStyle(&TransparentButtonStyle)
				.ToolTipText(FText::FromString(FlickCosmeticCatalog::GetDescription(Category, Index)))
				.ContentPadding(0.0f).Cursor(EMouseCursor::Hand)
				.Tag(FName(*FString::Printf(TEXT("LockerItem%d_%d"), Category, Index)))
				.OnHovered_Lambda([this, Category, Index]() {
					if (!FlickCosmeticCatalog::IsEffectCategory(Category)) return;
					HoverEffectCategory = Category;
					HoverEffect = Index;
					EffectHoverSeconds = 0.f;
				})
				.OnUnhovered_Lambda([this, Category, Index]() {
					if (HoverEffectCategory == Category && HoverEffect == Index) HoverEffect = INDEX_NONE;
				})
				.OnClicked_Lambda([this, Category, Index]() { EquipLockerItem(Category, Index); return FReply::Handled(); });
			const TWeakPtr<SButton> WeakButton = Button;
			Button->SetContent(
				SNew(SFlickAngularBorder).HomeSurface(true)
				.BackgroundColor_Lambda([this, Category, Index, WeakButton]()
				{
					const TSharedPtr<SButton> Pinned = WeakButton.Pin();
					const int32 Selected = GetSelectedCosmeticIndex(Category);
					return Selected == Index ? PanelRaised
						: Pinned.IsValid() && (Pinned->IsHovered() || Pinned->HasKeyboardFocus()) ? PanelRaised : Panel;
				})
				.AccentColor_Lambda([this, Category, Index, WeakButton]()
				{
					if (GetSelectedCosmeticIndex(Category) == Index) return Brand;
					const auto Pinned = WeakButton.Pin();
					return Category <= 2 && Pinned && (Pinned->IsHovered() || Pinned->HasKeyboardFocus()) ? Cyan : Hairline;
				})
				.CutSize(8.0f).BorderWidth(Category <= 2 ? 1.65f : 1.f).UseAccentForOutline(true).Padding(FMargin(10.0f, 8.0f))
				[
					SNew(SBox).WidthOverride(CardWidth).HeightOverride(CardHeight)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().FillHeight(1.0f).HAlign(bWide ? HAlign_Fill : HAlign_Center).VAlign(VAlign_Center)
						[Preview]
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Text(FText::FromString(Names[Index])).Font(UiFont(11, true))
							.ColorAndOpacity(Paper).AutoWrapText(true).Visibility(Category == 1 ? EVisibility::Collapsed : EVisibility::Visible)]
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Text_Lambda([this, Category, Index]()
						{
							const int32 Selected = GetSelectedCosmeticIndex(Category);
							return FText::FromString(Selected == Index ? TEXT("EQUIPPED") : TEXT("OWNED"));
						}).Font(UiFont(8, true)).ColorAndOpacity_Lambda([this,Category,Index]() {
							return Category > 2 || GetSelectedCosmeticIndex(Category) == Index ? Brand : Muted;
						})]
					]
				]);
			Items->AddSlot(Index % Columns, Index / Columns)
				.Padding(0.0f, 0.0f, 8.0f, 8.0f)[Button];
		}
		TSharedRef<SScrollBox> ItemScroller = SNew(SScrollBox) + SScrollBox::Slot()[Items];
		const int32 Columns = Category <= 1 || bLoading ? 2 : 3;
		const float RowStep = bLoading ? FlickLockerStyle::LoadingCardHeight + FlickLockerStyle::CardGap : Category <= 1 ? 156.0f : Category == 2 ? 174.0f
			: FlickCosmeticCatalog::IsPuckCategory(Category) ? FlickLockerStyle::CardHeight + FlickLockerStyle::CardGap : 136.0f;
		// Keep the original six finish cards at the top. Added sets remain reachable
		// and an equipped item below the initial two rows scrolls into view.
		ItemScroller->SetScrollOffset(bLoading || FlickCosmeticCatalog::IsPuckCategory(Category)
			? FMath::Max(0, GetSelectedCosmeticIndex(Category) / Columns - 1) * RowStep
			: (GetSelectedCosmeticIndex(Category) / Columns) * RowStep);
		LockerContents->AddSlot()
		[
			SNew(SBox).Visibility_Lambda([this, Category]() { return SelectedLockerCategory == Category ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[SNew(SBox).HeightOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Cyan.CopyWithNewOpacity(.35f))]]
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(CategoryName)).Font(DisplayFont(25)).ColorAndOpacity(Paper)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 5, 0, 18)
				[SNew(STextBlock).Text(FText::FromString(bLoading ? FString(TEXT("SHOWN WHEN JOINING ONLINE MATCHES  //  SELECT TO EQUIP"))
					: FString::Printf(TEXT("OWNED  %d / %d  //  SELECT AN ITEM TO EQUIP"), Names.Num(), Names.Num()))).Font(DisplayFont(10)).ColorAndOpacity(Muted)]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					ItemScroller
				]
			]
		];
	}

	return SNew(SOverlay)
        + SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]() { return SelectedProfileTab == EFlickProfileTab::Customization ? EVisibility::Visible : EVisibility::Collapsed; })[BuildLockerPage(LockerCategories, LockerContents)]]
        + SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]() { return SelectedProfileTab == EFlickProfileTab::Overview ? EVisibility::Visible : EVisibility::Collapsed; })[BuildProfileOverview()]]
        + SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]() { return SelectedProfileTab == EFlickProfileTab::SavedReplays ? EVisibility::Visible : EVisibility::Collapsed; })
          [MakeFlickSavedReplays(PlayerController.IsValid()?PlayerController->GetGameInstance():nullptr,FOnClicked::CreateLambda([this]() {SelectedProfileTab=EFlickProfileTab::Overview;return FReply::Handled();}))]]
        + SOverlay::Slot()[SNew(SBox).Visibility_Lambda([this]() { return SelectedProfileTab != EFlickProfileTab::Overview && SelectedProfileTab != EFlickProfileTab::Customization && SelectedProfileTab != EFlickProfileTab::SavedReplays ? EVisibility::Visible : EVisibility::Collapsed; })[BuildProfileDetailPages()]];
}

TSharedRef<SWidget> SFlickGameLayer::BuildMainMenuPartyMember(const int32 PartySlot)
{
	return SNew(SBox)
		.WidthOverride(132.0f)
		.HeightOverride(46.0f)
		.Visibility_Lambda([this, PartySlot]()
		{
			return (IsDisplayedPartyActive() && HasDisplayedPartyMember(PartySlot)) || (bPartyTrayPreview && PartySlot < 2)
				? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FLinearColor::Transparent)
			.Padding(0.0f)
			.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent& Event)
			{
				if (Event.GetEffectingButton() != EKeys::RightMouseButton) return FReply::Unhandled();
				bSocialPanelOpen = true;
				bShowingRecentPlayers = false;
				bShowingOnlineFriends = false;
				bSocialPartyExpanded = true;
				return FReply::Handled();
			})
			[
			SNew(SButton)
			.ButtonStyle(&TransparentButtonStyle)
			.ContentPadding(0.0f)
			.OnClicked_Lambda([this]()
			{
				bSocialPanelOpen = true;
				bShowingRecentPlayers = false;
				bShowingOnlineFriends = false;
				bSocialPartyExpanded = true;
				return FReply::Handled();
			})
			[
			SNew(SFlickMainMenuPanel).HomeSurface(true)
			.BackgroundColor(FlickUITheme::Panel)
			.AccentColor_Lambda([this, PartySlot]()
			{
				return (bPartyTrayPreview ? PartySlot == 0 : IsDisplayedPartyMemberLeader(PartySlot))
					? Brand
					: Cyan.CopyWithNewOpacity(0.5f);
			})
			.CutSize(8.0f)
			.BorderWidth(1.1f)
			.Padding(FMargin(8.0f, 5.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0.0f, 2.0f, 8.0f, 2.0f)
				[
					SNew(SBox).WidthOverride(3.0f)
					[
					SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor_Lambda([this, PartySlot]() { return (bPartyTrayPreview ? PartySlot == 0 : IsDisplayedPartyMemberLeader(PartySlot)) ? Brand : Cyan; })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 9.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(FString::Printf(TEXT("P%d"), PartySlot + 1)))
					.Font(UiFont(9, true)).ColorAndOpacity(Brand)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text_Lambda([this, PartySlot]()
						{
							if (bPartyTrayPreview) return FText::FromString(PartySlot == 0 ? TEXT("YOU") : TEXT("RIVAL PLAYER"));
							if (IsDisplayedPartyActive())
							{
								return FText::FromString(GetDisplayedPartyMemberName(PartySlot));
							}
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							return FText::FromString(Sessions ? Sessions->GetLocalDisplayName() : TEXT("LOCAL PLAYER"));
						})
						.Font(UiFont(9, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text_Lambda([this, PartySlot]()
						{
							return FText::FromString((bPartyTrayPreview ? PartySlot == 0 : IsDisplayedPartyMemberLeader(PartySlot)) ? TEXT("PARTY LEADER") : TEXT("IN PARTY"));
						})
						.Font(UiFont(7, true)).ColorAndOpacity(Cyan.CopyWithNewOpacity(0.82f))
					]
				]
			]
			]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildSocialPanel()
{
	auto MakeSocialTab = [this](const FString& Label, const int32 Tab) -> TSharedRef<SWidget>
	{
		return SNew(SBox).HeightOverride(42.0f)
			[
				SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
				.BackgroundColor_Lambda([this, Tab]()
				{
					const bool bSelected = Tab == 2 ? bShowingRecentPlayers
						: !bShowingRecentPlayers && bShowingOnlineFriends == (Tab == 1);
					return bSelected
						? FMath::Lerp(Ink, Brand, .065f)
						: Ink;
				})
				.AccentColor_Lambda([this, Tab]()
				{
					const bool bSelected = Tab == 2 ? bShowingRecentPlayers
						: !bShowingRecentPlayers && bShowingOnlineFriends == (Tab == 1);
					return bSelected ? Brand : Cyan.CopyWithNewOpacity(.4f);
				})
				.UseAccentForOutline(true)
				.CutSize(6.0f)
				.BorderWidth(1.15f)
				.Padding(FMargin(1.0f))
				[
					SNew(SButton)
					.ButtonStyle(&TransparentButtonStyle)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.Tag(FName(*FString::Printf(TEXT("SocialTab%d"), Tab)))
					.OnClicked_Lambda([this, Tab]()
					{
						bShowingRecentPlayers = Tab == 2;
						bShowingOnlineFriends = Tab == 1;
						bSocialInGameExpanded = true;
						bSocialOnlineExpanded = true;
						bSocialOfflineExpanded = Tab == 0;
						RebuildSocialPlayerList();
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text_Lambda([this, Label, Tab]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							int32 Count = 0;
							if (Sessions)
							{
								if (Tab == 2) Count = Sessions->GetRecentPlayers().Num();
								else if (Tab == 0) Count = Sessions->GetFriends().Num();
								else for (const FFlickSocialPlayerEntry& Friend : Sessions->GetFriends()) Count += Friend.bOnline ? 1 : 0;
							}
							return FText::FromString(FString::Printf(TEXT("%s  %d"), *Label, Count));
						})
						.Font(UiFont(11, true))
						.ColorAndOpacity_Lambda([this, Tab]()
						{
							const bool bSelected = Tab == 2 ? bShowingRecentPlayers
								: !bShowingRecentPlayers && bShowingOnlineFriends == (Tab == 1);
							return FSlateColor(bSelected ? Brand : Paper);
						})
					]
				]
			];
	};
	auto MakeQueueButton = [this](const int32 PlayersPerTeam) -> TSharedRef<SWidget>
	{
		return SNew(SBox)
			.HeightOverride(44.0f)
			.IsEnabled_Lambda([this, PlayersPerTeam]()
			{
				return GameMode.IsValid() && GameMode->CanQueuePartyForMatchmaking(PlayersPerTeam);
			})
			[
				SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
				.BackgroundColor(Panel)
				.AccentColor(Hairline)
				.UseAccentForOutline(true)
				.CutSize(7.0f)
				.BorderWidth(1.15f)
				.Padding(FMargin(1.0f))
				[
					SNew(SButton)
					.ButtonStyle(&TransparentButtonStyle)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.OnClicked_Lambda([this, PlayersPerTeam]()
					{
						if (GameMode.IsValid()) GameMode->QueuePartyForMatchmaking(PlayersPerTeam);
						return FReply::Handled();
					})
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
						[
							SNew(STextBlock).Text(FText::FromString(TEXT(">"))).Font(UiFont(9, true)).ColorAndOpacity(Paper)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("QUEUE %dV%d"), PlayersPerTeam, PlayersPerTeam)))
							.Font(UiFont(11, true))
							.ColorAndOpacity(Paper)
						]
					]
				]
			];
	};

	return SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).Tag(TEXT("SocialDrawer"))
		.BackgroundColor(Panel.CopyWithNewOpacity(.98f))
		.AccentColor(Cyan).UseAccentForOutline(true)
		.CutSize(18.0f)
		.BorderWidth(1.0f)
		.Padding(FMargin(24.0f, 24.0f, 24.0f, 20.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(43.0f).HeightOverride(43.0f)
						[SNew(SFlickMainMenuIcon).Icon(EFlickMainMenuIcon::Social).Color(Cyan)]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0.0f, 3.0f, 15.0f, 3.0f)
					[
						SNew(SBox).WidthOverride(1.0f)
						[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Hairline.CopyWithNewOpacity(0.72f))]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)
						[SNew(STextBlock).Text(FText::FromString(TEXT("FLICK NETWORK  //"))).Font(UiFont(8, true)).ColorAndOpacity(Cyan)]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("SOCIAL")))
						.Font(DisplayFont(30)).ColorAndOpacity(Paper)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
								const FString Service = Sessions ? Sessions->GetOnlineServiceName().ToUpper() : TEXT("LOCAL");
							const FString PlayerName = Sessions ? Sessions->GetLocalDisplayName().ToUpper() : TEXT("LOCAL PLAYER");
							return FText::FromString(FString::Printf(TEXT("%s  //  %s"), *PlayerName, *Service));
							})
							.Font(UiFont(8, true)).ColorAndOpacity(Cyan).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(44.0f).HeightOverride(44.0f)
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel)
						.AccentColor(Hairline)
						.UseAccentForOutline(true)
						.CutSize(7.0f)
						.BorderWidth(1.0f)
						.Padding(FMargin(1.0f))
						[
							SNew(SButton)
							.ButtonStyle(&TransparentButtonStyle)
							.ContentPadding(FMargin(0.0f))
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							.OnClicked_Lambda([this]()
							{
								bSocialPanelOpen = false;
								return FReply::Handled();
							})
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("X"))).Font(UiFont(16, true)).ColorAndOpacity(Paper)
							]
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 2.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 3.0f, 0.0f)
				[
					MakeSocialTab(TEXT("ALL"), 0)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(3.0f, 0.0f)
				[
					MakeSocialTab(TEXT("ONLINE"), 1)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(3.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeSocialTab(TEXT("RECENT"), 2)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 6.0f)
			[
				SNew(SBox).HeightOverride(31.0f)
				.Visibility_Lambda([this]() { return bShowingRecentPlayers ? EVisibility::Collapsed : EVisibility::Visible; })
				[
					SNew(SButton)
					.ButtonStyle(&TransparentButtonStyle)
					.ContentPadding(0.0f)
					.OnClicked_Lambda([this]()
					{
						bSocialPartyExpanded = !bSocialPartyExpanded;
						return FReply::Handled();
					})
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel)
						.AccentColor(Hairline)
						.UseAccentForOutline(true).CutSize(3.0f).BorderWidth(0.75f).Padding(FMargin(9.0f, 4.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
							[
								SNew(STextBlock)
								.Text_Lambda([this]() { return FText::FromString(bSocialPartyExpanded ? TEXT("v") : TEXT(">")); })
								.Font(UiFont(8, true)).ColorAndOpacity(Brand)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text_Lambda([this]()
								{
									const int32 Members = IsDisplayedPartyActive() ? GetDisplayedPartyMemberCount() : 1;
									return FText::FromString(FString::Printf(TEXT("PARTY  (%d)"), Members));
								})
								.Font(UiFont(8, true)).ColorAndOpacity(Paper)
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)[SNew(SSpacer)]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("MAIN MENU"))).Font(UiFont(8, true)).ColorAndOpacity(Muted)
							]
						]
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[BuildPartyMemberRow(0)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[BuildPartyMemberRow(1)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[BuildPartyMemberRow(2)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[BuildPartyMemberRow(3)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[BuildPartyMemberRow(4)]
			+ SVerticalBox::Slot().AutoHeight()[BuildPartyMemberRow(5)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 13.0f, 0.0f, 5.0f)
			[
				SNew(SBox).HeightOverride(29.0f)
				[
					SNew(SButton)
					.ButtonStyle(&TransparentButtonStyle)
					.ContentPadding(0.0f)
					.OnClicked_Lambda([this]()
					{
						if (bShowingRecentPlayers)
						{
							bSocialRecentExpanded = !bSocialRecentExpanded;
						}
						else
						{
							bSocialFriendsExpanded = !bSocialFriendsExpanded;
						}
						return FReply::Handled();
					})
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel)
						.AccentColor(Hairline)
						.UseAccentForOutline(true).CutSize(3.0f).BorderWidth(0.7f).Padding(FMargin(10.0f, 4.0f))
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
								if (bShowingRecentPlayers)
								{
									const int32 Count = Sessions ? Sessions->GetRecentPlayers().Num() : 0;
									return FText::FromString(FString::Printf(
										TEXT("%s  RECENT PLAYERS  (%d)"),
										bSocialRecentExpanded ? TEXT("v") : TEXT(">"), Count));
								}
								int32 OnlineCount = 0;
								if (Sessions)
								{
									for (const FFlickSocialPlayerEntry& Friend : Sessions->GetFriends())
									{
										OnlineCount += Friend.bOnline ? 1 : 0;
									}
								}
								return FText::FromString(FString::Printf(
									TEXT("%s  PLATFORM FRIENDS  //  %d ONLINE"),
									bSocialFriendsExpanded ? TEXT("v") : TEXT(">"), OnlineCount));
							})
							.Font(UiFont(8, true)).ColorAndOpacity(Paper)
						]
					]
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SScrollBox)
				.ScrollBarAlwaysVisible(false)
				+ SScrollBox::Slot()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 5.0f, 0.0f)
					[
						SNew(SBox).HeightOverride(154.0f)
						.Visibility_Lambda([this]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							bool bEmpty = !Sessions;
							if (Sessions)
							{
								bEmpty = bShowingRecentPlayers ? Sessions->GetRecentPlayers().IsEmpty() : Sessions->GetFriends().IsEmpty();
								if (bShowingOnlineFriends && !bShowingRecentPlayers)
								{
									bEmpty = !Sessions->GetFriends().ContainsByPredicate([](const FFlickSocialPlayerEntry& Friend) { return Friend.bOnline; });
								}
							}
							const bool bExpanded = bShowingRecentPlayers ? bSocialRecentExpanded : bSocialFriendsExpanded;
							return bEmpty && bExpanded ? EVisibility::Visible : EVisibility::Collapsed;
						})
						[
							SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
							.BackgroundColor(Panel)
							.AccentColor(Hairline.CopyWithNewOpacity(0.42f))
							.CutSize(10.0f).BorderWidth(0.8f).Padding(FMargin(20.0f, 14.0f))
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
								[SNew(SBox).WidthOverride(30).HeightOverride(30)[SNew(SFlickMainMenuIcon).Icon(EFlickMainMenuIcon::Social).Color(Cyan.CopyWithNewOpacity(.65f))]]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
								[SNew(STextBlock).Text(FText::FromString(TEXT("FIND YOUR NEXT RIVALRY"))).Font(DisplayFont(17)).ColorAndOpacity(Paper)]
								+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
								[SNew(STextBlock)
								.Text_Lambda([this]()
								{
								return FText::FromString(bShowingRecentPlayers
									? TEXT("NO RECENT PLAYERS  //  PLAY ONLINE TO BUILD YOUR LIST")
									: bShowingOnlineFriends
										? TEXT("NO STEAM FRIENDS ARE CURRENTLY ONLINE")
										: TEXT("NO PLATFORM FRIENDS FOUND  //  TRY REFRESH"));
								})
								.Font(UiFont(9)).ColorAndOpacity(Muted).AutoWrapText(true).Justification(ETextJustify::Center)]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SAssignNew(SocialPlayerList, SVerticalBox)
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
				[
					SNew(SBox).HeightOverride(1.0f)
					[
						SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Hairline.CopyWithNewOpacity(0.82f))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(SButton)
					.Visibility(EVisibility::Collapsed)
					.ButtonStyle(&TransparentButtonStyle)
					.HAlign(HAlign_Center).VAlign(VAlign_Center)
					.OnClicked_Lambda([this]()
					{
						if (GameMode.IsValid()) GameMode->ToggleRankedQueue();
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							return FText::FromString(GameMode.IsValid() && GameMode->IsRankedQueueSelected()
								? TEXT("QUEUE TYPE  /  RANKED") : TEXT("QUEUE TYPE  /  CASUAL"));
						})
						.Font(UiFont(10, true))
						.ColorAndOpacity_Lambda([this]()
						{
							return FSlateColor(GameMode.IsValid() && GameMode->IsRankedQueueSelected() ? Orange : Cyan);
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(SHorizontalBox)
					.Visibility(EVisibility::Collapsed)
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 5.0f, 0.0f)
					[
						MakeQueueButton(2)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(5.0f, 0.0f, 0.0f, 0.0f)
					[
						MakeQueueButton(3)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
						return FText::FromString(Sessions ? Sessions->GetStatusMessage() : TEXT("STEAM SOCIAL UNAVAILABLE"));
					})
					.Font(UiFont(8, true)).ColorAndOpacity(Muted).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 5.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(140.0f).HeightOverride(44.0f)
						[
							SocialAction(TEXT("REFRESH"), FOnClicked::CreateLambda([this]()
							{
								if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem()) Sessions->RefreshFriends();
								return FReply::Handled();
							}), &TransparentButtonStyle)
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(5.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SBox)
						.Visibility_Lambda([this]() { return IsDisplayedPartyActive() && !IsLocalDisplayedPartyLeader() ? EVisibility::Visible : EVisibility::Collapsed; })
						[
							SocialAction(TEXT("LEAVE PARTY"), FOnClicked::CreateLambda([this]()
							{
								if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem()) Sessions->LeaveParty();
								return FReply::Handled();
							}), &TransparentButtonStyle, Orange)
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(5.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SBox)
						.Visibility_Lambda([this]() { return IsDisplayedPartyActive() && IsLocalDisplayedPartyLeader() ? EVisibility::Visible : EVisibility::Collapsed; })
						[
							SocialAction(TEXT("DISBAND"), FOnClicked::CreateLambda([this]()
							{
								if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem()) Sessions->DisbandParty();
								return FReply::Handled();
							}), &TransparentButtonStyle, Orange)
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildPartyMemberRow(const int32 PartySlot)
{
	return SNew(SBox).HeightOverride(48.0f)
		.Visibility_Lambda([this, PartySlot]()
		{
			if (bShowingRecentPlayers || !bSocialPartyExpanded)
			{
				return EVisibility::Collapsed;
			}
			if (IsDisplayedPartyActive())
			{
				return HasDisplayedPartyMember(PartySlot) ? EVisibility::Visible : EVisibility::Collapsed;
			}
			return EVisibility::Collapsed;
		})
		[
			SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
			.BackgroundColor(Panel)
			.AccentColor(Hairline)
			.CutSize(5.0f)
			.BorderWidth(0.9f)
			.Padding(FMargin(9.0f, 4.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(14.0f).HeightOverride(14.0f)
					[
						SNew(SFlickRoundPip)
						.Color_Lambda([this, PartySlot]()
						{
							const bool bOccupied = IsDisplayedPartyActive()
								? HasDisplayedPartyMember(PartySlot) : PartySlot == 0;
							return bOccupied ? Brand : Muted;
						})
						.Filled_Lambda([this, PartySlot]()
						{
							return IsDisplayedPartyActive()
								? HasDisplayedPartyMember(PartySlot) : PartySlot == 0;
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(44.0f).HeightOverride(36.0f)
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel)
						.AccentColor(Hairline)
						.CutSize(6.0f)
						.BorderWidth(1.0f)
						.Padding(FMargin(1.0f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("%02d"), PartySlot + 1)))
							.Font(UiFont(10, true))
							.Justification(ETextJustify::Center)
							.ColorAndOpacity(Brand)
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Text_Lambda([this, PartySlot]()
							{
								if (IsDisplayedPartyActive())
								{
									return FText::FromString(GetDisplayedPartyMemberName(PartySlot));
								}
								if (PartySlot == 0)
								{
									const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
									return FText::FromString(Sessions ? Sessions->GetLocalDisplayName() : TEXT("LOCAL PLAYER"));
								}
								return FText::FromString(TEXT("OPEN PARTY SLOT"));
							}).Font(UiFont(11, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("*")))
							.Font(UiFont(10, true))
							.ColorAndOpacity(Orange)
							.Visibility_Lambda([this, PartySlot]()
							{
								return IsDisplayedPartyMemberLeader(PartySlot) || (!IsDisplayedPartyActive() && PartySlot == 0)
									? EVisibility::Visible : EVisibility::Collapsed;
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text_Lambda([this, PartySlot]()
						{
							return FText::FromString(IsDisplayedPartyMemberLeader(PartySlot) || (!IsDisplayedPartyActive() && PartySlot == 0)
								? TEXT("PARTY LEADER") : HasDisplayedPartyMember(PartySlot) ? TEXT("IN PARTY") : TEXT("INVITE A FRIEND"));
						}).Font(UiFont(8, true)).ColorAndOpacity(Muted)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SButton).ButtonStyle(&CompactMenuButtonStyle)
					.Visibility_Lambda([this, PartySlot]()
					{
						return IsLocalDisplayedPartyLeader() && HasDisplayedPartyMember(PartySlot)
							&& !IsDisplayedPartyMemberLeader(PartySlot)
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.OnClicked_Lambda([this, PartySlot]()
					{
						if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem())
						{
							Sessions->PromotePartyMember(GetDisplayedPartyMemberUserId(PartySlot));
						}
						return FReply::Handled();
					})
					[SNew(STextBlock).Text(FText::FromString(TEXT("PROMOTE"))).Font(UiFont(8, true)).ColorAndOpacity(Brand)]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SButton).ButtonStyle(&DangerButtonStyle)
					.Visibility_Lambda([this, PartySlot]()
					{
						return IsLocalDisplayedPartyLeader() && HasDisplayedPartyMember(PartySlot)
							&& !GetDisplayedPartyMemberUserId(PartySlot).IsEmpty()
							&& !IsDisplayedPartyMemberLeader(PartySlot)
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.OnClicked_Lambda([this, PartySlot]()
					{
						if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem())
						{
							Sessions->RemovePartyMember(GetDisplayedPartyMemberUserId(PartySlot));
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("REMOVE"))).Font(UiFont(8, true)).ColorAndOpacity(Orange)
					]
				]
			]
		];
}

void SFlickGameLayer::RebuildSocialPlayerList()
{
	if (!SocialPlayerList.IsValid())
	{
		return;
	}
	SocialPlayerList->ClearChildren();
	const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
	CachedSocialFriendCount = Sessions ? Sessions->GetFriends().Num() : 0;
	CachedSocialRecentCount = Sessions ? Sessions->GetRecentPlayers().Num() : 0;
	for (int32 FriendIndex = 0; !bShowingRecentPlayers && FriendIndex < CachedSocialFriendCount; ++FriendIndex)
	{
		if (bShowingOnlineFriends && !Sessions->GetFriends()[FriendIndex].bOnline) continue;
		SocialPlayerList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 5.0f, 4.0f)
		[
			BuildSocialFriendRow(FriendIndex)
		];
	}
	for (int32 RecentIndex = 0; bShowingRecentPlayers && RecentIndex < CachedSocialRecentCount; ++RecentIndex)
	{
		SocialPlayerList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 5.0f, 4.0f)
		[
			BuildRecentPlayerRow(RecentIndex)
		];
	}
}

TSharedRef<SWidget> SFlickGameLayer::BuildSocialFriendRow(const int32 FriendIndex)
{
	return SNew(SVerticalBox)
		.Visibility_Lambda([this, FriendIndex]()
		{
			const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
			if (bShowingRecentPlayers || !bSocialFriendsExpanded || !Sessions
				|| !Sessions->GetFriends().IsValidIndex(FriendIndex))
			{
				return EVisibility::Collapsed;
			}
			return !bShowingOnlineFriends || Sessions->GetFriends()[FriendIndex].bOnline
				? EVisibility::Visible : EVisibility::Collapsed;
		})
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(23.0f)
			.Visibility_Lambda([this, FriendIndex]()
			{
				const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
				if (!Sessions || !Sessions->GetFriends().IsValidIndex(FriendIndex)) return EVisibility::Collapsed;
				const FFlickSocialPlayerEntry& Friend = Sessions->GetFriends()[FriendIndex];
				const int32 Group = Friend.bPlayingFlick ? 0 : Friend.bOnline ? 1 : 2;
				if (FriendIndex == 0) return EVisibility::Visible;
				const FFlickSocialPlayerEntry& Previous = Sessions->GetFriends()[FriendIndex - 1];
				const int32 PreviousGroup = Previous.bPlayingFlick ? 0 : Previous.bOnline ? 1 : 2;
				return Group != PreviousGroup ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
				SNew(SButton)
				.ButtonStyle(&TransparentButtonStyle)
				.ContentPadding(0.0f)
				.OnClicked_Lambda([this, FriendIndex]()
				{
					const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
					if (!Sessions || !Sessions->GetFriends().IsValidIndex(FriendIndex)) return FReply::Handled();
					const FFlickSocialPlayerEntry& Friend = Sessions->GetFriends()[FriendIndex];
					if (Friend.bPlayingFlick) bSocialInGameExpanded = !bSocialInGameExpanded;
					else if (Friend.bOnline) bSocialOnlineExpanded = !bSocialOnlineExpanded;
					else bSocialOfflineExpanded = !bSocialOfflineExpanded;
					return FReply::Handled();
				})
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush())
					.BorderBackgroundColor(PanelRaised)
					.Padding(FMargin(9.0f, 3.0f))
					[
						SNew(STextBlock)
						.Text_Lambda([this, FriendIndex]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							if (!Sessions || !Sessions->GetFriends().IsValidIndex(FriendIndex)) return FText::GetEmpty();
							const FFlickSocialPlayerEntry& Friend = Sessions->GetFriends()[FriendIndex];
							const bool bPlaying = Friend.bPlayingFlick;
							const bool bOnline = Friend.bOnline;
							const bool bExpanded = bPlaying ? bSocialInGameExpanded : bOnline ? bSocialOnlineExpanded : bSocialOfflineExpanded;
							int32 Count = 0;
							for (const FFlickSocialPlayerEntry& Candidate : Sessions->GetFriends())
							{
								Count += bPlaying
									? (Candidate.bPlayingFlick ? 1 : 0)
									: bOnline
										? (Candidate.bOnline && !Candidate.bPlayingFlick ? 1 : 0)
										: (!Candidate.bOnline ? 1 : 0);
							}
							const TCHAR* Label = bPlaying ? TEXT("IN-GAME") : bOnline ? TEXT("ONLINE") : TEXT("OFFLINE");
							return FText::FromString(FString::Printf(
								TEXT("%s  %s  (%d)"), bExpanded ? TEXT("v") : TEXT(">"), Label, Count));
						})
						.Font(UiFont(8, true)).ColorAndOpacity(Paper)
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(56.0f)
			.Visibility_Lambda([this, FriendIndex]()
			{
				const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
				if (!Sessions || !Sessions->GetFriends().IsValidIndex(FriendIndex)) return EVisibility::Collapsed;
				const FFlickSocialPlayerEntry& Friend = Sessions->GetFriends()[FriendIndex];
				const bool bExpanded = Friend.bPlayingFlick
					? bSocialInGameExpanded
					: Friend.bOnline ? bSocialOnlineExpanded : bSocialOfflineExpanded;
				return bExpanded ? EVisibility::Visible : EVisibility::Collapsed;
			})
			[
			SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
			.BackgroundColor_Lambda([this, FriendIndex]()
			{
				const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
				return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetFriends()[FriendIndex].bPlayingFlick
					? FMath::Lerp(Ink, Cyan, .018f) : Ink;
			})
			.AccentColor_Lambda([this, FriendIndex]()
			{
				const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
				if (!Sessions || !Sessions->GetFriends().IsValidIndex(FriendIndex)) return Hairline;
				const FFlickSocialPlayerEntry& Friend = Sessions->GetFriends()[FriendIndex];
				return Friend.bPlayingFlick
					? Brand
					: Friend.bOnline ? Cyan.CopyWithNewOpacity(.45f) : Hairline.CopyWithNewOpacity(0.46f);
			})
			.UseAccentForOutline(true)
			.CutSize(6.0f)
			.BorderWidth(0.9f)
			.Padding(FMargin(9.0f, 6.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(38.0f).HeightOverride(38.0f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
							.BackgroundColor(Panel)
							.AccentColor(Hairline)
							.CutSize(5.0f).BorderWidth(0.8f).Padding(FMargin(3.0f))
							[
								SNew(SOverlay)
								+ SOverlay::Slot()
								[
									SNew(SImage)
									.Image_Lambda([this, FriendIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) ? Sessions->GetAvatarBrush(Sessions->GetFriends()[FriendIndex].UserId) : nullptr; })
									.Visibility_Lambda([this, FriendIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetAvatarBrush(Sessions->GetFriends()[FriendIndex].UserId) ? EVisibility::Visible : EVisibility::Collapsed; })
								]
								+ SOverlay::Slot().Padding(4.0f)
								[
									SNew(SFlickMainMenuIcon).Icon(EFlickMainMenuIcon::Social).Color(Muted)
									.Visibility_Lambda([this, FriendIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetAvatarBrush(Sessions->GetFriends()[FriendIndex].UserId) ? EVisibility::Collapsed : EVisibility::Visible; })
								]
							]
						]
						+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, -2.0f, -2.0f)
						[
							SNew(SBox).WidthOverride(11.0f).HeightOverride(11.0f)
							[
								SNew(SFlickRoundPip)
								.Color_Lambda([this, FriendIndex]()
								{
									const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
									return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetFriends()[FriendIndex].bOnline
										? Brand : Muted;
								})
								.Filled_Lambda([this, FriendIndex]()
								{
									const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
									return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetFriends()[FriendIndex].bOnline;
								})
							]
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text_Lambda([this, FriendIndex]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							return FText::FromString(Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) ? Sessions->GetFriends()[FriendIndex].DisplayName : FString());
						}).Font(UiFont(11, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text_Lambda([this, FriendIndex]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							return FText::FromString(Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) ? Sessions->GetFriends()[FriendIndex].Status : FString());
						}).Font(UiFont(8, true)).ColorAndOpacity(Muted)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(84.0f).HeightOverride(34.0f)
					.Visibility_Lambda([this, FriendIndex]()
					{
						const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
						return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetFriends()[FriendIndex].bOnline
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.IsEnabled_Lambda([this, FriendIndex]()
					{
						const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
						const bool bPartyHasRoom = !GameMode.IsValid() || !GameMode->IsPartySession() || GameMode->GetPartyMemberCount() < FlickMaximumPartyMembers;
						return Sessions && Sessions->GetFriends().IsValidIndex(FriendIndex) && Sessions->GetFriends()[FriendIndex].bOnline && bPartyHasRoom;
					})
					[
						SocialAction(TEXT("INVITE"), FOnClicked::CreateLambda([this, FriendIndex]()
						{
							if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem()) Sessions->InviteFriendToParty(FriendIndex);
							return FReply::Handled();
						}), &TransparentButtonStyle, Brand, true)
					]
				]
			]
		]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildRecentPlayerRow(const int32 RecentIndex)
{
	return SNew(SBox).HeightOverride(56.0f)
		.Visibility_Lambda([this, RecentIndex]()
		{
			const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
			return bShowingRecentPlayers && bSocialRecentExpanded && Sessions && Sessions->GetRecentPlayers().IsValidIndex(RecentIndex)
				? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
			.BackgroundColor(Panel)
			.AccentColor(Hairline.CopyWithNewOpacity(0.62f))
			.UseAccentForOutline(true)
			.CutSize(6.0f)
			.BorderWidth(0.9f)
			.Padding(FMargin(9.0f, 6.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(38.0f).HeightOverride(38.0f)
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel)
						.AccentColor(Hairline.CopyWithNewOpacity(0.7f))
						.CutSize(5.0f).BorderWidth(0.8f).Padding(FMargin(3.0f))
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SImage)
								.Image_Lambda([this, RecentIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetRecentPlayers().IsValidIndex(RecentIndex) ? Sessions->GetAvatarBrush(Sessions->GetRecentPlayers()[RecentIndex].UserId) : nullptr; })
								.Visibility_Lambda([this, RecentIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetRecentPlayers().IsValidIndex(RecentIndex) && Sessions->GetAvatarBrush(Sessions->GetRecentPlayers()[RecentIndex].UserId) ? EVisibility::Visible : EVisibility::Collapsed; })
							]
							+ SOverlay::Slot().Padding(4.0f)
							[
								SNew(SFlickMainMenuIcon).Icon(EFlickMainMenuIcon::Social).Color(Muted)
								.Visibility_Lambda([this, RecentIndex]() { UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem(); return Sessions && Sessions->GetRecentPlayers().IsValidIndex(RecentIndex) && Sessions->GetAvatarBrush(Sessions->GetRecentPlayers()[RecentIndex].UserId) ? EVisibility::Collapsed : EVisibility::Visible; })
							]
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text_Lambda([this, RecentIndex]()
						{
							const UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem();
							return FText::FromString(Sessions && Sessions->GetRecentPlayers().IsValidIndex(RecentIndex) ? Sessions->GetRecentPlayers()[RecentIndex].DisplayName : FString());
						}).Font(UiFont(11, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("RECENTLY MET IN FLICK"))).Font(UiFont(8, true)).ColorAndOpacity(Muted)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(84.0f).HeightOverride(34.0f)
					.IsEnabled_Lambda([this]() { return !GameMode.IsValid() || !GameMode->IsPartySession() || GameMode->GetPartyMemberCount() < FlickMaximumPartyMembers; })
					[
						SocialAction(TEXT("INVITE"), FOnClicked::CreateLambda([this, RecentIndex]()
						{
							if (UFlickSessionSubsystem* Sessions = GetDisplayedSessionSubsystem()) Sessions->InviteRecentPlayerToParty(RecentIndex);
							return FReply::Handled();
						}), &TransparentButtonStyle, Brand, true)
					]
				]
			]
		];
}
