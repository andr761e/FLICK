// HUD, scoreboard, tutorial, pause/results and state
#include "UI/FlickGameLayerPrivate.h"
#include "Debug/FlickPhysicsDiagnosticsComponent.h"
#include "Game/FlickPracticeComponent.h"

namespace FlickScoreboardLayout
{
	constexpr float Score = 94.0f;
	constexpr float Knockouts = 112.0f;
	constexpr float Shots = 82.0f;
	constexpr float FinalStat = 116.0f;
	constexpr float Ping = 92.0f;
}

TSharedRef<SWidget> SFlickGameLayer::BuildMatchHud()
{
	const auto Roster = [this](EFlickTeam Team)
	{
		return SNew(SBox).MaxDesiredWidth(290)
			[SNew(STextBlock).Font(UiFont(12,true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Text_Lambda([this,Team]()
				{
					const auto* State = GetScoreboardGameState();
					if (!State || !State->bPuckArrivalActive) return FText::GetEmpty();
					FString Names;
					for (int32 Slot = 0; Slot < State->PlayersPerTeam; ++Slot)
					{
						if (Slot) Names += TEXT("   /   ");
						Names += GetScoreboardPlayerName(Team,Slot).ToString().Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(" ")).Left(20);
					}
					return FText::FromString(Names);
				})];
	};
	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24, 130, 0, 0)[BuildTeamPingFeed()]
		// Follow replicated arrival time so opening presentation never delays input.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,105)
		[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("NoBrush"))).Padding(0).Visibility_Lambda([this]()
		{
			const auto* State = GetScoreboardGameState();
			return State && State->bPuckArrivalActive && !(GameMode.IsValid() && GameMode->IsTrainingMode())
				? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		}).ColorAndOpacity_Lambda([this]()
		{
			const auto* State = GetScoreboardGameState();
			const float T = State ? State->GetPuckArrivalProgress() : 0.f;
			return FLinearColor::White.CopyWithNewOpacity(FMath::SmoothStep(0.f,.14f,T) * (1.f - FMath::SmoothStep(.74f,1.f,T)));
		})
		[SNew(SFlickAngularBorder).HomeSurface(true).BackgroundColor(Panel).AccentColor(Cyan).CutSize(12).Padding(FMargin(26,10))
			[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,20,0)[Roster(EFlickTeam::Player1)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(DisplayFont(18)).ColorAndOpacity(GetTeamAccent(EFlickTeam::Player1))
					.Text_Lambda([this]() { const auto* S = GetScoreboardGameState(); return FText::FromString(FString::Printf(TEXT("BLUE   %d"), S ? S->Player1RoundsWon : 0)); })]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20,0)[SNew(STextBlock).Font(UiFont(11,true)).ColorAndOpacity(Paper)
					.Text_Lambda([this]() { const auto* S = GetScoreboardGameState(); return FText::FromString(S && S->ActiveMatchVariant == EFlickMatchVariant::Bob ? TEXT("BOB") : FString::Printf(TEXT("FIRST TO %d"), S ? S->RoundsToWin : 1)); })]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Font(DisplayFont(18)).ColorAndOpacity(GetTeamAccent(EFlickTeam::Player2))
					.Text_Lambda([this]() { const auto* S = GetScoreboardGameState(); return FText::FromString(FString::Printf(TEXT("%d   ORANGE"), S ? S->Player2RoundsWon : 0)); })]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20,0,0,0)[Roster(EFlickTeam::Player2)]
			]]]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24, 0, 0, 100)
		[
			SNew(SBox).WidthOverride(480)
			.Visibility_Lambda([]() { return UFlickPhysicsDiagnosticsComponent::IsEnabled() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(0.003f, .012f, .018f, .95f)).Padding(14)
				[
					SNew(STextBlock).Font(UiFont(11)).ColorAndOpacity(Paper).AutoWrapText(true)
					.Text_Lambda([this]()
					{
						const auto* Diagnostics = PlayerController.IsValid() ? PlayerController->FindComponentByClass<UFlickPhysicsDiagnosticsComponent>() : nullptr;
						return FText::FromString(Diagnostics ? Diagnostics->GetSummary() : FString());
					})
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.0f, 16.0f, 0.0f, 0.0f)[BuildTrainingToolsPanel()]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.0f, 132.0f, 0.0f, 0.0f)[BuildTutorialOverlay()]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24, 132, 0, 0)[BuildPracticeOverlay()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 14.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[BuildTeamPlate(EFlickTeam::Player1)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.0f, 0.0f)[BuildMatchStatusPlate()]
			+ SHorizontalBox::Slot().AutoWidth()[BuildTeamPlate(EFlickTeam::Player2)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.0f, 0.0f, 0.0f, 36.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				BuildPowerMeter()
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				BuildControlHintPanel(false)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 24.0f, 36.0f)[BuildControlHintPanel(true)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 36.0f)[BuildCameraOrbitHint()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 36.0f)[BuildPrivateSpectatorCard()]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.0f, 86.0f, 18.0f, 0.0f)[BuildEventFeed()];
}

TSharedRef<SWidget> SFlickGameLayer::BuildMatchStatusPlate()
{
	return SNew(SBox)
		.WidthOverride(286.0f)
		.HeightOverride(58.0f)
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(FLinearColor(0.002f, 0.009f, 0.015f, 0.94f))
			.AccentColor(Hairline)
			.CutSize(7.0f)
			.BorderWidth(1.0f)
			.Padding(FMargin(10.0f, 3.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 2.0f)
				[
					SNew(SScaleBox)
					.Stretch(EStretch::ScaleToFit)
					.StretchDirection(EStretchDirection::DownOnly)
					.HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text_Lambda([this]() { return GetMatchStatusText(); })
						.Font(DisplayFont(16))
						.ColorAndOpacity_Lambda([this]() { return GetMatchStatusColor(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Visibility_Lambda([this]() { return GetNextTurnVisibility(); })
					.Text_Lambda([this]() { return GetNextTurnText(); })
					.Font(UiFont(8, true))
					.ColorAndOpacity_Lambda([this]() { return GetNextTurnColor(); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						const AFlickGameState* State = GetScoreboardGameState();
						if (!State) return FText::GetEmpty();
						if (GameMode.IsValid() && GameMode->IsTrainingMode())
						{
							if (GameMode->IsPracticeMode()) return FText::FromString(GameMode->GetPractice()->IsComplete()
								? TEXT("PRACTICE COMPLETE") : FString::Printf(TEXT("CHALLENGE %d / 5"), GameMode->GetPractice()->GetChallengeNumber()));
							if (GameMode->IsTutorialMode())
							{
								return FText::FromString(GameMode->IsTutorialComplete()
									? TEXT("TUTORIAL COMPLETE")
									: FString::Printf(TEXT("LESSON %d / %d"), GameMode->GetTutorialStageNumber(), GameMode->GetTutorialStageCount()));
							}
							if (GameMode->IsTrainingEditMode())
							{
								return FText::FromString(TEXT("BOARD EDITOR  /  T SAVE"));
							}
							if (!GameMode->IsTrainingBotMatch())
							{
								return FText::FromString(FString::Printf(TEXT("FREE PLAY  /  SHOT %d"), State->TurnNumber));
							}
						}
						if (State->bPuckArrivalActive)
						{
							return FText::FromString(FString::Printf(TEXT("%s  /  %dV%d  /  ROUND %d"),
								State->ActiveMatchVariant == EFlickMatchVariant::Bob ? TEXT("BOB") : TEXT("KNOCKOUT"),
								State->PlayersPerTeam, State->PlayersPerTeam, State->RoundNumber));
						}
						const bool BluePoint = State->Player1RoundsWon == State->RoundsToWin - 1;
						const bool OrangePoint = State->Player2RoundsWon == State->RoundsToWin - 1;
						const FString Context = State->ActiveMatchVariant == EFlickMatchVariant::Bob
							? FString::Printf(TEXT("BOB  /  SHOT %d"), State->TurnNumber)
							: !State->bSeriesComplete && State->RoundsToWin > 1 && (BluePoint || OrangePoint)
								? FString::Printf(TEXT("%s  /  SHOT %d"), BluePoint && OrangePoint ? TEXT("FINAL ROUND") :
									BluePoint ? TEXT("BLUE MATCH POINT") : TEXT("ORANGE MATCH POINT"), State->TurnNumber)
							: FString::Printf(TEXT("ROUND %d  /  SHOT %d"), State->RoundNumber, State->TurnNumber);
						return FText::FromString(State->bShotClockActive
							? FString::Printf(TEXT("%s  /  %02d SEC"), *Context, FMath::CeilToInt(State->GetShotClockTimeRemaining()))
							: Context);
					})
					.Font(UiFont(8, true))
					.ColorAndOpacity(Muted)
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildCinematicReplayOverlay()
{
	const auto LaunchSpeed = [this]()
	{
		const AFlickGameState* State = GetScoreboardGameState();
		if (State && State->ReplayLaunchSpeedCmPerSecond > 0.f) return State->ReplayLaunchSpeedCmPerSecond;
		return bReplayOverlayPreview ? 1650.f : 0.f;
	};
	const auto ReplayTeam = [this]() { const AFlickGameState* State = GetScoreboardGameState(); return State && State->ReplayShootingTeam != EFlickTeam::None ? State->ReplayShootingTeam : EFlickTeam::Player1; };
	const auto ReplaySlot = [this]() { const AFlickGameState* State = GetScoreboardGameState(); return State ? State->ReplayShootingPlayerSlot : 0; };
	const auto ReplayLabel = [this]() { const AFlickGameState* State = GetScoreboardGameState(); return FText::FromString(State && State->bReplaySelfKnockout ? TEXT("SELF-KNOCKOUT") : TEXT("ROUND-WINNING SHOT")); };
	return SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Ink.CopyWithNewOpacity(.96f)).Padding(0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(2.f)
					[
						SNew(SProgressBar)
						.Style(&ShotClockBarStyle)
						.Percent_Lambda([this]()
						{
							if (PlayerController.IsValid())
							{
								return TOptional<float>(PlayerController->GetCinematicReplayPresentationProgress());
							}
							return TOptional<float>(GameMode.IsValid() ? GameMode->GetCinematicReplayProgress() : 0.0f);
						})
						.FillColorAndOpacity_Lambda([this, ReplayTeam]() { return FSlateColor(GetTeamAccent(ReplayTeam())); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(TAttribute<FMargin>::CreateLambda([this]()
				{
					return FMargin(FlickVisualSettings::IsFpsVisible() || bFpsPreview ? 90.f : 24.f, 9.f, 24.f, 9.f);
				}))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Text(FText::FromString(TEXT("CINEMATIC REPLAY"))).Font(UiFont(9, true)).ColorAndOpacity(Muted)]
						+ SVerticalBox::Slot().AutoHeight()
						[SNew(STextBlock).Text_Lambda(ReplayLabel).Font(DisplayFont(16)).ColorAndOpacity(Paper)]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18, 0, 0, 0)
					[
						SNew(SBorder).BorderImage(WhiteBrush()).Padding(14.f, 5.f)
						.Visibility_Lambda([LaunchSpeed]()
						{
							return LaunchSpeed() > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
						})
						.BorderBackgroundColor_Lambda([this, ReplayTeam]() { return GetTeamAccent(ReplayTeam()).CopyWithNewOpacity(.09f); })
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[SNew(STextBlock).Text(FText::FromString(TEXT("SHOT SPEED"))).Font(UiFont(9, true))
								.ColorAndOpacity_Lambda([this, ReplayTeam]() { return FSlateColor(GetTeamAccent(ReplayTeam())); })]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Font(DisplayFont(16)).ColorAndOpacity(Paper)
								.Text_Lambda([LaunchSpeed]()
								{
									const bool bMiles = FlickVisualSettings::UsesMph();
									const double Kmh = LaunchSpeed() * .036;
									return FText::FromString(FString::Printf(TEXT("%.1f %s"), bMiles ? Kmh / 1.609344 : Kmh,
										bMiles ? TEXT("mph") : TEXT("km/h")));
								})
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(18.f, 2.f)
					[SNew(SBox).WidthOverride(2.f)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor_Lambda([this, ReplayTeam]() { return GetTeamAccent(ReplayTeam()); })]]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(36.f).HeightOverride(36.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[SNew(SImage).Image_Lambda([this, ReplayTeam, ReplaySlot]() { return GetScoreboardPlayerAvatarBrush(ReplayTeam(), ReplaySlot()); })]
							+ SOverlay::Slot().Padding(8.0f)
							[SNew(SFlickStatusGlobe).Color(Cyan).Visibility_Lambda([this, ReplayTeam, ReplaySlot]() { return GetScoreboardPlayerAvatarBrush(ReplayTeam(), ReplaySlot()) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })]
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f)
					[
						SNew(STextBlock).Text_Lambda([this, ReplayTeam, ReplaySlot]() { return GetScoreboardPlayerName(ReplayTeam(), ReplaySlot()); })
						.Font(UiFont(14, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).MaxDesiredWidth(260.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([]() { return FText::FromString(FlickControlBindings::GetKey(TEXT("ReplaySkip")).GetDisplayName().ToString() + TEXT("  //  VOTE TO SKIP")); }).Font(UiFont(11, true)).ColorAndOpacity(Brand).Justification(ETextJustify::Right)]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock).Text_Lambda([this]()
								{
									const AFlickGameState* State = GetScoreboardGameState();
									if (!State) return FText::GetEmpty();
									const int32 Pending = State->GetPendingReplayPlayers().Num();
									if (!Pending) return FText::FromString(TEXT("ALL PLAYERS READY TO SKIP"));
									return FText::FromString(FString::Printf(TEXT("WAITING FOR %d %s"), Pending,
										Pending == 1 ? TEXT("PLAYER") : TEXT("PLAYERS")));
								}).Font(UiFont(9)).ColorAndOpacity(Paper).Justification(ETextJustify::Right).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
							]
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildScoreboardOverlay(const bool bEmbedded)
{
	return SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility(bEmbedded ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FLinearColor(0.0f, 0.003f, 0.008f, 0.42f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(bEmbedded ? 0.0f : 24.0f)
		[
			SNew(SBox)
			.WidthOverride_Lambda([this, bEmbedded]() { return bEmbedded ? 900.0f : FMath::Min(900.0f, FMath::Max(1.0f, LayerLocalSize.X - 48.0f)); })
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[
				SNew(SBox).WidthOverride(900.0f)
				[
				SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
				.BackgroundColor(Ink.CopyWithNewOpacity(0.97f))
				.AccentColor(Cyan.CopyWithNewOpacity(0.65f))
				.CutSize(11.0f)
				.BorderWidth(0.9f)
				.Padding(FMargin(19.0f, 15.0f, 19.0f, 13.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 11.0f, 0.0f)
						[
							SNew(SBox).WidthOverride(3.0f).HeightOverride(31.0f)
							[
								SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Brand)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("SCOREBOARD")))
								.Font(UiFont(21, true))
								.ColorAndOpacity(FLinearColor::White)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(1.0f, -1.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Text_Lambda([this]() { return GetScoreboardMatchSummary(); })
								.Font(UiFont(9, true))
								.ColorAndOpacity(Brand)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(bEmbedded ? TEXT("FINAL RESULT") : TEXT("HOLD TAB")))
							.Font(UiFont(9, true))
							.ColorAndOpacity(Muted)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 13.0f, 0.0f, 0.0f)[BuildScoreboardTeamSection(EFlickTeam::Player1)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)[BuildScoreboardTeamSection(EFlickTeam::Player2)]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 11.0f, 2.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this]() { const auto* State = GetScoreboardGameState(); return FText::FromString(State && State->bSeriesComplete ? TEXT("TEAM RESULTS FIRST  //  SELF-KOS AND SWITCHES GIVE NO POINTS") : TEXT("FLICK  //  LIVE MATCH DATA")); })
						.Font(UiFont(8, true))
						.ColorAndOpacity(Muted.CopyWithNewOpacity(0.72f))
					]
				]
				]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildScoreboardTeamSection(const EFlickTeam Team)
{
	const FLinearColor Accent = GetTeamAccent(Team);
	const auto MakeHeading = [](const FString& Label, const float Width) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(Width).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 10.0f)
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(UiFont(8, true))
			.Justification(ETextJustify::Center).ColorAndOpacity(FLinearColor(0.7f, 0.79f, 0.84f, 1.0f))
		];
	};
	TSharedRef<SVerticalBox> PlayerRows = SNew(SVerticalBox);
	for (int32 PlayerSlot = 0; PlayerSlot < 3; ++PlayerSlot)
	{
		PlayerRows->AddSlot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(SBox)
			.Visibility_Lambda([this, PlayerSlot]() { return GetScoreboardPlayerVisibility(PlayerSlot); })
			[
				BuildScoreboardPlayerRow(Team, PlayerSlot)
			]
		];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(67.0f)
			[
				SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
				.BackgroundColor(FMath::Lerp(Ink, Accent, 0.018f))
				.AccentColor(Accent.CopyWithNewOpacity(0.48f))
				.CutSize(5.0f)
				.BorderWidth(0.8f)
				.Padding(FMargin(13.0f, 0.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(52.0f)
						[
							SNew(STextBlock)
							.Text_Lambda([this, Team]()
							{
								const AFlickGameState* State = GetScoreboardGameState();
								if (!State) return FText::AsNumber(0);
								if (State->ActiveMatchVariant == EFlickMatchVariant::Bob)
								{
									const int32 Remaining = Team == EFlickTeam::Player1 ? State->Player1ActivePieces : State->Player2ActivePieces;
									return FText::AsNumber(FMath::Max(0, State->StartingPiecesPerTeam - Remaining));
								}
								return FText::AsNumber(Team == EFlickTeam::Player1 ? State->Player1RoundsWon : State->Player2RoundsWon);
							})
							.Font(DisplayFont(35)).ColorAndOpacity(Accent)
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(Team == EFlickTeam::Player1 ? TEXT("BLUE") : TEXT("ORANGE")))
							.Font(UiFont(17, true)).ColorAndOpacity(FLinearColor::White)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text_Lambda([this, Team]() { return GetScoreboardTeamSummary(Team); })
							.Font(UiFont(8, true)).ColorAndOpacity(Accent.CopyWithNewOpacity(0.9f))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()[MakeHeading(TEXT("SCORE"), FlickScoreboardLayout::Score)]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(FlickScoreboardLayout::Knockouts).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								const AFlickGameState* State = GetScoreboardGameState();
								return FText::FromString(State && State->ActiveMatchVariant == EFlickMatchVariant::Bob ? TEXT("POCKETS") : TEXT("KNOCKOUTS"));
							})
							.Font(UiFont(8, true)).Justification(ETextJustify::Center)
							.ColorAndOpacity(FLinearColor(0.7f, 0.79f, 0.84f, 1.0f))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[SNew(SBox).WidthOverride(FlickScoreboardLayout::Shots).VAlign(VAlign_Bottom).Padding(0, 0, 0, 10)
					 [SNew(STextBlock).Font(UiFont(8, true)).Justification(ETextJustify::Center).ColorAndOpacity(Muted)
					  .Text_Lambda([this]() { const auto* State = GetScoreboardGameState(); return FText::FromString(State && State->bSeriesComplete ? (State->ActiveMatchVariant == EFlickMatchVariant::Bob ? TEXT("PENALTIES") : TEXT("SELF-KOS")) : TEXT("SHOTS")); })]]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(FlickScoreboardLayout::FinalStat).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								const AFlickGameState* State = GetScoreboardGameState();
								if (State && State->bSeriesComplete) return FText::FromString(TEXT("SWITCHES"));
								return FText::FromString(State && State->ActiveMatchVariant == EFlickMatchVariant::Bob ? TEXT("IMPACTS") : TEXT("SURVIVORS"));
							})
							.Font(UiFont(8, true)).Justification(ETextJustify::Center)
							.ColorAndOpacity(FLinearColor(0.7f, 0.79f, 0.84f, 1.0f))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth()[MakeHeading(TEXT("PING"), FlickScoreboardLayout::Ping)]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[PlayerRows];
}

TSharedRef<SWidget> SFlickGameLayer::BuildScoreboardPlayerRow(
	const EFlickTeam Team,
	const int32 PlayerSlot)
{
	const FLinearColor Accent = GetTeamAccent(Team);
	const auto MakeStatCell = [this, Team, PlayerSlot](const int32 StatIndex, const float Width) -> TSharedRef<SWidget>
	{
		return SNew(SBox)
			.WidthOverride(Width)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([this, Team, PlayerSlot, StatIndex]()
				{
					return GetScoreboardStatText(Team, PlayerSlot, StatIndex);
				})
				.Font(UiFont(14, true))
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(StatIndex == 0
					? FLinearColor::White
					: FLinearColor(0.78f, 0.85f, 0.9f, 1.0f))
			];
	};

	TSharedRef<SHorizontalBox> PingBars = SNew(SHorizontalBox);
	for (int32 BarIndex = 0; BarIndex < 4; ++BarIndex)
	{
		PingBars->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 2.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(3.0f).HeightOverride(4.0f + BarIndex * 3.0f)
			[
				SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor_Lambda([this, Team, PlayerSlot]()
				{
					return GetScoreboardPingColor(Team, PlayerSlot);
				})
			]
		];
	}

	return SNew(SBox).HeightOverride_Lambda([this]() { const auto* State = GetScoreboardGameState(); return State && State->bRankedMatch ? 58.f : 44.f; })
		[
			SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
			.BackgroundColor_Lambda([this, Team, PlayerSlot, Accent]()
			{
				const AFlickGameState* State = GetScoreboardGameState();
				const bool bActive = State
					&& State->CurrentTeam == Team
					&& State->CurrentTeamPlayerSlot == PlayerSlot
					&& State->MatchPhase != EFlickMatchPhase::RoundOver;
				const AFlickPlayerState* RowPlayer = FindScoreboardPlayerState(Team, PlayerSlot);
				const bool bLocalPlayer = RowPlayer && PlayerController.IsValid()
					&& RowPlayer == PlayerController->PlayerState;
				return FMath::Lerp(Ink, Accent, bActive ? 0.045f : bLocalPlayer ? 0.03f : 0.012f);
			})
			.AccentColor_Lambda([this, Team, PlayerSlot, Accent]()
			{
				const AFlickPlayerState* RowPlayer = FindScoreboardPlayerState(Team, PlayerSlot);
				return RowPlayer && PlayerController.IsValid()
					&& RowPlayer == PlayerController->PlayerState
					? Brand.CopyWithNewOpacity(0.8f)
					: Accent.CopyWithNewOpacity(0.28f);
			})
			.CutSize(3.0f)
			.BorderWidth(0.7f)
			.Padding(FMargin(13.0f, 0.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(3.0f).HeightOverride(25.0f)
					[
						SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Accent)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 9.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(32.0f).HeightOverride(32.0f)
					[
						SNew(SFlickAngularBorder).HomeSurface(true).RefinedSurface(true)
						.BackgroundColor(Ink)
						.AccentColor(Accent.CopyWithNewOpacity(0.65f))
						.CutSize(4.0f).BorderWidth(0.8f).Padding(FMargin(1.0f))
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SImage)
								.Image_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPlayerAvatarBrush(Team, PlayerSlot); })
								.Visibility_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPlayerAvatarBrush(Team, PlayerSlot) ? EVisibility::Visible : EVisibility::Collapsed; })
							]
							+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("?")))
								.Font(UiFont(12, true))
								.ColorAndOpacity(Accent)
								.Visibility_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPlayerAvatarBrush(Team, PlayerSlot) ? EVisibility::Collapsed : EVisibility::Visible; })
							]
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
				 SNew(SVerticalBox)
				 + SVerticalBox::Slot().AutoHeight()
				 [SNew(STextBlock).Text_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPlayerName(Team, PlayerSlot); })
				  .Font(UiFont(14, true)).ColorAndOpacity(Paper).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]
				 + SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
				 [SNew(SHorizontalBox).Visibility_Lambda([this]() { const auto* State = GetScoreboardGameState(); return State && State->bRankedMatch ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				  + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				  [SNew(STextBlock).Font(UiFont(9, true)).ColorAndOpacity(Cyan).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				   .Text_Lambda([this, Team, PlayerSlot]() {
					const auto* Player = FindScoreboardPlayerState(Team, PlayerSlot);
					if (!Player || !Player->IsRankedIdentityVerified()) return FText::FromString(TEXT("RANK PENDING"));
					FFlickRankProgress Progress;
					Progress.Rating = Player->GetAuthoritativeRankedRating();
					Progress.MatchesPlayed = Player->GetRankedMatchesPlayed();
					return FText::FromString(FlickRankRules::GetRankLabel(Progress));
				   })]
				  + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				  [SNew(STextBlock).Font(UiFont(9, true)).ColorAndOpacity(Muted)
				   .Text_Lambda([this, Team, PlayerSlot]() {
					const auto* Player = FindScoreboardPlayerState(Team, PlayerSlot);
					return FText::FromString(Player && Player->IsRankedIdentityVerified() ? FString::Printf(TEXT("%d MMR"), Player->GetAuthoritativeRankedRating()) : TEXT("-- MMR"));
				   })]
				 ]
				]
				+ SHorizontalBox::Slot().AutoWidth()[MakeStatCell(0, FlickScoreboardLayout::Score)]
				+ SHorizontalBox::Slot().AutoWidth()[MakeStatCell(1, FlickScoreboardLayout::Knockouts)]
				+ SHorizontalBox::Slot().AutoWidth()[MakeStatCell(2, FlickScoreboardLayout::Shots)]
				+ SHorizontalBox::Slot().AutoWidth()[MakeStatCell(3, FlickScoreboardLayout::FinalStat)]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(FlickScoreboardLayout::Ping).VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[PingBars]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPingText(Team, PlayerSlot); })
							.Font(UiFont(12, true)).Justification(ETextJustify::Right)
							.ColorAndOpacity_Lambda([this, Team, PlayerSlot]() { return GetScoreboardPingColor(Team, PlayerSlot); })
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildTeamPlate(const EFlickTeam Team)
{
	const auto IsTeamToPlay = [this, Team]()
	{
		const AFlickGameState* State = GetScoreboardGameState();
		return State && State->CurrentTeam == Team
			&& (State->MatchPhase == EFlickMatchPhase::Aiming
				|| State->MatchPhase == EFlickMatchPhase::KickoffPlanning);
	};
	const FLinearColor TeamColor = GetTeamAccent(Team);
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			return GameMode.IsValid() && (GameMode->IsFreePlayTraining() || GameMode->IsTutorialMode())
				? EVisibility::Collapsed : EVisibility::HitTestInvisible;
		})
		.WidthOverride(163.0f)
		.HeightOverride(58.0f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SFlickAngularBorder).RefinedSurface(true)
				.BackgroundColor(FMath::Lerp(Ink, TeamColor, 0.045f).CopyWithNewOpacity(0.96f))
				.AccentColor(TeamColor.CopyWithNewOpacity(0.55f))
				.CutSize(5.0f)
				.BorderWidth(1.0f)
				.Padding(FMargin(11.0f, 3.0f, 11.0f, 5.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text_Lambda([this, Team]()
							{
								if (GameMode.IsValid() && GameMode->IsTrainingBotMatch())
								{
									return FText::FromString(Team == EFlickTeam::Player1 ? TEXT("YOU") : TEXT("BOT"));
								}
								const AFlickGameState* State = GetScoreboardGameState();
								return FText::FromString(State && State->PlayersPerTeam > 1
									? FString::Printf(TEXT("TEAM %d"), GetTeamNumber(Team))
									: FString::Printf(TEXT("PLAYER %d"), GetTeamNumber(Team)));
							})
							.Font(UiFont(11, true)).ColorAndOpacity(TeamColor)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text_Lambda([this, Team]() { return GetRoundsText(Team); })
							.Font(UiFont(8, true)).ColorAndOpacity(Paper)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("TO PLAY")))
							.Visibility_Lambda([IsTeamToPlay]() { return IsTeamToPlay() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
							.Font(UiFont(7, true)).ColorAndOpacity(TeamColor)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
						[
							SNew(STextBlock).Text_Lambda([this, Team]() { return GetPieceCountText(Team); })
							.Font(DisplayFont(21)).ColorAndOpacity(Paper)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, -2.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Text_Lambda([this]()
							{
								const AFlickGameState* State = GetScoreboardGameState();
								return FText::FromString(State && State->ActiveMatchVariant == EFlickMatchVariant::Bob
									? TEXT("TO POCKET") : TEXT("IN PLAY"));
							}).Font(UiFont(7, true)).ColorAndOpacity(Muted)
						]
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(6.0f, 0.0f, 6.0f, 1.0f)
			[
				SNew(SBox)
				.HeightOverride(2.0f)
				.Visibility_Lambda([this]()
				{
					const AFlickGameState* State = PlayerController.IsValid()
						? PlayerController->GetWorld()->GetGameState<AFlickGameState>()
						: nullptr;
					return State && State->bShotClockActive
						? EVisibility::HitTestInvisible
						: EVisibility::Collapsed;
				})
				[
					SNew(SProgressBar)
					.Style(&ShotClockBarStyle)
					.BarFillType(EProgressBarFillType::LeftToRight)
					.BorderPadding(FVector2D::ZeroVector)
					.Percent_Lambda([this, Team]()
					{
						const AFlickGameState* State = PlayerController.IsValid()
							? PlayerController->GetWorld()->GetGameState<AFlickGameState>()
							: nullptr;
						return TOptional<float>(State ? State->GetShotClockFraction(Team) : 1.0f);
					})
					.FillColorAndOpacity_Lambda([this, Team]()
					{
						const FLinearColor Accent = GetTeamAccent(Team);
						const AFlickGameState* State = PlayerController.IsValid()
							? PlayerController->GetWorld()->GetGameState<AFlickGameState>()
							: nullptr;
						const bool bClockActive = State
							&& State->CurrentTeam == Team
							&& (State->MatchPhase == EFlickMatchPhase::Aiming
								|| State->MatchPhase == EFlickMatchPhase::KickoffPlanning);
						if (!bClockActive)
						{
							return FSlateColor(Accent.CopyWithNewOpacity(0.2f));
						}
						const float Fraction = State ? State->GetShotClockFraction(Team) : 1.0f;
						if (bClockActive && Fraction <= 1.0f / 3.0f)
						{
							return FSlateColor(Fraction <= 0.12f
								? FLinearColor(1.0f, 0.08f, 0.015f, 1.0f)
								: FLinearColor(1.0f, 0.34f, 0.12f, 1.0f));
						}
						return FSlateColor(Accent);
					})
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildTrainingToolsPanel()
{
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			return GameMode.IsValid() && GameMode->IsFreePlayTraining()
				&& GameMode->GetFrontendScreen() == EFlickFrontendScreen::Playing
				? EVisibility::SelfHitTestInvisible
				: EVisibility::Collapsed;
		})
		.WidthOverride(320.0f)
		.MinDesiredHeight(128.0f)
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(FLinearColor(0.002f, 0.01f, 0.018f, 0.95f))
			.AccentColor(Cyan.CopyWithNewOpacity(0.82f))
			.CutSize(14.0f)
			.BorderWidth(1.1f)
			.UseAccentForOutline(true)
			.Padding(FMargin(20.0f, 14.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("TRAINING TOOLS")))
					.Font(UiFont(14, true))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						if (!GameMode.IsValid() || !GameMode->IsTrainingEditMode())
						{
							return FText::FromString(TEXT("SHOT MODE  /  T EDIT BOARD"));
						}
						return FText::FromString(FString::Printf(
							TEXT("%s  /  %s"),
							GameMode->GetTrainingPlacementTeam() == EFlickTeam::Player1 ? TEXT("YOUR PUCK") : TEXT("TARGET PUCK"),
							GameMode->IsBobMode()
								? TEXT("STANDARD ONLY")
								: *GetPieceArchetypeName(GameMode->GetTrainingPlacementArchetype())));
					})
					.Font(UiFont(11, true))
					.ColorAndOpacity_Lambda([this]()
					{
						if (!GameMode.IsValid() || !GameMode->IsTrainingEditMode())
						{
							return FSlateColor(FLinearColor(0.2f, 0.78f, 0.5f, 1.0f));
						}
						return FSlateColor(GetTeamAccent(GameMode->GetTrainingPlacementTeam()));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 7.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						if (GameMode.IsValid() && GameMode->IsTrainingEditMode())
						{
							return FText::FromString(GameMode->IsBobMode()
								? TEXT("1 OWN  2 TARGET  |  LMB PLACE/DRAG  |  DEL REMOVE NON-STRIKERS")
								: TEXT("Q/E TYPE  |  WHEEL ZOOM  |  LMB PLACE/DRAG PUCK OR TOGGLE DIVIDER  |  DEL REMOVE"));
						}
						return FText::FromString(TEXT("Undo restores the board before your last shot. Reset restores your saved setup."));
					})
					.Font(UiFont(8, true))
					.AutoWrapText(true)
					.WrapTextAt(272.0f)
					.ColorAndOpacity(FLinearColor(0.68f, 0.76f, 0.82f, 1.0f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
					.IsEnabled_Lambda([this]() { return GameMode.IsValid() && GameMode->CanUndoTrainingShot(); })
					.OnClicked_Lambda([this]() { if (GameMode.IsValid()) GameMode->UndoTrainingShot(); return FReply::Handled(); })
					[SNew(STextBlock).Font(UiFont(10, true)).ColorAndOpacity(Paper).Text_Lambda([]()
					{ return FText::FromString(TEXT("UNDO LAST SHOT  /  ") + FlickControlBindings::GetKey(TEXT("TrainingUndo")).GetDisplayName().ToString()); })]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
					.IsEnabled_Lambda([this]() { return GameMode.IsValid() && GameMode->CanReplayTrainingShot(); })
					.OnClicked_Lambda([this]() { if (GameMode.IsValid()) GameMode->ReplayTrainingShot(); return FReply::Handled(); })
					[SNew(STextBlock).Font(UiFont(10, true)).ColorAndOpacity(Paper).Text(FText::FromString(TEXT("REPLAY LAST SHOT")))]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
				[
					SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
					.ToolTipText(FText::FromString(TEXT("Classic: original match camera. Dramatic: close sweeping camera and slow motion. Tactical: steady elevated camera and faster playback. Saves automatically.")))
					.OnClicked_Lambda([]() { FlickVisualSettings::SetTrainingReplayStyle((FlickVisualSettings::GetTrainingReplayStyle() + 1) % 3); return FReply::Handled(); })
					[SNew(STextBlock).Font(UiFont(10, true)).ColorAndOpacity(Cyan).Text_Lambda([]()
					{
						const TCHAR* Names[] = { TEXT("CLASSIC"), TEXT("DRAMATIC"), TEXT("TACTICAL") };
						return FText::FromString(FString::Printf(TEXT("REPLAY STYLE  /  %s  >"), Names[FlickVisualSettings::GetTrainingReplayStyle()]));
					})]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 6, 0)
					[
						SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
						.IsEnabled_Lambda([this]() { return GameMode.IsValid() && GameMode->CanEditTrainingBoard(); })
						.OnClicked_Lambda([this]() { if (GameMode.IsValid()) GameMode->ToggleTrainingEditMode(); return FReply::Handled(); })
						[
							SNew(STextBlock).Font(UiFont(10, true)).ColorAndOpacity(Paper)
							.Text_Lambda([this]() { return FText::FromString(GameMode.IsValid() && GameMode->IsTrainingEditMode() ? TEXT("SAVE / DONE") : TEXT("EDIT BOARD")); })
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
						.OnClicked_Lambda([this]() { if (GameMode.IsValid()) GameMode->RestartMatch(); return FReply::Handled(); })
						[SNew(STextBlock).Text(FText::FromString(TEXT("RESET SETUP"))).Font(UiFont(10, true)).ColorAndOpacity(Paper)]
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildTutorialOverlay()
{
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			return GameMode.IsValid() && GameMode->IsTutorialMode() && !GameMode->IsPracticeMode()
				&& GameMode->GetFrontendScreen() == EFlickFrontendScreen::Playing
				? EVisibility::SelfHitTestInvisible
				: EVisibility::Collapsed;
		})
		.WidthOverride(430.0f)
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(FLinearColor(0.003f, 0.014f, 0.024f, 0.94f))
			.AccentColor(Cyan.CopyWithNewOpacity(0.82f))
			.CutSize(12.0f)
			.BorderWidth(1.0f)
			.UseAccentForOutline(true)
			.Padding(FMargin(22.0f, 13.0f, 22.0f, 15.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							if (!GameMode.IsValid()) return FText::GetEmpty();
							return FText::FromString(GameMode->IsTutorialComplete()
								? TEXT("GUIDED TRAINING  /  COMPLETE")
								: FString::Printf(TEXT("GUIDED TRAINING  /  LESSON %d OF %d"),
									GameMode->GetTutorialStageNumber(), GameMode->GetTutorialStageCount()));
						})
						.Font(UiFont(10, true))
						.ColorAndOpacity(Cyan)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton).ButtonStyle(&CompactMenuButtonStyle).IsFocusable(false)
						.OnClicked_Lambda([this]() { if (GameMode.IsValid()) GameMode->RestartMatch(); return FReply::Handled(); })
						[
							SNew(STextBlock).Font(UiFont(9, true)).ColorAndOpacity(Paper)
							.Text_Lambda([this]() { return FText::FromString(GameMode.IsValid() && GameMode->IsTutorialComplete() ? TEXT("PLAY AGAIN") : TEXT("RETRY")); })
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GameMode.IsValid() ? GameMode->GetTutorialTitle() : TEXT("TUTORIAL")); })
					.Font(DisplayFont(21))
					.ColorAndOpacity(Paper)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GameMode.IsValid() ? GameMode->GetTutorialObjective() : FString()); })
					.Font(UiFont(11, true))
					.ColorAndOpacity(FLinearColor::White)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return FText::FromString(GameMode.IsValid() ? GameMode->GetTutorialHint() : FString()); })
					.Font(UiFont(9))
					.ColorAndOpacity(Muted)
					.AutoWrapText(true)
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildControlHintPanel(const bool bRightSide)
{
	const auto MakeHintRow = [bRightSide](const bool bTraining, const bool bEditing) -> TSharedRef<SHorizontalBox>
	{
		TSharedRef<SHorizontalBox> HintRow = SNew(SHorizontalBox);
		const FLinearColor Accent = bRightSide ? Orange : Cyan;
		const auto AddHint = [&HintRow, Accent](const FString& Key, const FString& Label, const bool bLast)
		{
			HintRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				SNew(SFlickAngularBorder).RefinedSurface(true)
				.BackgroundColor(FLinearColor(0.014f, 0.03f, 0.045f, 0.98f))
				.AccentColor(Accent.CopyWithNewOpacity(0.72f))
				.CutSize(4.0f)
				.BorderWidth(0.8f)
				.Padding(FMargin(7.0f, 3.0f))
				[
					SNew(STextBlock)
					.Text_Lambda([Key]()
					{
					const TCHAR* Id = Key == TEXT("T") ? TEXT("Editor")
						: Key == TEXT("C") ? TEXT("Clear") : Key == TEXT("R") ? TEXT("Restart") : Key == TEXT("BACKSPACE") ? TEXT("TrainingUndo")
						: Key == TEXT("X") ? TEXT("FreeCamera") : Key == TEXT("V") ? TEXT("TopView")
						: Key == TEXT("TAB") ? TEXT("Scoreboard") : Key == TEXT("ESC") ? TEXT("Menu")
						: Key == TEXT("LMB") ? TEXT("Shoot") : Key == TEXT("DEL") ? TEXT("Remove") : nullptr;
					if (Key == TEXT("1 / 2"))
					{
						return FText::FromString(FlickControlBindings::GetKey(TEXT("OwnPuck")).GetDisplayName().ToString()
							+ TEXT(" / ") + FlickControlBindings::GetKey(TEXT("TargetPuck")).GetDisplayName().ToString());
					}
					return FText::FromString(Id ? FlickControlBindings::GetKey(Id).GetDisplayName().ToString() : Key);
					})
					.Font(UiFont(9, true)).ColorAndOpacity(FLinearColor::White)
				]
			];
			HintRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, bLast ? 0.0f : 14.0f, 0.0f)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(UiFont(9, true)).ColorAndOpacity(FLinearColor(0.78f, 0.84f, 0.89f, 1.0f))
			];
		};

		if (bRightSide)
		{
			if (bTraining && bEditing)
			{
				AddHint(TEXT("T"), TEXT("SAVE / DONE"), false);
				AddHint(TEXT("C"), TEXT("CLEAR"), false);
				AddHint(TEXT("R"), TEXT("RESET"), false);
				AddHint(TEXT("BACKSPACE"), TEXT("UNDO SHOT"), true);
			}
			else if (bTraining)
			{
				AddHint(TEXT("T"), TEXT("EDIT BOARD"), false);
				AddHint(TEXT("X"), TEXT("FREE CAMERA"), false);
				AddHint(TEXT("V"), TEXT("TOP VIEW"), false);
				AddHint(TEXT("R"), TEXT("RESET"), true);
			}
			else
			{
				AddHint(TEXT("TAB"), TEXT("SCOREBOARD"), false);
				AddHint(TEXT("R"), TEXT("RESTART"), false);
				AddHint(TEXT("ESC"), TEXT("PAUSE"), true);
			}
		}
		else if (bTraining && bEditing)
		{
			AddHint(TEXT("LMB"), TEXT("PUCK / DIVIDER"), false);
			AddHint(TEXT("DEL"), TEXT("REMOVE"), false);
			AddHint(TEXT("1 / 2"), TEXT("OWN / TARGET"), true);
		}
		else if (bTraining)
		{
			AddHint(TEXT("LMB"), TEXT("AIM"), false);
			AddHint(TEXT("DRAG"), TEXT("POWER"), false);
			AddHint(TEXT("RELEASE"), TEXT("SHOOT"), true);
		}
		else
		{
			AddHint(TEXT("LMB"), TEXT("AIM"), false);
			AddHint(TEXT("DRAG"), TEXT("POWER"), false);
			AddHint(TEXT("RELEASE"), TEXT("SHOOT"), true);
		}
		return HintRow;
	};

	TSharedRef<SWidget> StandardHints = SNew(SBox)
		.Visibility_Lambda([this]() { return GameMode.IsValid() && GameMode->IsFreePlayTraining() ? EVisibility::Collapsed : EVisibility::Visible; })
		[MakeHintRow(false, false)];
	TSharedRef<SWidget> TrainingShotHints = SNew(SBox)
		.Visibility_Lambda([this]()
		{
			return GameMode.IsValid() && GameMode->IsFreePlayTraining() && !GameMode->IsTrainingEditMode()
				? EVisibility::Visible
				: EVisibility::Collapsed;
		})
		[MakeHintRow(true, false)];
	TSharedRef<SWidget> TrainingEditHints = SNew(SBox)
		.Visibility_Lambda([this]()
		{
			return GameMode.IsValid() && GameMode->IsTrainingEditMode()
				? EVisibility::Visible
				: EVisibility::Collapsed;
		})
		[MakeHintRow(true, true)];

	return SNew(SBox)
		// Matching outer widths keep the centered camera panel optically and
		// mathematically equidistant from both bottom-corner panels.
		.WidthOverride(470.0f)
		.HeightOverride(66.0f)
		.Visibility_Lambda([this]()
		{
			return ShouldShowGameplayControls() && !(PlayerController.IsValid() && PlayerController->IsPrivateMatchSpectator())
				&& (!GameMode.IsValid() || GameMode->IsControlOverviewEnabled())
				? EVisibility::HitTestInvisible
				: EVisibility::Collapsed;
		})
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(FLinearColor(0.002f, 0.009f, 0.017f, 0.94f))
			.AccentColor((bRightSide ? Orange : Cyan).CopyWithNewOpacity(0.7f))
			.CutSize(13.0f)
			.BorderWidth(1.0f)
			.Padding(FMargin(15.0f, 7.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this, bRightSide]()
					{
						if (GameMode.IsValid() && GameMode->IsFreePlayTraining())
						{
							if (GameMode->IsTrainingEditMode())
							{
								return FText::FromString(bRightSide ? TEXT("BOARD TOOLS") : TEXT("BOARD EDITOR"));
							}
							return FText::FromString(bRightSide ? TEXT("TRAINING") : TEXT("SHOT CONTROL"));
						}
						return FText::FromString(bRightSide ? TEXT("MATCH") : TEXT("SHOT CONTROL"));
					})
					.Font(UiFont(7, true))
					.ColorAndOpacity((bRightSide ? Orange : Cyan).CopyWithNewOpacity(0.9f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[StandardHints]
					+ SOverlay::Slot()[TrainingShotHints]
					+ SOverlay::Slot()[TrainingEditHints]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildPowerMeter()
{
	TSharedRef<SHorizontalBox> PowerSegments = SNew(SHorizontalBox);
	for (int32 SegmentIndex = 0; SegmentIndex < 10; ++SegmentIndex)
	{
		PowerSegments->AddSlot().FillWidth(1.0f).Padding(
			0.0f,
			0.0f,
			SegmentIndex == 9 ? 0.0f : 3.0f,
			0.0f)
		[
			SNew(SBox).HeightOverride(14.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush())
				.BorderBackgroundColor_Lambda([this, SegmentIndex]()
				{
					const float Power = PlayerController.IsValid()
						? PlayerController->GetAimResult().NormalizedPower
						: 0.0f;
					return Power >= static_cast<float>(SegmentIndex + 1) / 10.0f
						? GetPowerColor().GetSpecifiedColor()
						: FLinearColor(0.065f, 0.068f, 0.06f, 1.0f);
				})
			]
		];
	}

	return SNew(SBox)
		.WidthOverride(320.0f)
		.Visibility_Lambda([this]() { return GetPowerVisibility(); })
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(Ink)
			.AccentColor(Brand)
			.CutSize(0.0f)
			.Padding(FMargin(18.0f, 14.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("SHOT POWER"))).Font(UiFont(10, true)).ColorAndOpacity(Paper)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Text_Lambda([this]() { return GetPowerText(); }).Font(DisplayFont(28)).ColorAndOpacity_Lambda([this]() { return GetPowerColor(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 9.0f, 0.0f, 0.0f)
				[
					PowerSegments
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("RELEASE TO FLICK")))
					.Font(UiFont(8, true)).ColorAndOpacity(Muted)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("RMB / ESC  CANCEL")))
						.Font(UiFont(8, true)).ColorAndOpacity(Muted)
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildCameraOrbitHint()
{
	return SNew(SBox)
		.WidthOverride(610.0f)
		.HeightOverride(66.0f)
		.Visibility_Lambda([this]()
		{
			return ShouldShowGameplayControls() && !(PlayerController.IsValid() && PlayerController->IsPrivateMatchSpectator()) && GameMode.IsValid()
				&& GameMode->IsControlOverviewEnabled()
				&& GameMode->CanChangeCameraView()
				? EVisibility::HitTestInvisible
				: EVisibility::Collapsed;
		})
		[
			SNew(SFlickAngularBorder).RefinedSurface(true)
			.BackgroundColor(FLinearColor(0.002f, 0.009f, 0.017f, 0.94f))
			.AccentColor(Cyan.CopyWithNewOpacity(0.7f))
			.CutSize(11.0f)
			.BorderWidth(1.0f)
			.Padding(FMargin(15.0f, 7.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
					return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive()
						? TEXT("FREE CAMERA  /  X OR ESC TO EXIT")
						: GameMode.IsValid() && GameMode->IsTrainingEditMode()
							? TEXT("EDIT VIEW  /  VERTICAL ANGLE LOCKED")
							: TEXT("CAMERA"));
					})
					.Font(UiFont(7, true))
					.ColorAndOpacity(Cyan.CopyWithNewOpacity(0.9f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SFlickAngularBorder).RefinedSurface(true)
						.BackgroundColor(FLinearColor(0.014f, 0.03f, 0.045f, 0.98f))
						.AccentColor(Cyan.CopyWithNewOpacity(0.72f))
						.CutSize(4.0f).BorderWidth(0.8f).Padding(FMargin(8.0f, 3.0f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("WASD")))
							.Font(UiFont(9, true)).ColorAndOpacity(FLinearColor::White)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7.0f, 0.0f, 14.0f, 0.0f)
					[
					SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive() ? TEXT("MOVE") : TEXT("ORBIT / HEIGHT")); }).Font(UiFont(9, true)).ColorAndOpacity(FLinearColor(0.78f, 0.84f, 0.89f, 1.0f))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox)
						[
							SNew(SFlickAngularBorder).RefinedSurface(true)
							.BackgroundColor(FLinearColor(0.014f, 0.03f, 0.045f, 0.98f))
							.AccentColor(Cyan.CopyWithNewOpacity(0.72f))
							.CutSize(4.0f).BorderWidth(0.8f).Padding(FMargin(8.0f, 3.0f))
							[
								SNew(STextBlock)
								.Text_Lambda([this]() { return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive() ? TEXT("MOUSE") : TEXT("WHEEL")); })
								.Font(UiFont(9, true)).ColorAndOpacity(FLinearColor::White)
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7.0f, 0.0f, 14.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive()
								? TEXT("LOOK")
								: TEXT("ZOOM"));
						})
						.Font(UiFont(9, true))
						.ColorAndOpacity(FLinearColor(0.78f, 0.84f, 0.89f, 1.0f))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SFlickAngularBorder).RefinedSurface(true)
						.BackgroundColor(FLinearColor(0.014f, 0.03f, 0.045f, 0.98f))
						.AccentColor(Cyan.CopyWithNewOpacity(0.72f))
						.CutSize(4.0f).BorderWidth(0.8f).Padding(FMargin(8.0f, 3.0f))
						[
							SNew(STextBlock)
							.Text_Lambda([this]() { return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive() ? TEXT("SPACE / CTRL") : TEXT("F")); })
							.Font(UiFont(9, true)).ColorAndOpacity(FLinearColor::White)
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(7.0f, 0.0f, 0.0f, 0.0f)
					[
					SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(PlayerController.IsValid() && PlayerController->IsFreeCameraActive() ? TEXT("HEIGHT") : TEXT("RESET")); }).Font(UiFont(9, true)).ColorAndOpacity(FLinearColor(0.78f, 0.84f, 0.89f, 1.0f))
					]
				]
			]
		];
}

TSharedRef<SWidget> SFlickGameLayer::BuildEventFeed()
{
	TSharedRef<SVerticalBox> Feed = SNew(SVerticalBox);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Feed->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
		[
			SNew(SBox)
			.WidthOverride(320.0f)
			.Visibility_Lambda([this, Index]() { return GetEventVisibility(Index); })
			[
				SNew(SFlickAngularBorder).RefinedSurface(true)
				.BackgroundColor(Ink.CopyWithNewOpacity(0.95f)).AccentColor(Cyan).CutSize(6)
				.Padding(FMargin(0.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(3.0f)
						[
							SNew(SBorder).BorderImage(WhiteBrush())
							.BorderBackgroundColor_Lambda([this, Index]() { return GetEventColor(Index).GetSpecifiedColor(); })
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(13.0f, 12.0f, 0.0f, 12.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this, Index]() { return GetEventText(Index); })
						.Font(UiFont(10, true))
						.AutoWrapText(true)
						.ColorAndOpacity(Paper)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f)
					[
						SNew(STextBlock)
						.Visibility_Lambda([this, Index]() { return GetEventPointsVisibility(Index); })
						.Text_Lambda([this, Index]() { return GetEventPointsText(Index); })
						.Font(UiFont(14, true))
						.ColorAndOpacity(Brand)
					]
				]
			]
		];
	}
	return Feed;
}
