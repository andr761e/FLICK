#include "UI/FlickGameLayerPrivate.h"
#include "Audio/FlickAudioDirector.h"
#include "UI/FlickCosmeticWidgets.h"
#include "UI/FlickLockerWidgets.h"
#include "UI/FlickLoadingScreen.h"

FReply SFlickGameLayer::OpenLoadingPreview()
{
	if (SelectedLockerCategory != FlickCosmeticCatalog::LoadingScreenCategory) return FReply::Handled();
	const auto Close = SNew(SButton).ButtonStyle(&TransparentButtonStyle).ContentPadding(0)
		.HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
		.OnClicked(this, &SFlickGameLayer::CloseLoadingPreview)
		[FlickLoadingScreen::Make(SelectedLoadingScreen, FText::FromString(TEXT("JOINING MATCH")),
			FText::FromString(TEXT("Preview only. Click anywhere or press Esc to return to your locker.")))];
	LoadingPreviewHost->SetContent(Close);
	LoadingPreviewHost->SetVisibility(EVisibility::Visible);
	return FReply::Handled().SetUserFocus(Close, EFocusCause::SetDirectly);
}

FReply SFlickGameLayer::CloseLoadingPreview()
{
	LoadingPreviewHost->SetVisibility(EVisibility::Collapsed);
	LoadingPreviewHost->SetContent(SNullWidget::NullWidget);
	return FReply::Handled().SetUserFocus(LoadingPreviewButton.ToSharedRef(), EFocusCause::SetDirectly);
}

void SFlickGameLayer::EquipCollection()
{
	if (!FlickCosmeticCatalog::IsPuckCategory(SelectedLockerCategory)) return;
	const int32 Finish = GetSelectedCosmeticIndex(SelectedLockerCategory);
	const double Now = FPlatformTime::Seconds();
	if (!SelectedPuckSkins.ContainsByPredicate([Finish](int32 Skin) { return Skin != Finish; }))
	{
		ShowMenuNotice(TEXT("ALL NINE PUCKS ALREADY USE THIS FINISH"));
		return;
	}
	if (Finish != PendingCollection || Now > CollectionConfirmUntil)
	{
		PendingCollection = Finish;
		CollectionConfirmUntil = Now + 4.;
		return;
	}
	PendingCollection = INDEX_NONE;
	const FString Name = FlickCosmeticCatalog::GetItems(SelectedLockerCategory)[Finish];
	for (int32 Category = FlickCosmeticCatalog::PuckCategoryStart; Category < FlickCosmeticCatalog::TrailCategory; ++Category)
	{
		const auto& Items = FlickCosmeticCatalog::GetItems(Category);
		if (!Items.IsValidIndex(Finish) || Items[Finish] != Name)
		{
			ShowMenuNotice(TEXT("This finish is unavailable for some pucks."));
			return;
		}
	}
	for (int32 Slot = 0; Slot < SelectedPuckSkins.Num(); ++Slot)
	{
		SelectedPuckSkins[Slot] = Finish;
		GConfig->SetInt(TEXT("FLICK.ProfileCosmetics"), *FlickCosmeticCatalog::GetConfigKey(FlickCosmeticCatalog::PuckCategoryStart + Slot), Finish, GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
	if (PlayerController.IsValid()) PlayerController->SubmitLocalPuckSkins();
	if (PlayerController.IsValid()) AFlickAudioDirector::Menu(PlayerController->GetWorld(), EFlickMenuCue::Equip);
	ShowMenuNotice(Name + TEXT("   /   COLLECTION EQUIPPED"));
}

void SFlickGameLayer::EquipLockerItem(const int32 Category, const int32 Index)
{
	if (Category < 0 || Category >= FlickCosmeticCatalog::CategoryCount || !FlickCosmeticCatalog::GetItems(Category).IsValidIndex(Index)) return;
	const bool bChanged = GetSelectedCosmeticIndex(Category) != Index;
	PendingCollection = INDEX_NONE;
	if (Category == 0) SelectedBannerStyle = Index;
	else if (Category == 1) SelectedBannerTag = Index;
	else if (Category == 2) SelectedAvatarBorder = Index;
	else if (Category == FlickCosmeticCatalog::LoadingScreenCategory) SelectedLoadingScreen = Index;
	else if (FlickCosmeticCatalog::IsPuckCategory(Category)) SelectedPuckSkins[Category - FlickCosmeticCatalog::PuckCategoryStart] = Index;
	else if (FlickCosmeticCatalog::IsEffectCategory(Category)) SelectedPuckEffects[Category - FlickCosmeticCatalog::TrailCategory] = Index;
	GConfig->SetInt(TEXT("FLICK.ProfileCosmetics"), *FlickCosmeticCatalog::GetConfigKey(Category), Index, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	if (FlickCosmeticCatalog::IsPuckCategory(Category) && PlayerController.IsValid()) PlayerController->SubmitLocalPuckSkins();
	if (FlickCosmeticCatalog::IsEffectCategory(Category) && PlayerController.IsValid()) PlayerController->SubmitLocalPuckEffects();
	if (PlayerController.IsValid())
		AFlickAudioDirector::Menu(PlayerController->GetWorld(), bChanged ? EFlickMenuCue::Equip : EFlickMenuCue::Select);
	if (GameMode.IsValid() && SelectedProfileTab == EFlickProfileTab::Customization) GameMode->SetLockerPreview(Category);
}

TSharedRef<SWidget> SFlickGameLayer::BuildLockerCategory(const int32 Category)
{
	const auto Selected = [this, Category]() { return SelectedLockerCategory == Category; };
	const FString Label = Category == FlickCosmeticCatalog::TrailCategory ? TEXT("TRAILS")
		: Category == FlickCosmeticCatalog::SpawnCategory ? TEXT("SPAWN")
		: Category == FlickCosmeticCatalog::KnockoutCategory ? TEXT("KNOCKOUT") : FlickCosmeticCatalog::GetCategoryName(Category);
	TSharedRef<SButton> Button = SNew(SButton).Tag(FName(*FString::Printf(TEXT("LockerCategory%d"), Category)))
		.ButtonStyle(&TransparentButtonStyle).ContentPadding(0).Cursor(EMouseCursor::Hand)
		.OnClicked_Lambda([this, Category]() {
			PendingCollection = INDEX_NONE;
			SelectedLockerCategory = Category;
			if (GameMode.IsValid() && SelectedProfileTab == EFlickProfileTab::Customization) GameMode->SetLockerPreview(Category);
			return FReply::Handled();
		});
	const TWeakPtr<SButton> Weak = Button;
	Button->SetContent(SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).CutSize(7).Padding(FMargin(12, 4)).UseAccentForOutline(true)
		.DrawNeutralOutline(false).BorderWidth(.7f)
		.BackgroundColor_Lambda([Selected, Weak]() {
			const auto Pinned = Weak.Pin();
			return Selected() ? Brand : Pinned.IsValid() && (Pinned->IsHovered() || Pinned->HasKeyboardFocus()) ? PanelRaised : FLinearColor::Transparent;
		})
		.AccentColor_Lambda([Selected]() { return Selected() ? Brand : FLinearColor::Transparent; })
		[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
			[SNew(FlickLockerWidgets::SCategoryGlyph).Category(Category).Color_Lambda([Selected]() { return Selected() ? Ink : Muted; })]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			[SNew(STextBlock).Text(FText::FromString(Label)).Font(DisplayFont(11)).ColorAndOpacity_Lambda([Selected]() { return Selected() ? Ink : Paper; })]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[SNew(STextBlock).Text(FText::FromString(TEXT("\u203A"))).Font(UiFont(16)).ColorAndOpacity(Cyan)
				.Visibility_Lambda([Selected]() { return Selected() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })]]);
	return SNew(SBox).HeightOverride(FlickLockerStyle::CategoryHeight)[Button];
}

TSharedRef<SWidget> SFlickGameLayer::BuildLockerShowcaseCard(const int32 Category, const int32 Index)
{
	const auto Equipped = [this, Category, Index]() { return GetSelectedCosmeticIndex(Category) == Index; };
	TSharedRef<SButton> Button = SNew(SButton).Tag(FName(*FString::Printf(TEXT("LockerItem%d_%d"), Category, Index)))
		.ButtonStyle(&TransparentButtonStyle).ContentPadding(0).Cursor(EMouseCursor::Hand)
		.ToolTipText(FText::FromString(FlickCosmeticCatalog::GetDescription(Category, Index)))
		.OnClicked_Lambda([this, Category, Index]() { EquipLockerItem(Category, Index); return FReply::Handled(); });
	const TWeakPtr<SButton> Weak = Button;
	const auto Active = [Equipped, Weak]() { const auto Pinned = Weak.Pin(); return Equipped() || (Pinned.IsValid() && (Pinned->IsHovered() || Pinned->HasKeyboardFocus())); };
	const bool bLoading = Category == FlickCosmeticCatalog::LoadingScreenCategory;
	TSharedRef<SWidget> Art = bLoading ? FlickLoadingScreen::CardImage(Index)
		: StaticCastSharedRef<SWidget>(SNew(SFlickPuckThumbnail).View(EFlickPuckThumbnailView::Locker)
			.CutSize(8.5f).EdgeFade(FMargin(14,34,14,52))
			.Archetype(FlickCosmeticCatalog::GetPuckArchetype(Category)).Skin(Index));
	static const FSlateRoundedBoxBrush CheckBackground(Brand, 10.f);
	Button->SetContent(SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).CutSize(10).Padding(1.5f).UseAccentForOutline(true)
		.BackgroundColor(Panel).AccentColor_Lambda([Active]() { return Active() ? Brand : Cyan.CopyWithNewOpacity(.45f); })
		[SNew(SOverlay)
			+ SOverlay::Slot()[Art]
			+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(14, 10)
			[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[SNew(STextBlock).Text(FText::FromString(FlickCosmeticCatalog::GetItems(Category)[Index])).Font(DisplayFont(12)).ColorAndOpacity(Paper)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
				[SNew(STextBlock).Text_Lambda([Equipped]() { return FText::FromString(Equipped() ? TEXT("EQUIPPED") : TEXT("OWNED")); })
					.Font(DisplayFont(9)).ColorAndOpacity_Lambda([Equipped]() { return Equipped() ? Brand : Muted; })]]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(10)
			[SNew(SBox).WidthOverride(22).HeightOverride(22).Visibility_Lambda([Equipped]() { return Equipped() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[SNew(SBorder).BorderImage(&CheckBackground).Padding(0).VAlign(VAlign_Center)
					[SNew(STextBlock).Text(FText::FromString(TEXT("\u2713"))).Font(UiFont(12, true)).ColorAndOpacity(Ink).Justification(ETextJustify::Center)]]]
			+ SOverlay::Slot()[SNew(FlickPlaylistWidgets::SSelectionEdge).Active_Lambda(Active)]]);
	return SNew(SBox).WidthOverride(bLoading ? FlickLockerStyle::LoadingCardWidth : FlickLockerStyle::CardWidth)
		.HeightOverride(bLoading ? FlickLockerStyle::LoadingCardHeight : FlickLockerStyle::CardHeight)[Button];
}

TSharedRef<SWidget> SFlickGameLayer::BuildLockerPage(const TSharedRef<SWidget>& Categories, const TSharedRef<SWidget>& Contents)
{
	const auto IsPuck = [this]() { return GameMode.IsValid() && FlickCosmeticCatalog::IsPuckCategory(SelectedLockerCategory); };
	const auto Rotate = [this](float Degrees) { if (GameMode.IsValid()) GameMode->RotateLockerPreview(Degrees); };
	TSharedRef<SButton> Back = SNew(SButton).Tag(TEXT("LockerBack")).ButtonStyle(&TransparentButtonStyle).ContentPadding(0)
		.OnClicked_Lambda([this]() {
			SelectedProfileTab = EFlickProfileTab::Overview;
			if (GameMode.IsValid()) GameMode->SetLockerPreview(INDEX_NONE);
			return FReply::Handled();
		});
	Back->SetContent(FlickPlaylistWidgets::BackContent(TWeakPtr<SButton>(Back)));
	const auto Finish = [this, IsPuck]() { return IsPuck() ? GetSelectedCosmeticIndex(SelectedLockerCategory) : 0; };
	const auto Strip = SNew(SHorizontalBox);
	for (int32 Category = FlickCosmeticCatalog::PuckCategoryStart; Category < FlickCosmeticCatalog::TrailCategory; ++Category)
	{
		Strip->AddSlot().AutoWidth().Padding(2,0)
		[SNew(SBox).WidthOverride(52).HeightOverride(52)
			[SNew(SButton).ButtonStyle(&TransparentButtonStyle).ContentPadding(0)
				.ToolTipText(FText::FromString(FlickCosmeticCatalog::GetCategoryName(Category)))
				.OnClicked_Lambda([this, Category]()
				{
					PendingCollection = INDEX_NONE;
					SelectedLockerCategory = Category;
					return FReply::Handled();
				})
				[SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SFlickPuckThumbnail).View(EFlickPuckThumbnailView::Locker)
						.Archetype(FlickCosmeticCatalog::GetPuckArchetype(Category)).Skin_Lambda(Finish)]
					+ SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(3)
						[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor_Lambda([this,Category,Finish]()
						{ return GetSelectedCosmeticIndex(Category) == Finish() ? Cyan : Hairline; })]]
				]]];
	}
	LoadingPreviewHost = SNew(SBox).Visibility(EVisibility::Collapsed);
	auto Page = SNew(SOverlay)
		+ SOverlay::Slot()[SNew(FlickLockerWidgets::SReadabilityShade)]
		+ SOverlay::Slot()
		[
		SNew(SBox).Padding(FMargin(44, 18, 44, 26))
			.Visibility_Lambda([this]() { return LoadingPreviewHost->GetVisibility().IsVisible() ? EVisibility::Collapsed : EVisibility::Visible; })
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[FrontendBrandHeader(TEXT("PROFILE  //  CUSTOMIZE"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 20)
		[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 2, 20, 0)
			[SNew(SBox).WidthOverride(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Cyan)]]
			+ SHorizontalBox::Slot().FillWidth(1)
			[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("YOUR LOCKER"))).Font(DisplayFont(36)).ColorAndOpacity(Paper)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
				[SNew(STextBlock).Text(FText::FromString(TEXT("Make every puck and every moment yours."))).Font(UiFont(13)).ColorAndOpacity(Muted)]]]
		+ SVerticalBox::Slot().FillHeight(1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 28, 0)
			[SNew(SBox).WidthOverride(FlickLockerStyle::RailWidth)
				[SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).BackgroundColor(Panel.CopyWithNewOpacity(.92f)).AccentColor(Cyan.CopyWithNewOpacity(.48f))
					.UseAccentForOutline(true).CutSize(14).Padding(FMargin(10, 14))[SNew(SScrollBox) + SScrollBox::Slot()[Categories]]]]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(FlickLockerStyle::ContentsWidth)[Contents]]
			+ SHorizontalBox::Slot().FillWidth(1).Padding(16, 0, 0, 0)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SFlickPreviewDrag).Tag(TEXT("LockerPreviewDrag")).OnRotate(FOnFloatValueChanged::CreateLambda(Rotate))
					.OnZoom_Lambda([this](float Steps) { if (GameMode.IsValid()) GameMode->ZoomLockerPreview(Steps); })
					.Visibility_Lambda([IsPuck]() { return IsPuck() ? EVisibility::Visible : EVisibility::Collapsed; })]
				+ SOverlay::Slot().Padding(10,0,10,76)
				[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
					.Visibility_Lambda([this]() { return SelectedLockerCategory < FlickCosmeticCatalog::PuckCategoryStart ? EVisibility::Visible : EVisibility::Collapsed; })
					[SNew(SBox).WidthOverride(572).HeightOverride(212)[BuildProfileIdentityCard(false)]]]
				+ SOverlay::Slot().VAlign(VAlign_Center).Padding(12,0,12,74)
				[SAssignNew(LoadingPreviewButton,SButton).Tag(TEXT("LoadingScreenPreview"))
					.ButtonStyle(&TransparentButtonStyle).ContentPadding(0).Cursor(EMouseCursor::Hand)
					.Visibility_Lambda([this]() { return SelectedLockerCategory == FlickCosmeticCatalog::LoadingScreenCategory ? EVisibility::Visible : EVisibility::Collapsed; })
					.OnClicked(this,&SFlickGameLayer::OpenLoadingPreview)
					[SNew(SFlickAngularBorder).HomeSurface(true).CutSize(12).Padding(10)
						.BackgroundColor(Panel).UseAccentForOutline(true).AccentColor(Cyan)
						[SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[SNew(SBox).HeightOverride(292)[FlickLoadingScreen::Thumbnail(TAttribute<int32>::CreateLambda([this]() { return SelectedLoadingScreen; }))]]
							+ SVerticalBox::Slot().AutoHeight().Padding(0,10,0,2).HAlign(HAlign_Center)
							[SNew(STextBlock).Text(FText::FromString(TEXT("PREVIEW FULL SCREEN"))).Font(DisplayFont(13)).ColorAndOpacity(Cyan)]]]]
				// Keep the equipped name readable over bright arena markings and effect bursts.
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 47)
				[SNew(SBox).WidthOverride(364).HeightOverride(96)
					.Visibility_Lambda([this]() { return SelectedLockerCategory < FlickCosmeticCatalog::PuckCategoryStart
						|| FlickCosmeticCatalog::IsEffectCategory(SelectedLockerCategory)
						? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Panel.CopyWithNewOpacity(.82f)).AccentColor(FLinearColor::Transparent)
						.DrawNeutralOutline(false).CutSize(9)]]
				+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(0, 0, 0, 8)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(SBox).HeightOverride(20).VAlign(VAlign_Center)
						[SNew(STextBlock).Tag(TEXT("LockerPreviewCategoryName")).Text_Lambda([this]() {
							return FText::FromString(FlickCosmeticCatalog::GetCategoryName(SelectedLockerCategory));
						}).Font(DisplayFont(10)).ColorAndOpacity(Cyan).Justification(ETextJustify::Center)]]
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(SBox).HeightOverride(36)
					[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[SNew(STextBlock).Tag(TEXT("LockerPreviewName")).Text_Lambda([this]() {
						const int32 Item = PreviewEffect != INDEX_NONE && LastLockerPreviewCategory == SelectedLockerCategory
							? PreviewEffect : GetSelectedCosmeticIndex(SelectedLockerCategory);
						return FText::FromString(FlickCosmeticCatalog::GetItems(SelectedLockerCategory)[Item]);
					}).Font(DisplayFont(22)).ColorAndOpacity(Paper).AutoWrapText(false).Justification(ETextJustify::Center)]]]
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(SBox).HeightOverride(28).VAlign(VAlign_Top).Padding(0, 4, 0, 0)
						[SNew(STextBlock).Text_Lambda([this]() {
							return FText::FromString(PreviewEffect != INDEX_NONE && LastLockerPreviewCategory == SelectedLockerCategory
								&& PreviewEffect != GetSelectedCosmeticIndex(SelectedLockerCategory) ? TEXT("PREVIEW  /  CLICK TO EQUIP") : TEXT("EQUIPPED"));
						}).Font(DisplayFont(10)).ColorAndOpacity(Brand).Justification(ETextJustify::Center)]]
					+ SVerticalBox::Slot().AutoHeight()
					[SNew(SBox).HeightOverride(44).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox).Visibility_Lambda([IsPuck]() { return IsPuck() ? EVisibility::Visible : EVisibility::Hidden; })
						+ SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Tag(TEXT("LockerRotatePrevious")).ButtonStyle(&TransparentButtonStyle).ContentPadding(10).OnClicked_Lambda([Rotate]() { Rotate(-20); return FReply::Handled(); })
							[SNew(STextBlock).Text(FText::FromString(TEXT("<"))).Font(UiFont(16)).ColorAndOpacity(Paper)]]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).BackgroundColor(Panel.CopyWithNewOpacity(.7f)).AccentColor(FLinearColor::Transparent).DrawNeutralOutline(false).CutSize(9).Padding(FMargin(12, 6))
							[SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
								[SNew(FlickLockerWidgets::SCategoryGlyph).Category(FlickCosmeticCatalog::CategoryCount).Color(Muted)]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[SNew(STextBlock).Text(FText::FromString(TEXT("DRAG TO ROTATE  /  SCROLL TO ZOOM"))).Font(DisplayFont(9)).ColorAndOpacity(Muted)]]]
						+ SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Tag(TEXT("LockerRotateNext")).ButtonStyle(&TransparentButtonStyle).ContentPadding(10).OnClicked_Lambda([Rotate]() { Rotate(20); return FReply::Handled(); })
							[SNew(STextBlock).Text(FText::FromString(TEXT(">"))).Font(UiFont(16)).ColorAndOpacity(Paper)]]
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[SNew(STextBlock).Text(FText::FromString(TEXT("AUTOMATIC PREVIEW"))).Font(DisplayFont(9)).ColorAndOpacity(Muted)
						.Visibility_Lambda([this]() { return FlickCosmeticCatalog::IsEffectCategory(SelectedLockerCategory)
							? EVisibility::HitTestInvisible : EVisibility::Collapsed; })]]]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			SNew(SBox).HeightOverride(54)
			[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(226)[Back]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(18,0)
				[SNew(SBox).Visibility_Lambda([IsPuck]() { return IsPuck() ? EVisibility::Visible : EVisibility::Collapsed; })[Strip]]
				+ SHorizontalBox::Slot().AutoWidth()
				[SNew(SButton).ButtonStyle(&CompactPrimaryButtonStyle).VAlign(VAlign_Center).ContentPadding(FMargin(12,4)).Visibility_Lambda([IsPuck]() { return IsPuck() ? EVisibility::Visible : EVisibility::Collapsed; })
					.ToolTipText(FText::FromString(TEXT("Preview this finish across all nine types. Cyan marks equipped pieces. Confirm to replace every finish.")))
					.OnClicked_Lambda([this]() { EquipCollection(); return FReply::Handled(); })
					[SNew(STextBlock).Font(DisplayFont(12)).ColorAndOpacity(Paper).Text_Lambda([this,Finish]()
					{
						const int32 Index = Finish();
						if (PendingCollection == Index && CollectionConfirmUntil >= FPlatformTime::Seconds()) return FText::FromString(TEXT("CONFIRM REPLACE ALL"));
						int32 Count = 0;
						for (const int32 Skin : SelectedPuckSkins) Count += Skin == Index;
						return FText::FromString(FString::Printf(TEXT("EQUIP SET   /   %d OF %d"), Count, SelectedPuckSkins.Num()));
					})]]
				+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)
				[SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true).CutSize(10).UseAccentForOutline(true).AccentColor(Cyan.CopyWithNewOpacity(.42f)).BackgroundColor(Panel.CopyWithNewOpacity(.8f)).Padding(FMargin(22, 12))
					[SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 20, 0)[SNew(STextBlock).Text(FText::FromString(TEXT("|"))).Font(DisplayFont(14)).ColorAndOpacity(Brand)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(TEXT("SELECT TO EQUIP  //  SAVES AUTOMATICALLY"))).Font(DisplayFont(10)).ColorAndOpacity(Muted)]]]
			]
		]
		]
	]
	+ SOverlay::Slot()[LoadingPreviewHost.ToSharedRef()];
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickLoadingPreview"))) OpenLoadingPreview();
#endif
	return Page;
}
