#include "Game/FlickGameMode.h"
#include "Core/FlickCosmeticCatalog.h"
#include "Camera/CameraComponent.h"
#include "Core/FlickRankRules.h"
#include "Game/FlickGameModePrivate.h"
#include "Player/FlickReplayController.h"
#include "Game/FlickReplaySubsystem.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Feedback/FlickWorldFeedback.h"

using namespace FlickGameModePrivate;

AFlickGameMode::AFlickGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	Practice = CreateDefaultSubobject<UFlickPracticeComponent>(TEXT("Practice"));
	AchievementTracker = CreateDefaultSubobject<UFlickAchievementTracker>(TEXT("AchievementTracker"));

	TrainingBotEasySettings.ThinkDelay = 1.65f;
	TrainingBotEasySettings.MinimumPower = 0.34f;
	TrainingBotEasySettings.MaximumPower = 0.78f;
	TrainingBotEasySettings.AimErrorDegrees = 12.0f;
	TrainingBotEasySettings.PowerVariation = 0.17f;
	TrainingBotEasySettings.DecisionNoise = 1.9f;
	TrainingBotEasySettings.DividerAwareness = 0.05f;
	TrainingBotEasySettings.BankShotSkill = 0.0f;
	TrainingBotEasySettings.BlockerAwareness = 0.15f;
	TrainingBotEasySettings.SelfPreservation = 0.1f;

	TrainingBotNormalSettings.ThinkDelay = 1.1f;
	TrainingBotNormalSettings.MinimumPower = 0.48f;
	TrainingBotNormalSettings.MaximumPower = 0.89f;
	TrainingBotNormalSettings.AimErrorDegrees = 3.0f;
	TrainingBotNormalSettings.PowerVariation = 0.055f;
	TrainingBotNormalSettings.DecisionNoise = 0.32f;
	TrainingBotNormalSettings.DividerAwareness = 0.42f;
	TrainingBotNormalSettings.BankShotSkill = 0.1f;
	TrainingBotNormalSettings.BlockerAwareness = 0.5f;
	TrainingBotNormalSettings.SelfPreservation = 0.45f;

	TrainingBotHardSettings.ThinkDelay = 0.9f;
	TrainingBotHardSettings.MinimumPower = 0.52f;
	TrainingBotHardSettings.MaximumPower = 0.94f;
	TrainingBotHardSettings.AimErrorDegrees = 1.1f;
	TrainingBotHardSettings.PowerVariation = 0.024f;
	TrainingBotHardSettings.DecisionNoise = 0.08f;
	TrainingBotHardSettings.DividerAwareness = 0.82f;
	TrainingBotHardSettings.BankShotSkill = 0.52f;
	TrainingBotHardSettings.BlockerAwareness = 0.85f;
	TrainingBotHardSettings.SelfPreservation = 0.8f;

	TrainingBotExpertSettings.ThinkDelay = 0.72f;
	TrainingBotExpertSettings.MinimumPower = 0.55f;
	TrainingBotExpertSettings.MaximumPower = 0.98f;
	TrainingBotExpertSettings.AimErrorDegrees = 0.12f;
	TrainingBotExpertSettings.PowerVariation = 0.004f;
	TrainingBotExpertSettings.DecisionNoise = 0.004f;
	TrainingBotExpertSettings.DividerAwareness = 1.0f;
	TrainingBotExpertSettings.BankShotSkill = 1.0f;
	TrainingBotExpertSettings.BlockerAwareness = 1.0f;
	TrainingBotExpertSettings.SelfPreservation = 1.0f;

	GameStateClass = AFlickGameState::StaticClass();
	PlayerControllerClass = AFlickPlayerController::StaticClass();
	ReplaySpectatorPlayerControllerClass = AFlickReplayController::StaticClass();
	PlayerStateClass = AFlickPlayerState::StaticClass();
	DefaultPawnClass = AFlickCameraPawn::StaticClass();
	HUDClass = AFlickHUD::StaticClass();
}
void AFlickGameMode::InitGame(
	const FString& MapName,
	const FString& Options,
	FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bNetworkMatchRequested = UGameplayStatics::HasOption(Options, TEXT("FlickNetworkMatch"));
	bPartyRequested = UGameplayStatics::HasOption(Options, TEXT("FlickParty"));
	bMatchmakingRequested = UGameplayStatics::HasOption(Options, TEXT("FlickMatchmaking"));
	bRankedRequested = bMatchmakingRequested && UGameplayStatics::HasOption(Options, TEXT("FlickRanked"));
	bRankedQueueSelected = bRankedRequested;
	const FString PlayersPerTeamOption = UGameplayStatics::ParseOption(Options, TEXT("FlickPlayersPerTeam"));
	if (!PlayersPerTeamOption.IsEmpty())
	{
		CurrentPlayersPerTeam = FlickTeamRules::ClampPlayersPerTeam(FCString::Atoi(*PlayersPerTeamOption));
	}
	MatchmakingPlayersPerTeam = CurrentPlayersPerTeam;
	const FString VariantOption = UGameplayStatics::ParseOption(Options, TEXT("FlickVariant"));
	if (!VariantOption.IsEmpty())
	{
		SelectedMatchVariant = NormalizeMatchVariant(
			static_cast<EFlickMatchVariant>(FMath::Clamp(FCString::Atoi(*VariantOption), 0, 2)));
		bVariantProvidedByTravel = true;
	}
	CoordinatorMatchId = UGameplayStatics::ParseOption(Options, TEXT("FlickCoordinatorMatchId"));
	int32 CoordinatorOptionSeparator = INDEX_NONE;
	if (CoordinatorMatchId.FindChar(TEXT('?'), CoordinatorOptionSeparator))
	{
		CoordinatorMatchId.LeftInline(CoordinatorOptionSeparator);
	}
	CoordinatorMatchId.LeftInline(128);
	const FString QueueRatingOption = UGameplayStatics::ParseOption(Options, TEXT("FlickQueueRating"));
	if (!QueueRatingOption.IsEmpty())
	{
		RankedQueueRating = FMath::Clamp(FCString::Atoi(*QueueRatingOption), FlickRankRules::MinimumRating, FlickRankRules::MaximumRating);
	}
}

FString AFlickGameMode::InitNewPlayer(
	APlayerController* NewPlayerController,
	const FUniqueNetIdRepl& UniqueId,
	const FString& Options,
	const FString& Portal)
{
	const FString Result = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
	if (!NewPlayerController)
	{
		return Result;
	}
	const FString PartyId = UGameplayStatics::ParseOption(Options, TEXT("FlickPartyId"));
	if (!PartyId.IsEmpty())
	{
		IncomingPartyIds.Add(NewPlayerController, PartyId.Left(64));
		IncomingPartySlots.Add(
			NewPlayerController,
			FMath::Clamp(FCString::Atoi(*UGameplayStatics::ParseOption(Options, TEXT("FlickPartySlot"))), 0, FlickMaximumPartyMembers - 1));
		IncomingPartySizes.Add(
			NewPlayerController,
			FMath::Clamp(FCString::Atoi(*UGameplayStatics::ParseOption(Options, TEXT("FlickPartySize"))), 1, FlickMaximumPartyMembers));
		IncomingPartyLeaders.Add(
			NewPlayerController,
			UGameplayStatics::ParseOption(Options, TEXT("FlickPartyLeader")) == TEXT("1"));
	}
	const FString RankedRatingOption = UGameplayStatics::ParseOption(Options, TEXT("FlickQueueRating"));
	if (!RankedRatingOption.IsEmpty())
	{
		IncomingRankedRatings.Add(
			NewPlayerController,
			FMath::Clamp(FCString::Atoi(*RankedRatingOption), FlickRankRules::MinimumRating, FlickRankRules::MaximumRating));
	}
	const FString CoordinatorAccountId = UGameplayStatics::ParseOption(Options, TEXT("FlickAccountId")).Left(128);
	const FString CoordinatorReservation = UGameplayStatics::ParseOption(Options, TEXT("FlickReservation")).Left(512);
	if (!CoordinatorAccountId.IsEmpty() && !CoordinatorReservation.IsEmpty())
	{
		IncomingCoordinatorAccountIds.Add(NewPlayerController, CoordinatorAccountId);
		IncomingCoordinatorReservations.Add(NewPlayerController, CoordinatorReservation);
		IncomingCoordinatorTeams.Add(
			NewPlayerController,
			static_cast<EFlickTeam>(FMath::Clamp(
				FCString::Atoi(*UGameplayStatics::ParseOption(Options, TEXT("FlickTeam"))),
				0,
				2)));
		IncomingCoordinatorSlots.Add(
			NewPlayerController,
			FMath::Clamp(
				FCString::Atoi(*UGameplayStatics::ParseOption(Options, TEXT("FlickPlayerSlot"))),
				0,
				2));
	}
	return Result;
}

void AFlickGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->IsPlayingReplay()) return;
	bNetworkMatchRequested |= FParse::Param(FCommandLine::Get(), TEXT("FlickNetworkMatch"));
	bPartyRequested |= FParse::Param(FCommandLine::Get(), TEXT("FlickParty"));
	bMatchmakingRequested |= FParse::Param(FCommandLine::Get(), TEXT("FlickMatchmaking"));
	bRankedRequested |= bMatchmakingRequested && FParse::Param(FCommandLine::Get(), TEXT("FlickRanked"));
	bRankedQueueSelected = bRankedRequested;
	FString CommandLineMatchId;
	if (FParse::Value(FCommandLine::Get(), TEXT("FlickCoordinatorMatchId="), CommandLineMatchId))
	{
		CoordinatorMatchId = CommandLineMatchId.Left(128);
	}
	int32 CommandLineVariant = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("FlickVariant="), CommandLineVariant))
	{
		SelectedMatchVariant = NormalizeMatchVariant(
			static_cast<EFlickMatchVariant>(FMath::Clamp(CommandLineVariant, 0, 2)));
		bVariantProvidedByTravel = true;
	}
	int32 CommandLinePlayersPerTeam = CurrentPlayersPerTeam;
	if (FParse::Value(FCommandLine::Get(), TEXT("FlickPlayersPerTeam="), CommandLinePlayersPerTeam))
	{
		CurrentPlayersPerTeam = FlickTeamRules::ClampPlayersPerTeam(CommandLinePlayersPerTeam);
		MatchmakingPlayersPerTeam = CurrentPlayersPerTeam;
	}
	if (!bVariantProvidedByTravel)
	{
		if (const UFlickGameInstance* FlickGameInstance = GetFlickGameInstance())
		{
			SelectedMatchVariant = NormalizeMatchVariant(FlickGameInstance->GetSelectedMatchVariant());
		}
	}
	ApplySelectedMatchConfiguration();
	StartMatch();
	FrontendScreen = bNetworkMatchRequested
		? EFlickFrontendScreen::NetworkLobby
		: EFlickFrontendScreen::MainMenu;
	SetCameraForFrontend();
	if (AFlickGameState* FlickGameState = GetFlickGameState())
	{
		FlickGameState->SetMatchPhase(EFlickMatchPhase::WaitingToStart);
		FlickGameState->SetTeamFormat(CurrentPlayersPerTeam);
		FlickGameState->SetNetworkLobbyState(bNetworkMatchRequested, SelectedMatchVariant);
		FlickGameState->SetPartyState(bPartyRequested, FString(), FlickMaximumPartyMembers);
		FlickGameState->SetMatchmakingState(
			bMatchmakingRequested,
			false,
			bRankedRequested,
			RankedQueueRating,
			bRankedRequested ? FlickRankRules::GetSearchRangeForAttempt(0) : 0);
	}
	if (const auto* Instance = GetFlickGameInstance(); Instance && Instance->bBrowseMatchmakingFromResults && bMatchmakingRequested)
	{
		FrontendScreen = EFlickFrontendScreen::MainMenu;
		SetCameraForFrontend();
	}
	// Initialize the cosmetic showcase before the first rendered frame, not on
	// the first world tick. The menu must never present the startup match roster.
	UpdateMainMenuPresentation();
	if (!CoordinatorMatchId.IsEmpty())
	{
		if (UFlickMatchmakingCoordinatorSubsystem* Coordinator = GetFlickMatchmakingCoordinatorSubsystem())
		{
			Coordinator->BeginServerHeartbeat(CoordinatorMatchId);
		}
	}
	if (bPartyRequested)
	{
		FTimerHandle InviteTimer;
		GetWorldTimerManager().SetTimer(InviteTimer, [this]()
		{
			if (UFlickSessionSubsystem* Sessions = GetFlickSessionSubsystem())
			{
				Sessions->SendPendingPartyInvite();
			}
		}, 1.0f, false);
	}

#if !UE_BUILD_SHIPPING
	// A theatre return must reach the library rather than rerun development launch fixtures.
	if (const auto* Replays=GetGameInstance()?GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>():nullptr;Replays&&Replays->bReturnToLibrary) return;
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickCoordinatorAutoQueue"))
		&& !bCoordinatorAutoQueueConsumed
		&& !bNetworkMatchRequested)
	{
		bCoordinatorAutoQueueConsumed = true;
		int32 AutoQueueTeamSize = 1;
		FParse::Value(FCommandLine::Get(), TEXT("FlickCoordinatorTeamSize="), AutoQueueTeamSize);
		MatchmakingPlayersPerTeam = FlickTeamRules::ClampPlayersPerTeam(AutoQueueTeamSize);
		bRankedQueueSelected = FParse::Param(FCommandLine::Get(), TEXT("FlickRanked"));
		FTimerHandle AutoQueueTimer;
		GetWorldTimerManager().SetTimer(AutoQueueTimer, [this]()
		{
			OpenOnlineBrowser();
			StartSelectedMatchmaking();
		}, 1.5f, false);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("FlickOnlineHostSmokeTest")) && !bNetworkMatchRequested)
	{
		OpenModeSelect();
		HostOnlineNetworkMatch();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickOnlineBrowserPreview")))
	{
		OpenModeSelect();
		OpenOnlineBrowser();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickPostMatchPreview")))
	{
		int32 PreviewPlayers = 3;
		FParse::Value(FCommandLine::Get(), TEXT("FlickClassPlayers="), PreviewPlayers);
		SelectMatchVariant(FParse::Param(FCommandLine::Get(), TEXT("FlickPostMatchBob")) ? EFlickMatchVariant::Bob : EFlickMatchVariant::Classic);
		SetMatchmakingPlayersPerTeam(PreviewPlayers);
		BeginSelectedMatch();
		if (AFlickGameState* State = GetFlickGameState())
		{
			State->SetPuckArrivalState(false);
			State->BeginAuthoritativeMatch(TEXT("post-match-preview"));
			State->bPrivateMatchActive = FParse::Param(FCommandLine::Get(), TEXT("FlickPostMatchPrivate"));
			State->bRankedMatch = FParse::Param(FCommandLine::Get(), TEXT("FlickPostMatchRanked"));
			State->bMatchmakingLobby = !State->bPrivateMatchActive;
			State->SetRoundAdvanceTimerState(false);
			const bool bRankDownPreview = State->bRankedMatch && FParse::Param(FCommandLine::Get(), TEXT("FlickRankPreviewDown"));
			const EFlickMatchOutcome PreviewOutcome = bRankDownPreview ? EFlickMatchOutcome::Player2Wins : EFlickMatchOutcome::Player1Wins;
			const EFlickTeam PreviewWinner = bRankDownPreview ? EFlickTeam::Player2 : EFlickTeam::Player1;
			const EFlickTeam PreviewLoser = bRankDownPreview ? EFlickTeam::Player1 : EFlickTeam::Player2;
			for (int32 Round = 0; Round < State->RoundsToWin; ++Round) State->CompleteRound(PreviewOutcome);
			for (int32 Slot = 0; Slot < State->PlayersPerTeam; ++Slot)
			{
				for (int32 KO = 0; KO < 4 - Slot; ++KO) State->RecordPlayerKnockout(PreviewWinner, Slot);
				State->RecordPlayerSwitchActivation(PreviewWinner, Slot);
				State->RecordPlayerSelfKnockout(PreviewLoser, Slot);
			}
			State->DecisiveShotTeam = PreviewWinner;
			State->DecisiveShotPlayerSlot = 0;
			State->DecisiveShotTurn = 7;
			State->FinalizeAuthoritativeMatch(PreviewOutcome);
			// Exercise the accepted-result UI only in an isolated capture profile.
			// Ordinary preview launches must never overwrite the developer's MMR.
			FString CaptureUserDir;
			if ((State->bRankedMatch || FParse::Param(FCommandLine::Get(), TEXT("FlickLevelPreview"))) && FParse::Param(FCommandLine::Get(), TEXT("FlickCaptureFrame"))
				&& FParse::Value(FCommandLine::Get(), TEXT("UserDir="), CaptureUserDir)
				&& FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(CaptureUserDir),
					FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/UICaptures"))))
			{
				if (auto* Ranking = GetGameInstance()->GetSubsystem<UFlickRankingSubsystem>())
				{
					FFlickRatingUpdate Update;
					Update.MatchId = State->MatchId;
					Update.Variant = State->ActiveMatchVariant;
					Update.PlayersPerTeam = State->PlayersPerTeam;
					const bool bDown = FParse::Param(FCommandLine::Get(), TEXT("FlickRankPreviewDown"));
					Update.OldRating = bDown ? 1504 : 1488;
					Update.NewRating = bDown ? 1488 : 1504;
					Update.MatchesPlayed = 21;
					Update.bAccepted = true;
					if (State->bRankedMatch) Ranking->ApplyTrustedUpdate(Update);
					// Local-only sample identities for the scoreboard recording. Never live data.
					for (EFlickTeam Team : {EFlickTeam::Player1, EFlickTeam::Player2})
					for (int32 Slot = 0; Slot < State->PlayersPerTeam; ++Slot)
					{
						AFlickPlayerState* Sample = nullptr;
						for (APlayerState* Existing : State->PlayerArray)
							if (auto* Player = Cast<AFlickPlayerState>(Existing); Player && Player->GetTeam() == Team && Player->GetTeamPlayerSlot() == Slot) Sample = Player;
						if (!Sample)
						{
							Sample = GetWorld()->SpawnActor<AFlickPlayerState>();
							Sample->SetTeam(Team);
							Sample->SetTeamPlayerSlot(Slot);
							Sample->SetPlayerName(FString::Printf(TEXT("%s PLAYER %d"), Team == EFlickTeam::Player1 ? TEXT("BLUE") : TEXT("ORANGE"), Slot + 1));
							State->PlayerArray.AddUnique(Sample);
						}
						if (Team == EFlickTeam::Player1 && Slot == 0) Sample->SetPlayerName(TEXT("LOCAL PLAYER"));
						if (State->bRankedMatch) Sample->SetRankedIdentity(true, Team == EFlickTeam::Player1 && Slot == 0 ? Update.NewRating : 1440 + Slot * 70, 21);
					}
				}
			}
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickClassSelectPreview")))
	{
		int32 PreviewPlayersPerTeam = 3;
		FParse::Value(FCommandLine::Get(), TEXT("FlickClassPlayers="), PreviewPlayersPerTeam);
		SelectMatchVariant(EFlickMatchVariant::Classic);
		SetMatchmakingPlayersPerTeam(PreviewPlayersPerTeam);
		PrepareClassSelection(false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickClassFlowTest")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		SetMatchmakingPlayersPerTeam(3);
		PrepareClassSelection(false);
		SelectPlayerClass(EFlickTeam::Player1, 0, EFlickLineupPreset::Power);
		SelectPlayerClass(EFlickTeam::Player1, 1, EFlickLineupPreset::Speed);
		SelectPlayerClass(EFlickTeam::Player1, 2, EFlickLineupPreset::Control);
		SelectPlayerClass(EFlickTeam::Player2, 0, EFlickLineupPreset::Control);
		ConfirmClassSelection();
		const auto IsPlayableClass = [](const EFlickLineupPreset Preset)
		{
			return Preset == EFlickLineupPreset::Balanced
				|| Preset == EFlickLineupPreset::Power
				|| Preset == EFlickLineupPreset::Speed
				|| Preset == EFlickLineupPreset::Control;
		};
		const bool bInitialClassesApplied = GetPlayerClass(EFlickTeam::Player1, 0) == EFlickLineupPreset::Power
			&& IsPlayableClass(GetPlayerClass(EFlickTeam::Player1, 1))
			&& IsPlayableClass(GetPlayerClass(EFlickTeam::Player1, 2))
			&& IsPlayableClass(GetPlayerClass(EFlickTeam::Player2, 0))
			&& IsPlayableClass(GetPlayerClass(EFlickTeam::Player2, 1))
			&& IsPlayableClass(GetPlayerClass(EFlickTeam::Player2, 2));
		const TArray<EFlickLineupPreset> InitialBlueClasses = Player1ActiveClasses;
		const TArray<EFlickLineupPreset> InitialOrangeClasses = Player2ActiveClasses;

		if (AFlickGameState* State = GetFlickGameState())
		{
			State->CompleteRound(EFlickMatchOutcome::Player1Wins);
		}
		TogglePauseMenu();
		OpenClassChange();
		SelectPlayerClass(EFlickTeam::Player1, 0, EFlickLineupPreset::Control);
		ConfirmClassSelection();
		bool bOtherBlueClassesUnchanged = Player1PendingClasses.Num() == InitialBlueClasses.Num();
		for (int32 PlayerSlot = 1; bOtherBlueClassesUnchanged && PlayerSlot < InitialBlueClasses.Num(); ++PlayerSlot)
		{
			bOtherBlueClassesUnchanged = Player1PendingClasses[PlayerSlot] == InitialBlueClasses[PlayerSlot];
		}
		const bool bChangeQueued = bHasPendingClassChanges
			&& GetPlayerClass(EFlickTeam::Player1, 0) == EFlickLineupPreset::Power
			&& Player1PendingClasses.IsValidIndex(0)
			&& Player1PendingClasses[0] == EFlickLineupPreset::Control
			&& bOtherBlueClassesUnchanged
			&& Player2PendingClasses == InitialOrangeClasses;
		TogglePauseMenu();
		StartNextRound();
		const bool bChangeApplied = !bHasPendingClassChanges
			&& GetPlayerClass(EFlickTeam::Player1, 0) == EFlickLineupPreset::Control
			&& Pieces.ContainsByPredicate([](const TObjectPtr<AFlickPiece>& Piece)
			{
				return Piece
					&& Piece->GetTeam() == EFlickTeam::Player1
					&& Piece->GetOwningPlayerSlot() == 0
					&& Piece->GetArchetype() == EFlickPieceArchetype::Grippy;
			});
		const bool bClassFlowPassed = bInitialClassesApplied && bChangeQueued && bChangeApplied;
		if (bClassFlowPassed)
		{
			UE_LOG(LogFlick, Log, TEXT("CLASS_SELECTION_FLOW_TEST PASS: initial=1 queued=1 applied=1"));
		}
		else
		{
			UE_LOG(
				LogFlick,
				Error,
				TEXT("CLASS_SELECTION_FLOW_TEST FAIL: initial=%d queued=%d applied=%d"),
				bInitialClassesApplied ? 1 : 0,
				bChangeQueued ? 1 : 0,
				bChangeApplied ? 1 : 0);
		}
		FTimerHandle ClassFlowQuitTimer;
		GetWorldTimerManager().SetTimer(ClassFlowQuitTimer, [this]() { QuitGame(); }, 0.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickModeSelectPreview")))
	{
		OpenModeSelect();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickSettingsPreview")))
	{
		OpenSettings(); // Capture the same camera/presentation transition as real input.
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickProfilePreview")))
	{
		OpenProfile();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickPrivateMatchPreview")))
	{
		OpenPrivateMatchSetup();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickItemShopPreview")))
	{
		OpenItemShop();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("Flick4v4LoadoutPreview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		OpenLoadout();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickLoadoutPreview")))
	{
		OpenLoadout();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickMatchResultPreview")))
	{
		StartSelectedMatch();
		if (AFlickGameState* FlickGameState = GetFlickGameState())
		{
			for (int32 WinIndex = 0; WinIndex < CurrentRoundsToWin; ++WinIndex)
			{
				FlickGameState->CompleteRound(EFlickMatchOutcome::Player1Wins);
				if (WinIndex + 1 < CurrentRoundsToWin)
				{
					FlickGameState->AdvanceToNextRound();
				}
			}
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobTableStickTest")))
	{
		SelectMatchVariant(EFlickMatchVariant::Bob);
		StartSelectedMatch();
		FTimerHandle BobTableLaunchTimer;
		GetWorldTimerManager().SetTimer(BobTableLaunchTimer, [this]()
		{
			AFlickGameState* FlickGameState = GetFlickGameState();
			AFlickPiece* BobStriker = GetBobStriker(FlickGameState ? FlickGameState->CurrentTeam : EFlickTeam::None);
			if (!BobStriker)
			{
				UE_LOG(LogFlick, Error, TEXT("BOB_TABLE_STICK_TEST FAIL: no active striker"));
				QuitGame();
				return;
			}

			AFlickPiece* SideTestPiece = nullptr;
			AFlickPiece* VerticalLineTestPiece = nullptr;
			AFlickPiece* HorizontalLineTestPiece = nullptr;
			for (AFlickPiece* Piece : Pieces)
			{
				if (Piece && Piece->IsActive() && !Piece->IsBobStriker())
				{
					if (!SideTestPiece) SideTestPiece = Piece;
					else if (!VerticalLineTestPiece) VerticalLineTestPiece = Piece;
					else if (!HorizontalLineTestPiece)
					{
						HorizontalLineTestPiece = Piece;
						break;
					}
				}
			}
			if (!SideTestPiece || !VerticalLineTestPiece || !HorizontalLineTestPiece)
			{
				UE_LOG(LogFlick, Error, TEXT("BOB_TABLE_STICK_TEST FAIL: insufficient physics test pucks"));
				QuitGame();
				return;
			}
			SideTestPiece->SetActorLocationAndRotation(
				FVector(300.0f, 300.0f, ArenaSurfaceZ + SideTestPiece->GetPieceRadius() + 1.0f),
				FRotator(90.0f, 0.0f, 0.0f),
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			if (UPrimitiveComponent* SideTestPrimitive = Cast<UPrimitiveComponent>(SideTestPiece->GetRootComponent()))
			{
				SideTestPrimitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
				SideTestPrimitive->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
			const TWeakObjectPtr<AFlickPiece> SideTestPieceWeak(SideTestPiece);
			const float FlatTestZ = ArenaSurfaceZ + PieceThickness * 0.5f + 1.0f;
			VerticalLineTestPiece->SetActorLocationAndRotation(
				FVector(-300.0f, -350.0f, FlatTestZ),
				FRotator::ZeroRotator,
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			HorizontalLineTestPiece->SetActorLocationAndRotation(
				FVector(-350.0f, 300.0f, FlatTestZ),
				FRotator::ZeroRotator,
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			for (AFlickPiece* LineTestPiece : {VerticalLineTestPiece, HorizontalLineTestPiece})
			{
				if (UPrimitiveComponent* LineTestPrimitive = Cast<UPrimitiveComponent>(LineTestPiece->GetRootComponent()))
				{
					LineTestPrimitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
					LineTestPrimitive->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				}
			}
			const TWeakObjectPtr<AFlickPiece> VerticalLineTestPieceWeak(VerticalLineTestPiece);
			const TWeakObjectPtr<AFlickPiece> HorizontalLineTestPieceWeak(HorizontalLineTestPiece);

			const TSharedRef<float> MaximumObservedZ = MakeShared<float>(BobStriker->GetActorLocation().Z);
			const TSharedRef<float> MaximumLineDeviation = MakeShared<float>(0.0f);
			const TSharedRef<bool> bSampleLineTrajectory = MakeShared<bool>(true);
			const TSharedRef<FTimerHandle> SampleTimer = MakeShared<FTimerHandle>();
			GetWorldTimerManager().SetTimer(*SampleTimer, [
				this,
				MaximumObservedZ,
				MaximumLineDeviation,
				bSampleLineTrajectory,
				SideTestPieceWeak,
				VerticalLineTestPieceWeak,
				HorizontalLineTestPieceWeak]()
			{
				for (const AFlickPiece* Piece : Pieces)
				{
					if (Piece && Piece->IsActive() && Piece != SideTestPieceWeak.Get())
					{
						*MaximumObservedZ = FMath::Max(*MaximumObservedZ, static_cast<float>(Piece->GetActorLocation().Z));
					}
				}
				if (*bSampleLineTrajectory)
				{
					if (const AFlickPiece* VerticalPiece = VerticalLineTestPieceWeak.Get())
					{
						*MaximumLineDeviation = FMath::Max(
							*MaximumLineDeviation,
							FMath::Abs(static_cast<float>(VerticalPiece->GetActorLocation().X) + 300.0f));
					}
					if (const AFlickPiece* HorizontalPiece = HorizontalLineTestPieceWeak.Get())
					{
						*MaximumLineDeviation = FMath::Max(
							*MaximumLineDeviation,
							FMath::Abs(static_cast<float>(HorizontalPiece->GetActorLocation().Y) - 300.0f));
					}
				}
			}, 0.01f, true);
			FTimerHandle StopLineSamplingTimer;
			GetWorldTimerManager().SetTimer(StopLineSamplingTimer, [bSampleLineTrajectory]()
			{
				*bSampleLineTrajectory = false;
			}, 0.55f, false);

			FVector Direction = -BobStriker->GetActorLocation();
			Direction.Z = 0.0f;
			TryLaunchPiece(BobStriker, Direction.GetSafeNormal(), 1.0f);
			VerticalLineTestPiece->Launch(FVector(0.0f, 1.0f, 0.0f), 0.45f, MaxLaunchSpeed);
			HorizontalLineTestPiece->Launch(FVector(1.0f, 0.0f, 0.0f), 0.45f, MaxLaunchSpeed);

			FTimerHandle BobTableVerificationTimer;
			GetWorldTimerManager().SetTimer(BobTableVerificationTimer, [
				this,
				MaximumObservedZ,
				MaximumLineDeviation,
				SampleTimer,
				SideTestPieceWeak]()
			{
				GetWorldTimerManager().ClearTimer(*SampleTimer);
				const float MaximumAllowedZ = ArenaSurfaceZ + PieceThickness * 0.5f + 12.0f;
				const AFlickPiece* TestedSidePiece = SideTestPieceWeak.Get();
				const float UprightAlignment = TestedSidePiece
					? FMath::Abs(FVector::DotProduct(TestedSidePiece->GetActorUpVector(), FVector::UpVector))
					: 0.0f;
				const bool bPassed = *MaximumObservedZ <= MaximumAllowedZ
					&& UprightAlignment >= 0.9f
					&& *MaximumLineDeviation <= 1.0f;
				if (bPassed)
				{
					UE_LOG(
						LogFlick,
						Log,
						TEXT("BOB_TABLE_STICK_TEST PASS: maxZ=%.1f allowedZ=%.1f upright=%.3f lineDeviation=%.3f"),
						*MaximumObservedZ,
						MaximumAllowedZ,
						UprightAlignment,
						*MaximumLineDeviation);
				}
				else
				{
					UE_LOG(
						LogFlick,
						Error,
						TEXT("BOB_TABLE_STICK_TEST FAIL: maxZ=%.1f allowedZ=%.1f upright=%.3f lineDeviation=%.3f"),
						*MaximumObservedZ,
						MaximumAllowedZ,
						UprightAlignment,
						*MaximumLineDeviation);
				}
				QuitGame();
			}, 2.0f, false);
		}, 0.6f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobPocketTest")))
	{
		SelectMatchVariant(EFlickMatchVariant::Bob);
		StartSelectedMatch();
		FTimerHandle BobPocketTimer;
		GetWorldTimerManager().SetTimer(BobPocketTimer, [this]()
		{
			AFlickGameState* FlickGameState = GetFlickGameState();
			AFlickPiece* BobStriker = GetBobStriker(FlickGameState ? FlickGameState->CurrentTeam : EFlickTeam::None);
			if (!BobStriker || !BobArenaActor || !FlickGameState)
			{
				return;
			}
			AFlickPiece* ObjectivePiece = nullptr;
			for (AFlickPiece* Piece : Pieces)
			{
				if (Piece && Piece->IsActive() && !Piece->IsBobStriker()
					&& Piece->GetTeam() == FlickGameState->CurrentTeam)
				{
					ObjectivePiece = Piece;
					break;
				}
			}
			FVector Direction = -BobStriker->GetActorLocation();
			Direction.Z = 0.0f;
			if (ObjectivePiece && TryLaunchPiece(BobStriker, Direction.GetSafeNormal(), 0.18f))
			{
				FVector PocketLocation = BobArenaActor->GetPocketWorldLocation(0);
				PocketLocation.Z = ArenaSurfaceZ + PieceThickness * 0.5f + 3.0f;
				ObjectivePiece->SetActorLocation(PocketLocation, false, nullptr, ETeleportType::TeleportPhysics);

				const TWeakObjectPtr<AFlickPiece> PocketTestPiece(ObjectivePiece);
				FTimerHandle BobPocketVerificationTimer;
				GetWorldTimerManager().SetTimer(BobPocketVerificationTimer, [PocketTestPiece, PocketLocation]()
				{
					const AFlickPiece* TestedPiece = PocketTestPiece.Get();
					const bool bPassed = TestedPiece && TestedPiece->IsEliminated()
						&& TestedPiece->GetActorLocation().Z < PocketLocation.Z - 30.0f;
					if (bPassed)
					{
						UE_LOG(
							LogFlick,
							Log,
							TEXT("BOB_POCKET_PHYSICS_TEST PASS: droppedZ=%.1f"),
							TestedPiece->GetActorLocation().Z);
					}
					else
					{
						UE_LOG(
							LogFlick,
							Error,
							TEXT("BOB_POCKET_PHYSICS_TEST FAIL: droppedZ=%.1f"),
							TestedPiece ? TestedPiece->GetActorLocation().Z : -1.0f);
					}
				}, 1.0f, false);
			}
		}, 3.0f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobPreview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Bob);
		StartSelectedMatch();
		FTimerHandle BobTimer;
		GetWorldTimerManager().SetTimer(BobTimer, [this]()
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobStrikerPreview"))
				|| FParse::Param(FCommandLine::Get(), TEXT("FlickBobGalleryPreview"))
				|| FParse::Param(FCommandLine::Get(), TEXT("FlickBobWellPreview"))
				|| FParse::Param(FCommandLine::Get(), TEXT("FlickPerformancePreview"))) return;
			AFlickGameState* FlickGameState = GetFlickGameState();
			AFlickPiece* BobStriker = GetBobStriker(FlickGameState ? FlickGameState->CurrentTeam : EFlickTeam::None);
			if (BobStriker && BobStriker->IsActive())
			{
				FVector Direction = -BobStriker->GetActorLocation();
				Direction.Z = 0.0f;
				TryLaunchPiece(BobStriker, Direction.GetSafeNormal(), 0.82f);
			}
		}, 0.6f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobPersistenceTest")))
	{
		SelectMatchVariant(EFlickMatchVariant::Bob);
		StartSelectedMatch();
		AFlickGameState* FlickGameState = GetFlickGameState();
		AFlickPiece* BobStriker = GetBobStriker(FlickGameState ? FlickGameState->CurrentTeam : EFlickTeam::None);
		const FVector StrikerStart = BobStriker ? BobStriker->GetActorLocation() : FVector::ZeroVector;
		if (!BobStriker || !TryLaunchPiece(BobStriker, FVector(1.0f, 0.0f, 0.0f), 0.08f))
		{
			UE_LOG(LogFlick, Error, TEXT("BOB_STRIKER_PERSISTENCE_TEST FAIL: launch setup failed"));
			QuitGame();
		}
		else
		{
			FTimerHandle PersistenceTimer;
			GetWorldTimerManager().SetTimer(PersistenceTimer, [this, StrikerStart]()
			{
				const AFlickGameState* State = GetFlickGameState();
				const AFlickPiece* Player1Striker = GetBobStriker(EFlickTeam::Player1);
				const float TravelDistance = Player1Striker
					? FVector2D::Distance(
						FVector2D(StrikerStart.X, StrikerStart.Y),
						FVector2D(Player1Striker->GetActorLocation().X, Player1Striker->GetActorLocation().Y))
					: 0.0f;
				const bool bPassed = State
					&& State->MatchPhase == EFlickMatchPhase::Aiming
					&& State->CurrentTeam == EFlickTeam::Player2
					&& Player1Striker
					&& Player1Striker->IsActive()
					&& Player1Striker->GetTeam() == EFlickTeam::Player1
					&& TravelDistance > PieceRadius;
				if (bPassed)
				{
					UE_LOG(
						LogFlick,
						Log,
						TEXT("BOB_STRIKER_PERSISTENCE_TEST PASS: Player 1 striker remained %.1f cm from its start after turn handoff"),
						TravelDistance);
				}
				else
				{
					UE_LOG(
						LogFlick,
						Error,
						TEXT("BOB_STRIKER_PERSISTENCE_TEST FAIL: phase=%d team=%d distance=%.1f"),
						State ? static_cast<int32>(State->MatchPhase) : -1,
						State ? static_cast<int32>(State->CurrentTeam) : -1,
						TravelDistance);
				}
				QuitGame();
			}, 14.0f, false);
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickPrivateSpectatorPreview")))
	{
		bPrivateMatchActive = true;
		PrivateMatchSettings.PlayersPerTeam = MatchmakingPlayersPerTeam;
		SelectedMatchVariant = EFlickMatchVariant::Classic;
		BeginSelectedMatch();
		if (auto* State = GetFlickGameState())
		{
			State->bPrivateMatchActive = true;
			State->bPrivateMatchAssignmentActive = false;
			State->bNetworkClassSelectionActive = false;
			State->PrivateMatchSettings = PrivateMatchSettings;
			State->MatchPhase = EFlickMatchPhase::Aiming;
		}
		if (auto* Controller = Cast<AFlickPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			if (auto* Player = Controller->GetPlayerState<AFlickPlayerState>())
			{
				Player->ClearPrivateControlledSlots();
				Player->SetTeam(EFlickTeam::None);
				Player->SetPrivateRoleChosen(true);
			}
			Controller->CyclePrivateSpectatorPlayer(1);
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickTestArenaPreview"))
		|| FParse::Param(FCommandLine::Get(), TEXT("FlickTestArenaSettingsPreview")))
	{
		bTestArenaMode = true;
		SelectedMatchVariant = EFlickMatchVariant::Classic;
		int32 TestPlayersPerTeam = MatchmakingPlayersPerTeam;
		FParse::Value(FCommandLine::Get(), TEXT("FlickPlayersPerTeam="), TestPlayersPerTeam);
		MatchmakingPlayersPerTeam = FlickTeamRules::ClampPlayersPerTeam(TestPlayersPerTeam);
		BeginTrainingActivity(true);
		if (FParse::Param(FCommandLine::Get(), TEXT("FlickTestArenaSettingsPreview")))
		{
			// Keep preview time advancing for the capture timer, as with FlickPausePreview.
			SettingsReturnScreen = EFlickFrontendScreen::Paused;
			FrontendScreen = EFlickFrontendScreen::Settings;
			SetCameraForFrontend();
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("Flick4v4Preview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		StartSelectedMatch();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickPracticePreview")))
	{
		int32 Category = 0, Difficulty = 0;
		FParse::Value(FCommandLine::Get(), TEXT("FlickPracticeCategory="), Category);
		FParse::Value(FCommandLine::Get(), TEXT("FlickPracticeDifficulty="), Difficulty);
		StartPractice(FMath::Clamp(Category, 0, 3), FMath::Clamp(Difficulty, 0, 2));
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickTrainingPreview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		StartTrainingMode();
		if (FParse::Param(FCommandLine::Get(), TEXT("FlickTrailerReplay")))
		{
			DestroyPieces();
			int32 Scene = 0;
			FParse::Value(FCommandLine::Get(), TEXT("FlickTrailerScene="), Scene);
			const float LaneY = Scene == 2 ? -160.f : 0.f;
			AFlickPiece* Hero = SpawnPiece(EFlickTeam::Player1, 1, FVector(-310, LaneY, ArenaSurfaceZ + 13),
				Scene == 1 ? EFlickPieceArchetype::Heavy : Scene == 2 ? EFlickPieceArchetype::Striker : EFlickPieceArchetype::Standard);
			AFlickPiece* Target = SpawnPiece(EFlickTeam::Player2, 2, FVector(80, LaneY, ArenaSurfaceZ + 13),
				Scene == 1 ? EFlickPieceArchetype::Compact : EFlickPieceArchetype::Standard);
			Hero->SetPuckSkin(Scene == 1 ? 5 : 0);
			Target->SetPuckSkin(Scene == 2 ? 3 : 1);
			if (Scene == 1)
			{
				SpawnPiece(EFlickTeam::Player2, 3, FVector(190, 18, ArenaSurfaceZ + 13), EFlickPieceArchetype::Standard)->SetPuckSkin(4);
				SpawnPiece(EFlickTeam::Player2, 4, FVector(310, -16, ArenaSurfaceZ + 13), EFlickPieceArchetype::Grippy)->SetPuckSkin(3);
			}
			float Power = .7f;
			FParse::Value(FCommandLine::Get(), TEXT("FlickNetworkAutoShotPower="), Power);
			FTimerHandle Launch;
			GetWorldTimerManager().SetTimer(Launch, [this, Hero, Power]() { TryLaunchPiece(Hero, FVector::ForwardVector, Power); }, 2.f, false);
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickPausePreview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		StartSelectedMatch();
		FrontendScreen = EFlickFrontendScreen::Paused;
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickArchetypePreview")))
	{
		SelectMatchVariant(EFlickMatchVariant::Classic);
		StartSelectedMatch();
		DestroyPieces();
		constexpr float PreviewSpacing = 230.0f;
		for (int32 Index = 0; Index < FlickPieceArchetypeRules::ArchetypeCount; ++Index)
		{
			const EFlickPieceArchetype Archetype = static_cast<EFlickPieceArchetype>(Index);
			const FFlickPieceArchetypeRules& ArchetypeRules = FlickPieceArchetypeRules::Get(Archetype);
			const int32 Column = Index % 3;
			const int32 Row = Index / 3;
			const float SpawnZ = ArenaSurfaceZ
				+ PieceThickness * ArchetypeRules.ThicknessMultiplier * 0.5f
				+ 3.0f;
			SpawnPiece(
				Index % 2 == 0 ? EFlickTeam::Player1 : EFlickTeam::Player2,
				Index + 1,
				FVector((Column - 1) * PreviewSpacing, (Row - 1) * PreviewSpacing, SpawnZ),
				Archetype);
		}
		if (AFlickGameState* FlickGameState = GetFlickGameState())
		{
			UpdateGameStateCounts();
			FlickGameState->SetMatchPhase(EFlickMatchPhase::WaitingToStart);
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickAutoKickoff")))
	{
		StartSelectedMatch();
		FTimerHandle KickoffTimer;
		GetWorldTimerManager().SetTimer(KickoffTimer, [this]()
		{
			// Kickoff planning is simultaneous: it no longer advances a global
			// CurrentTeam/slot after each commitment. Submit each participant once.
			for (const EFlickTeam Team : {EFlickTeam::Player1, EFlickTeam::Player2})
			for (int32 PlayerSlot = 0; PlayerSlot < CurrentPlayersPerTeam; ++PlayerSlot)
			{
				const AFlickGameState* FlickGameState = GetFlickGameState();
				if (!FlickGameState || FlickGameState->MatchPhase != EFlickMatchPhase::KickoffPlanning)
				{
					break;
				}
				AFlickPiece* PlanningPiece = nullptr;
				for (AFlickPiece* Piece : Pieces)
				{
					if (Piece && Piece->IsActive()
						&& Piece->GetTeam() == Team
						&& Piece->GetOwningPlayerSlot() == PlayerSlot)
					{
						PlanningPiece = Piece;
						break;
					}
				}
				if (!PlanningPiece)
				{
					break;
				}
				FVector Direction = -PlanningPiece->GetActorLocation();
				Direction.Z = 0.0f;
				LockKickoffShot(PlanningPiece, Direction.GetSafeNormal(), 0.72f, true);
			}
			// Allow the normal arrival presentation to finish before committing
			// preview input; an early attempt is correctly rejected by gameplay.
		}, 2.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickAutoStart")))
	{
		StartSelectedMatch();
	}

	PrepareGuide();
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickCaptureFrame")))
	{
		float CaptureDelaySeconds = 2.0f;
		FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureDelaySeconds="), CaptureDelaySeconds);
		int32 CaptureFrames = 1;
		FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureFrames="), CaptureFrames);
		int32 CaptureFPS = 0;
		FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureFPS="), CaptureFPS);
		FString SequenceUserDir;
		const bool bIsolatedSequence = CaptureFPS > 0 && FParse::Value(FCommandLine::Get(), TEXT("UserDir="), SequenceUserDir)
			&& FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(SequenceUserDir), FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/UICaptures")));
		const float CaptureInterval = bIsolatedSequence ? 1.f / FMath::Clamp(CaptureFPS, 1, 60) : .125f;
		if (bIsolatedSequence)
		{
			FApp::SetUseFixedTimeStep(true);
			FApp::SetFixedDeltaTime(CaptureInterval);
		}
		const auto FramesLeft = MakeShared<int32>(FMath::Clamp(CaptureFrames, 1, bIsolatedSequence ? (bWalkGuide ? 5400 : 600) : 32));
		const TWeakObjectPtr<AFlickGameMode> WeakThis(this);
		const auto CaptureTimer = MakeShared<FTimerHandle>();
		FTimerManagerTimerParameters CaptureParameters;
		CaptureParameters.bLoop = true;
		// Screenshot encoding can stall a frame; timer catch-up must not request
		// several shots of that same frame and silently coalesce the requests.
		CaptureParameters.bMaxOncePerFrame = true;
		CaptureParameters.FirstDelay = FMath::Clamp(CaptureDelaySeconds, 1.0f, bWalkGuide ? 180.0f : 30.0f);
		GetWorldTimerManager().SetTimer(*CaptureTimer, [WeakThis, FramesLeft, CaptureTimer]()
		{
			AFlickGameMode* FlickGameMode = WeakThis.Get();
			if (!FlickGameMode)
			{
				return;
			}
			if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(FlickGameMode, 0))
			{
				PlayerController->ConsoleCommand(TEXT("Shot showui"));
			}
			if (--*FramesLeft > 0) return;
			FlickGameMode->GetWorldTimerManager().ClearTimer(*CaptureTimer);

			FTimerHandle QuitTimer;
			FlickGameMode->GetWorldTimerManager().SetTimer(QuitTimer, [WeakThis]()
			{
				if (AFlickGameMode* ValidGameMode = WeakThis.Get())
				{
					ValidGameMode->QuitGame();
				}
			}, 1.0f, false);
		}, CaptureInterval, CaptureParameters);
	}

	int32 CameraViewPreview = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("FlickCameraView="), CameraViewPreview) && CameraPawn)
	{
		CameraPawn->SetGameplayViewIndex(CameraViewPreview, true);
	}
	float CaptureOrbit = 0.f;
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickCaptureFrame")) && CameraPawn)
	{
		FTimerHandle PuckComparisonTimer;
		GetWorldTimerManager().SetTimer(PuckComparisonTimer, [this]()
		{
			float Elevation = 0.f;
			if (FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureElevation="), Elevation) && FMath::IsFinite(Elevation))
				CameraPawn->SetGameplayElevation(Elevation);
			int32 ZoomSteps = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureZoomSteps="), ZoomSteps))
				for (int32 Step = 0; Step < FMath::Min(FMath::Abs(ZoomSteps), 16); ++Step) CameraPawn->AdjustGameplayZoom(FMath::Sign(ZoomSteps));
			int32 State = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("FlickCapturePuckState="), State))
				for (AFlickPiece* Piece : Pieces) if (IsValid(Piece))
				{
					Piece->SetSelected(State == 1);
					Piece->SetHovered(State == 2);
				}
			int32 ReplayClass = INDEX_NONE;
			if (FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureReplayClass="), ReplayClass))
			{
				for (AFlickPiece* Piece : Pieces)
					if (IsValid(Piece) && Piece->GetTeam() == EFlickTeam::Player1 && static_cast<int32>(Piece->GetArchetype()) == ReplayClass)
					{
						CameraPawn->BeginCinematicReplay(Piece->GetActorLocation(), Piece->GetTeam());
						CameraPawn->UpdateCinematicReplay(Piece->GetActorLocation(), .5f, 0.f);
						break;
					}
			}
			float Exposure = 0.f;
			if (FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureExposure="), Exposure) && FMath::IsFinite(Exposure))
				if (UCameraComponent* View = CameraPawn->FindComponentByClass<UCameraComponent>())
					View->PostProcessSettings.AutoExposureBias = FMath::Clamp(Exposure, -2.f, 2.f);
		}, 1.1f, false);
	}
	int32 CapturePuckSkin = INDEX_NONE;
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickCaptureFrame"))
		&& FParse::Value(FCommandLine::Get(), TEXT("FlickCapturePuckSkin="), CapturePuckSkin)
		&& CapturePuckSkin >= 0 && CapturePuckSkin <= FlickCosmeticCatalog::MidnightOpsSkin)
	{
		const auto ApplyCaptureSkin = [this, CapturePuckSkin]()
		{
			for (AFlickPiece* Piece : Pieces)
			{
				if (!IsValid(Piece)) continue;
				const int32 Category = FlickCosmeticCatalog::PuckCategoryStart + static_cast<int32>(Piece->GetArchetype());
				if (FlickCosmeticCatalog::GetItems(Category).IsValidIndex(CapturePuckSkin)) Piece->SetPuckSkin(CapturePuckSkin);
			}
		};
		ApplyCaptureSkin();
		// Apply again after local cosmetic synchronization, only in this QA profile.
		FTimerHandle CaptureSkinTimer;
		GetWorldTimerManager().SetTimer(CaptureSkinTimer, FTimerDelegate::CreateLambda(ApplyCaptureSkin), 1.f, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickCaptureFrame")) && CameraPawn
		&& FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureOrbit="), CaptureOrbit)
		&& FMath::IsFinite(CaptureOrbit) && CameraPawn->GameplayOrbitDegreesPerSecond > UE_SMALL_NUMBER)
	{
		// Capture-only: exercise the real orbit without changing saved camera settings.
		CaptureOrbit = FMath::Clamp(CaptureOrbit, -180.f, 180.f);
		CameraPawn->RotateGameplayOrbit(FMath::Sign(CaptureOrbit),
			FMath::Abs(CaptureOrbit) / (CameraPawn->GameplayOrbitDegreesPerSecond * 1.5f), 1.f);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickPuckDetailPreview")) && CameraPawn)
	{
		// Isolated art QA: frame a real match piece, with its normal mesh,
		// materials and puck lighting. No studio actor or gameplay changes.
		FTimerHandle PuckDetailTimer;
		GetWorldTimerManager().SetTimer(PuckDetailTimer, [this]()
		{
			for (AFlickPiece* Piece : Pieces)
			{
				if (!IsValid(Piece) || Piece->GetTeam() != EFlickTeam::Player1
					|| Piece->GetArchetype() != EFlickPieceArchetype::Standard) continue;
				float Elevation = 32.f, Orbit = 0.f, Distance = .9f;
				FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureElevation="), Elevation);
				FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureOrbit="), Orbit);
				FParse::Value(FCommandLine::Get(), TEXT("FlickCaptureDistance="), Distance);
				if (!FMath::IsFinite(Elevation) || !FMath::IsFinite(Orbit) || !FMath::IsFinite(Distance)) return;
				const float Pitch = FMath::DegreesToRadians(FMath::Clamp(Elevation, 15.f, 75.f));
				const FVector Center = Piece->GetActorLocation();
				const FVector Offset = FVector(0.f, -FMath::Cos(Pitch), FMath::Sin(Pitch))
					.RotateAngleAxis(Orbit, FVector::UpVector) * (170.f * FMath::Clamp(Distance, .75f, 1.25f));
				CameraPawn->SetFreeCameraEnabled(true);
				CameraPawn->SetActorLocation(Center + Offset);
				CameraPawn->SetActorRotation((-Offset).Rotation());
				break;
			}
		}, 1.5f, false);
	}
	const bool bBobWellPreview = FParse::Param(FCommandLine::Get(), TEXT("FlickBobWellPreview"));
	if ((bBobWellPreview || FParse::Param(FCommandLine::Get(), TEXT("FlickBobGalleryPreview"))) && CameraPawn)
	{
		FTimerHandle ViewTimer;
		GetWorldTimerManager().SetTimer(ViewTimer, [this,bBobWellPreview]()
		{
			if (!BobArenaActor || !CameraPawn) return;
			const FVector Target = bBobWellPreview ? BobArenaActor->GetPocketWorldLocation(3)
				: BobArenaActor->GetActorLocation() + FVector(0,1930,ArenaSurfaceZ + 140);
			const FVector Eye = bBobWellPreview ? Target + FVector(-175,-158,174)
				: Target + FVector(180,-2440,68);
			CameraPawn->SetFreeCameraEnabled(true);
			CameraPawn->SetActorLocation(Eye);
			CameraPawn->SetActorRotation((Target-Eye).Rotation());
		}, 1.f, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickBobStrikerPreview")) && CameraPawn)
	{
		// Close-up visual QA uses the actual BOB striker, not a separate mock mesh.
		FTimerHandle StrikerPreviewTimer;
		GetWorldTimerManager().SetTimer(StrikerPreviewTimer, [this]()
		{
			AFlickPiece* Striker = GetBobStriker(EFlickTeam::Player1);
			if (!Striker || !CameraPawn) return;
			int32 Skin = 0;
			FParse::Value(FCommandLine::Get(), TEXT("FlickBobStrikerSkin="), Skin);
			Striker->SetPuckSkin(FMath::Clamp(Skin, 0, FlickCosmeticCatalog::MidnightOpsSkin));
			const FVector Center = Striker->GetActorLocation();
			const FVector Position = Center + FVector(0, -115, 100);
			CameraPawn->SetFreeCameraEnabled(true);
			CameraPawn->SetActorLocation(Position);
			CameraPawn->SetActorRotation((Center - Position).Rotation());
		}, 1.0f, false);
	}
	const bool bGalleryPreview = FParse::Param(FCommandLine::Get(), TEXT("FlickGalleryPreview"));
	const bool bStadiumStepPreview = bGalleryPreview || FParse::Param(FCommandLine::Get(), TEXT("FlickStadiumStepPreview"));
	if ((FParse::Param(FCommandLine::Get(), TEXT("FlickSwitchRimPreview")) || bStadiumStepPreview) && CameraPawn && TestArenaActor)
	{
		// Close-up render fixture for rim artifacts that full-board captures miss.
		FTimerHandle CloseupTimer;
		GetWorldTimerManager().SetTimer(CloseupTimer, [this, CameraViewPreview, bStadiumStepPreview, bGalleryPreview]()
		{
			if (!CameraPawn || !TestArenaActor) return;
			for (AFlickPiece* Piece : Pieces) if (Piece) Piece->SetActorHiddenInGame(true);
			FVector Center = TestArenaActor->GetSwitchWorldCenter(0);
			FVector Position = Center + FVector(0.f, -150.f, 24.f).RotateAngleAxis(CameraViewPreview * 90.f, FVector::UpVector);
			if (bStadiumStepPreview)
			{
				const float Scale = TestArenaActor->GetRadius() / 650.f;
				const FVector Radial = FVector::ForwardVector.RotateAngleAxis(15.5f + CameraViewPreview * 90.f, FVector::UpVector);
				const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Radial);
				Center = TestArenaActor->GetActorLocation() + Radial * (1367.f * Scale)
					+ FVector(0.f, 0.f, TestArenaActor->GetSurfaceZ() + 5.f * Scale);
				Position = Center + (-Radial * 220.f + Tangent * 160.f + FVector(0.f, 0.f, 150.f)) * Scale;
				if (bGalleryPreview)
				{
					const FVector Facing = FVector::ForwardVector.RotateAngleAxis(45.f + CameraViewPreview * 90.f, FVector::UpVector);
					Center = TestArenaActor->GetActorLocation() + Facing * (1462.f * Scale)
						+ FVector(0.f, 0.f, TestArenaActor->GetSurfaceZ() + 152.f * Scale);
					Position = Center - (Facing * 955.f + FVector(0.f, 0.f, 84.f)) * Scale;
				}
			}
			CameraPawn->SetFreeCameraEnabled(true);
			CameraPawn->SetActorLocation(Position);
			CameraPawn->SetActorRotation((Center + FVector(0.f, 0.f, 3.f) - Position).Rotation());
		}, 1.f, false);
	}
#endif

	TryStartNetworkMatch();

#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickNetworkSmokeTest")))
	{
		FTimerHandle NetworkSmokeTimer;
		GetWorldTimerManager().SetTimer(NetworkSmokeTimer, [this]()
		{
			const AFlickGameState* State = GetFlickGameState();
			const bool bPassed = State
				&& State->Player1ShotsTaken > 0
				&& State->Player2ShotsTaken > 0
				&& State->MatchPhase != EFlickMatchPhase::KickoffPlanning;
			UE_LOG(
				LogFlick,
				Log,
				TEXT("NETWORK_MULTIPLAYER_SMOKE_TEST %s: P1Shots=%d P2Shots=%d Phase=%d"),
				bPassed ? TEXT("PASS") : TEXT("FAIL"),
				State ? State->Player1ShotsTaken : -1,
				State ? State->Player2ShotsTaken : -1,
				State ? static_cast<int32>(State->MatchPhase) : -1);
			ReturnToNetworkLobby();
			const AFlickGameState* LobbyState = GetFlickGameState();
			const AFlickPlayerState* Player1 = GetLobbyPlayer(EFlickTeam::Player1);
			const AFlickPlayerState* Player2 = GetLobbyPlayer(EFlickTeam::Player2);
			const bool bReturnedToLobby = LobbyState
				&& LobbyState->bNetworkLobbyActive
				&& LobbyState->MatchPhase == EFlickMatchPhase::WaitingToStart
				&& Player1 && !Player1->IsLobbyReady()
				&& Player2 && !Player2->IsLobbyReady();
			UE_LOG(LogFlick, Log, TEXT("NETWORK_RETURN_TO_LOBBY_SMOKE_TEST %s"), bReturnedToLobby ? TEXT("PASS") : TEXT("FAIL"));
			FTimerHandle QuitTimer;
			GetWorldTimerManager().SetTimer(QuitTimer, [this]() { QuitGame(); }, 1.0f, false);
		}, 24.0f, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickMatchmakingSmokeTest")))
	{
		FTimerHandle MatchmakingSmokeTimer;
		GetWorldTimerManager().SetTimer(MatchmakingSmokeTimer, [this]()
		{
			AFlickGameState* State = GetFlickGameState();
			const bool bStartedAuthoritatively = State
				&& State->bMatchmakingLobby
				&& !State->bNetworkLobbyActive
				&& !State->MatchId.IsEmpty()
				&& State->MatchPhase != EFlickMatchPhase::WaitingToStart;
			if (bStartedAuthoritatively)
			{
				State->CompleteMatchByForfeit(EFlickTeam::Player2);
				DispatchRankedMatchResults();
			}
			const bool bResultFinalized = State
				&& State->bMatchResultFinalized
				&& State->bMatchEndedByForfeit
				&& State->WinnerTeam == EFlickTeam::Player1
				&& State->FinalMatchOutcome == EFlickMatchOutcome::Player1Wins
				&& State->MatchCompletedUnixTime > 0;
			UE_LOG(
				LogFlick,
				Log,
				TEXT("MATCHMAKING_LIFECYCLE_SMOKE_TEST %s: started=%d result=%d id=%s"),
				bStartedAuthoritatively && bResultFinalized ? TEXT("PASS") : TEXT("FAIL"),
				bStartedAuthoritatively ? 1 : 0,
				bResultFinalized ? 1 : 0,
				State ? *State->MatchId : TEXT("NONE"));
			QuitGame();
		}, 18.0f, false);
	}
#endif
}

void AFlickGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	const FString CoordinatorAccountForAdmission = IncomingCoordinatorAccountIds.FindRef(NewPlayer);
	const FString CoordinatorReservationForAdmission = IncomingCoordinatorReservations.FindRef(NewPlayer);
	const bool bHasCoordinatorAdmission = !CoordinatorMatchId.IsEmpty()
		&& !CoordinatorAccountForAdmission.IsEmpty()
		&& !CoordinatorReservationForAdmission.IsEmpty();
	if (AFlickPlayerState* FlickPlayerState = NewPlayer ? NewPlayer->GetPlayerState<AFlickPlayerState>() : nullptr)
	{
		const FString IncomingPartyId = IncomingPartyIds.FindRef(NewPlayer);
		const int32 IncomingPartySlot = IncomingPartySlots.FindRef(NewPlayer);
		const int32 IncomingPartySize = IncomingPartySizes.FindRef(NewPlayer);
		const bool bIncomingPartyLeader = IncomingPartyLeaders.FindRef(NewPlayer);
		const int32 IncomingRankedRating = IncomingRankedRatings.Contains(NewPlayer)
			? IncomingRankedRatings.FindRef(NewPlayer)
			: RankedQueueRating;
		IncomingPartyIds.Remove(NewPlayer);
		IncomingPartySlots.Remove(NewPlayer);
		IncomingPartySizes.Remove(NewPlayer);
		IncomingPartyLeaders.Remove(NewPlayer);
		IncomingRankedRatings.Remove(NewPlayer);
		IncomingCoordinatorAccountIds.Remove(NewPlayer);
		IncomingCoordinatorReservations.Remove(NewPlayer);
		IncomingCoordinatorTeams.Remove(NewPlayer);
		IncomingCoordinatorSlots.Remove(NewPlayer);
		if (bRankedRequested)
		{
			PlayerRankedRatings.Add(NewPlayer, IncomingRankedRating);
		}
		EFlickTeam AssignedTeam = EFlickTeam::None;
		int32 AssignedPlayerSlot = INDEX_NONE;
		bool bPremadeAdmissionRejected = false;
		if (!bPartyRequested)
		{
			if (bHasCoordinatorAdmission)
			{
				AssignedTeam = EFlickTeam::None;
				AssignedPlayerSlot = INDEX_NONE;
			}
			else if (!IncomingPartyId.IsEmpty())
			{
				FlickPlayerState->SetPartyIdentity(
					IncomingPartyId,
					bIncomingPartyLeader,
					IncomingPartySlot);
				bPremadeAdmissionRejected = !FindPremadeTeamAndSlot(
					IncomingPartyId,
					IncomingPartySlot,
					IncomingPartySize,
					AssignedTeam,
					AssignedPlayerSlot);
			}
			else
			{
				const FString RejoiningPlayerId = GetPlayerOnlineId(FlickPlayerState);
				const EFlickTeam* ReservedTeam = DisconnectedPlayerTeams.Find(RejoiningPlayerId);
				const int32* ReservedSlot = DisconnectedPlayerSlots.Find(RejoiningPlayerId);
				if (ReservedTeam && ReservedSlot && !GetLobbyPlayer(*ReservedTeam, *ReservedSlot))
				{
					AssignedTeam = *ReservedTeam;
					AssignedPlayerSlot = *ReservedSlot;
					DisconnectedPlayerTeams.Remove(RejoiningPlayerId);
					DisconnectedPlayerSlots.Remove(RejoiningPlayerId);
					UE_LOG(LogFlick, Log, TEXT("Restored returning player to team %d slot %d"), GetTeamNumber(AssignedTeam), AssignedPlayerSlot + 1);
				}
				else
				{
					FindAvailableTeamAndSlot(NewPlayer, AssignedTeam, AssignedPlayerSlot);
				}
			}
		}
		FlickPlayerState->SetTeam(AssignedTeam);
		FlickPlayerState->SetTeamPlayerSlot(AssignedPlayerSlot);
		// Public matchmaking does not ask for a second ready confirmation.
		// Coordinator admissions become ready after reservation verification.
		FlickPlayerState->SetLobbyReady(bMatchmakingRequested && !bHasCoordinatorAdmission);
		FString PlayerName;
		IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
		const IOnlineIdentityPtr Identity = OnlineSubsystem ? OnlineSubsystem->GetIdentityInterface() : nullptr;
		const FUniqueNetIdRepl& UniqueId = FlickPlayerState->GetUniqueId();
		if (Identity.IsValid() && UniqueId.IsValid())
		{
			PlayerName = Identity->GetPlayerNickname(*UniqueId.GetUniqueNetId());
		}
		if (PlayerName.IsEmpty())
		{
			PlayerName = bPartyRequested
				? FString::Printf(TEXT("Party Member %d"), GetPartyMemberCount())
				: AssignedTeam == EFlickTeam::None ? TEXT("Spectator")
				: FString::Printf(TEXT("Team %d Player %d"), GetTeamNumber(AssignedTeam), AssignedPlayerSlot + 1);
		}
		FlickPlayerState->SetPlayerName(PlayerName);
		if (bPartyRequested)
		{
			int32 PartySlot = 0;
			while (PartySlot < FlickMaximumPartyMembers && GetPartyMember(PartySlot))
			{
				++PartySlot;
			}
			bool bHasLeader = false;
			if (const AFlickGameState* State = GetFlickGameState())
			{
				for (const APlayerState* StatePlayer : State->PlayerArray)
				{
					const AFlickPlayerState* PartyPlayer = Cast<AFlickPlayerState>(StatePlayer);
					bHasLeader |= PartyPlayer && PartyPlayer != FlickPlayerState && PartyPlayer->IsPartyLeader();
				}
			}
			UFlickSessionSubsystem* Sessions = GetFlickSessionSubsystem();
			FString PartyId = Sessions ? Sessions->GetPersistentPartyId() : FString();
			if (PartyId.IsEmpty())
			{
				PartyId = ActivePartyId;
			}
			if (PartyId.IsEmpty() && !IncomingPartyId.IsEmpty())
			{
				PartyId = IncomingPartyId;
			}
			if (PartyId.IsEmpty())
			{
				PartyId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
			}
			ActivePartyId = PartyId;
			if (!IncomingPartyId.IsEmpty()
				&& IncomingPartyId == PartyId
				&& IncomingPartySlot >= 0
				&& IncomingPartySlot < FlickMaximumPartyMembers
				&& !GetPartyMember(IncomingPartySlot))
			{
				PartySlot = IncomingPartySlot;
			}
			const int32 NewPartySize = FMath::Clamp(GetPartyMemberCount() + 1, 1, FlickMaximumPartyMembers);
			FlickPlayerState->SetPartyIdentity(PartyId, !bHasLeader, FMath::Clamp(PartySlot, 0, FlickMaximumPartyMembers - 1));
			if (AFlickPlayerController* FlickController = Cast<AFlickPlayerController>(NewPlayer))
			{
				FlickController->SetPersistentPartyIdentityFromServer(
					PartyId,
					FMath::Clamp(PartySlot, 0, FlickMaximumPartyMembers - 1),
					NewPartySize,
					!bHasLeader);
			}
			const FString RejoiningPlayerId = GetPlayerOnlineId(FlickPlayerState);
			if (bPrivateMatchActive)
			{
				if (const TArray<int32>* ReservedPrivateSlots = DisconnectedPrivateControlledSlots.Find(RejoiningPlayerId))
				{
					FlickPlayerState->SetPrivateControlledSlots(*ReservedPrivateSlots);
					DisconnectedPrivateControlledSlots.Remove(RejoiningPlayerId);
					RefreshPrivatePrimaryAssignments();
					UE_LOG(LogFlick, Log, TEXT("Restored private-match controls for returning player %s"), *PlayerName);
				}
			}
			if (!bHasLeader)
			{
				const FString LeaderId = GetPlayerOnlineId(FlickPlayerState);
				if (AFlickGameState* State = GetFlickGameState())
				{
					State->SetPartyState(true, LeaderId, FlickMaximumPartyMembers);
				}
			}
		}
		else if (!IncomingPartyId.IsEmpty())
		{
			if (AFlickPlayerController* FlickController = Cast<AFlickPlayerController>(NewPlayer))
			{
				FlickController->SetPersistentPartyIdentityFromServer(
					IncomingPartyId,
					IncomingPartySlot,
					IncomingPartySize,
					bIncomingPartyLeader);
				if (bPremadeAdmissionRejected)
				{
					UE_LOG(
						LogFlick,
						Warning,
						TEXT("PARTY_MATCH_HANDOFF_REJECTED: no team has %d contiguous slot(s) for party %s"),
						IncomingPartySize,
						*IncomingPartyId);
					FlickController->BeginPartyRestoreFromServer(bIncomingPartyLeader);
				}
			}
		}
		if (bPartyRequested)
		{
			UE_LOG(LogFlick, Log, TEXT("Party member %s joined"), *PlayerName);
			SynchronizePartyState();
			if (bPrivateMatchSetupActive)
			{
				AutoAssignPrivateMatchSlots();
				PushPrivateMatchState();
			}
		}
		else
		{
			UE_LOG(
				LogFlick,
				Log,
				TEXT("Network player joined and was assigned to %s slot %d"),
				*GetTeamDisplayName(AssignedTeam),
				AssignedPlayerSlot + 1);
		}

		if (const AFlickGameState* State = GetFlickGameState())
		{
			for (APlayerState* StatePlayer : State->PlayerArray)
			{
				AFlickPlayerState* OtherState = Cast<AFlickPlayerState>(StatePlayer);
				if (!OtherState || OtherState == FlickPlayerState)
				{
					continue;
				}
				const FString NewId = GetPlayerOnlineId(FlickPlayerState);
				const FString OtherId = GetPlayerOnlineId(OtherState);
				if (AFlickPlayerController* OtherController = Cast<AFlickPlayerController>(OtherState->GetOwner()))
				{
					OtherController->RecordRecentPlayer(NewId, PlayerName);
				}
				if (AFlickPlayerController* JoiningController = Cast<AFlickPlayerController>(NewPlayer))
				{
					JoiningController->RecordRecentPlayer(OtherId, OtherState->GetPlayerName());
				}
			}
		}
	}
	if (!bPartyRequested)
	{
		if (bHasCoordinatorAdmission)
		{
			VerifyCoordinatorReservation(NewPlayer, CoordinatorAccountForAdmission, CoordinatorReservationForAdmission);
		}
		else if (bRankedRequested)
		{
			if (AFlickPlayerState* RankedPlayerState = NewPlayer
				? NewPlayer->GetPlayerState<AFlickPlayerState>()
				: nullptr)
			{
				RankedPlayerState->SetRankedIdentity(false, FlickRankRules::DefaultRating);
			}
			if (UFlickRankedBackendSubsystem* Backend = GetFlickRankedBackendSubsystem())
			{
				if (Backend->IsRemoteAuthorityEnabled())
				{
					if (AFlickPlayerController* FlickController = Cast<AFlickPlayerController>(NewPlayer))
					{
						FlickController->RequestRankedAuthenticationFromServer(
							FString::Printf(TEXT("WebAPI:%s"), *Backend->GetSteamTicketAudience()));
					}
				}
				else
				{
					SubmitRankedAuthentication(NewPlayer, FString());
				}
			}
		}
		TryStartNetworkMatch();
	}
}

void AFlickGameMode::Logout(AController* Exiting)
{
	// DemoNetDriver destroys this internal spectator when recording finishes.
	// It never occupied a room seat, so its cleanup must not reset the lobby,
	// change rematch state, or count as a participant disconnect/forfeit.
	if (Cast<AFlickReplayController>(Exiting))
	{
		Super::Logout(Exiting);
		return;
	}
	AFlickPlayerState* ExitingState = Exiting ? Exiting->GetPlayerState<AFlickPlayerState>() : nullptr;
	if (AFlickGameState* State = GetFlickGameState(); State && State->bSeriesComplete && ExitingState)
	{
		State->RematchVotes.Remove(ExitingState);
		if (!bPrivateMatchActive) State->RematchStatus = TEXT("A player left. Return to the menu to find another match.");
		State->ForceNetUpdate();
	}
	const FString ExitingAccountId = GetPlayerOnlineId(ExitingState);
	const EFlickTeam ExitingTeam = ExitingState ? ExitingState->GetTeam() : EFlickTeam::None;
	const bool bMatchmakingForfeit = bNetworkMatchRequested
		&& bMatchmakingRequested
		&& bNetworkMatchStarted
		&& ExitingState
		&& ExitingState->GetTeam() != EFlickTeam::None
		&& (!GetFlickGameState() || !GetFlickGameState()->bMatchResultFinalized);
	const bool bCoordinatorReconnectGrace = bMatchmakingForfeit && !CoordinatorMatchId.IsEmpty();
	const bool bLeaderLeft = ExitingState && ExitingState->IsPartyLeader();
	if (bPrivateMatchActive && ExitingState && !ExitingAccountId.IsEmpty())
	{
		DisconnectedPrivateControlledSlots.Add(
			ExitingAccountId,
			ExitingState->GetPrivateControlledSlots());
	}
	const int32 RemainingPartyMembers = bPartyRequested
		? FMath::Max(0, GetPartyMemberCount() - (ExitingState ? 1 : 0))
		: 0;
	if (bPartyRequested)
	{
		if (bLeaderLeft)
		{
			AFlickPlayerState* NewLeader = nullptr;
			if (AFlickGameState* State = GetFlickGameState())
			{
				for (APlayerState* StatePlayer : State->PlayerArray)
				{
					AFlickPlayerState* Candidate = Cast<AFlickPlayerState>(StatePlayer);
					if (Candidate && Candidate != ExitingState
						&& (!NewLeader || Candidate->GetPartySlot() < NewLeader->GetPartySlot()))
					{
						NewLeader = Candidate;
					}
				}
				if (NewLeader)
				{
					NewLeader->SetPartyRole(true, NewLeader->GetPartySlot());
					State->SetPartyState(
						true,
						GetPlayerOnlineId(NewLeader),
						FlickMaximumPartyMembers);
				}
			}
		}
		Super::Logout(Exiting);
		SynchronizePartyState();
		if (bPrivateMatchActive && !ExitingAccountId.IsEmpty())
		{
			FTimerHandle PrivateReconnectTimer;
			GetWorldTimerManager().SetTimer(
				PrivateReconnectTimer,
				[this, ExitingAccountId]()
				{
					if (DisconnectedPrivateControlledSlots.Remove(ExitingAccountId) > 0)
					{
						UE_LOG(LogFlick, Log, TEXT("Private-match reconnect reservation expired for %s"), *ExitingAccountId);
					}
				},
				PrivateMatchReconnectGraceSeconds,
				false);
		}
		UE_LOG(LogFlick, Log, TEXT("Party member disconnected; %d member(s) remain"), RemainingPartyMembers);
		return;
	}
	if (bNetworkMatchRequested && ExitingState && ExitingState->GetTeam() != EFlickTeam::None)
	{
		const FString PlayerId = GetPlayerOnlineId(ExitingState);
		if (!PlayerId.IsEmpty())
		{
			DisconnectedPlayerTeams.Add(PlayerId, ExitingState->GetTeam());
			DisconnectedPlayerSlots.Add(PlayerId, ExitingState->GetTeamPlayerSlot());
		}
	}
	VerifiedCoordinatorPlayers.Remove(Cast<APlayerController>(Exiting));
	if (bMatchmakingForfeit && !bCoordinatorReconnectGrace)
	{
		FinalizeDisconnectedPlayerForfeit(ExitingState);
	}
	PlayerRankedRatings.Remove(Cast<APlayerController>(Exiting));
	Super::Logout(Exiting);
	if (bNetworkMatchRequested)
	{
		if (bCoordinatorReconnectGrace)
		{
			const float GraceSeconds = GetFlickMatchmakingCoordinatorSubsystem()
				? GetFlickMatchmakingCoordinatorSubsystem()->GetReconnectGraceSeconds()
				: 45.0f;
			FTimerHandle ReconnectGraceTimer;
			GetWorldTimerManager().SetTimer(
				ReconnectGraceTimer,
				[this, ExitingAccountId, ExitingTeam]()
				{
					if (!DisconnectedPlayerTeams.Contains(ExitingAccountId))
					{
						return;
					}
					FinalizeDisconnectedTeamForfeit(ExitingTeam);
					bNetworkMatchStarted = false;
					UE_LOG(
						LogFlick,
						Warning,
						TEXT("COORDINATOR_RECONNECT_EXPIRED: account=%s team=%d"),
						*ExitingAccountId,
						GetTeamNumber(ExitingTeam));
				},
				GraceSeconds,
				false);
			UE_LOG(
				LogFlick,
				Warning,
				TEXT("COORDINATOR_RECONNECT_WINDOW: account=%s seconds=%.0f"),
				*ExitingAccountId,
				GraceSeconds);
			return;
		}
		if (bMatchmakingForfeit)
		{
			bNetworkMatchStarted = false;
			FrontendScreen = EFlickFrontendScreen::Playing;
			UE_LOG(
				LogFlick,
				Warning,
				TEXT("%s_MATCH_FORFEIT: disconnected player's team forfeited the active match"),
				bRankedRequested ? TEXT("RANKED") : TEXT("CASUAL"));
			return;
		}
		bNetworkMatchStarted = false;
		FrontendScreen = EFlickFrontendScreen::NetworkLobby;
		ResetLobbyReadiness();
		if (AFlickGameState* FlickGameState = GetFlickGameState())
		{
			FlickGameState->SetMatchPhase(EFlickMatchPhase::WaitingToStart);
			FlickGameState->SetNetworkLobbyState(true, SelectedMatchVariant);
		}
		if (bMatchmakingRequested && bMatchmakingLobbyLocked)
		{
			bMatchmakingLobbyLocked = false;
			MatchmakingQueueElapsed = 0.0f;
			MatchFoundConfirmationElapsed = 0.0f;
			if (UFlickSessionSubsystem* Sessions = GetFlickSessionSubsystem())
			{
				Sessions->ReopenMatchmakingLobby();
			}
			if (AFlickGameState* State = GetFlickGameState())
			{
				UpdateReplicatedMatchmakingState(false);
			}
		}
		UE_LOG(LogFlick, Warning, TEXT("Network session returned to the lobby because a player disconnected"));
	}
}

void AFlickGameMode::Tick(const float DeltaSeconds)
{
	if (GetWorld()->IsPlayingReplay()) return;
	Super::Tick(DeltaSeconds);
	if (UFlickGameInstance* Instance = GetFlickGameInstance(); Instance && Instance->bPostMatchQueuePending
		&& FrontendScreen == EFlickFrontendScreen::MainMenu && !bNetworkMatchStarted
		&& GetNetMode() != NM_Client && GetNetMode() != NM_DedicatedServer)
	{
		const UFlickSessionSubsystem* Sessions = GetFlickSessionSubsystem();
		const EFlickSessionState SessionState = Sessions ? Sessions->GetState() : EFlickSessionState::Idle;
		// Party restoration/session teardown is asynchronous; wait until it is ready.
		if (SessionState == EFlickSessionState::Idle || SessionState == EFlickSessionState::Error
			|| (Sessions && Sessions->IsPartySession() && SessionState == EFlickSessionState::InSession))
		{
			Instance->bPostMatchQueuePending = false;
			SelectMatchVariant(Instance->PostMatchQueueVariant);
			SetMatchmakingPlayersPerTeam(Instance->PostMatchQueueTeamSize);
			SetRankedQueueSelected(Instance->bPostMatchQueueRanked);
			UE_LOG(LogFlick, Log, TEXT("POST_MATCH_REQUEUE: variant=%d teamSize=%d ranked=%d"),
				static_cast<int32>(Instance->PostMatchQueueVariant), Instance->PostMatchQueueTeamSize, Instance->bPostMatchQueueRanked);
			StartSelectedMatchmaking();
			if (bMatchmakingRequested && !bMatchmakingLobbyLocked)
			{
				FrontendScreen = EFlickFrontendScreen::MainMenu;
				SetCameraForFrontend();
			}
		}
	}
	UpdateMainMenuPresentation();
	UpdateLockerPreview(DeltaSeconds);

	AFlickGameState* FlickGameState = GetFlickGameState();
	if (IsNetworkLobby()
		&& bMatchmakingRequested
		&& FlickGameState
		&& !FlickGameState->bMatchmakingTimedOut
		&& (GetLobbyPlayerCount(EFlickTeam::Player1) < CurrentPlayersPerTeam
			|| GetLobbyPlayerCount(EFlickTeam::Player2) < CurrentPlayersPerTeam))
	{
		MatchmakingQueueElapsed += DeltaSeconds;
		if (MatchmakingQueueElapsed >= MatchmakingTimeoutSeconds)
		{
			UpdateReplicatedMatchmakingState(true);
			UE_LOG(
				LogFlick,
				Warning,
				TEXT("%s_QUEUE_TIMEOUT: no complete roster after %.0f seconds"),
				bRankedRequested ? TEXT("RANKED") : TEXT("CASUAL"),
				MatchmakingQueueElapsed);
		}
	}
	if (IsNetworkLobby()
		&& bMatchmakingRequested
		&& bMatchmakingLobbyLocked
		&& !bNetworkMatchStarted
		&& FlickGameState
		&& !FlickGameState->bMatchmakingTimedOut)
	{
		MatchFoundConfirmationElapsed += DeltaSeconds;
		if (MatchFoundConfirmationElapsed >= MatchFoundConfirmationTimeoutSeconds)
		{
			UpdateReplicatedMatchmakingState(true);
			UE_LOG(LogFlick, Warning, TEXT("MATCH_CONFIRMATION_TIMEOUT: players did not ready within %.0f seconds"), MatchFoundConfirmationElapsed);
		}
	}
	UpdateInitialClassSelectionTimer(DeltaSeconds);
	UpdateNetworkClassSelectionTimer();
	UpdatePrivateMatchAssignment();
	UpdatePuckArrival();
	UpdateRoundAdvanceTimer();
	// Rendering comparisons must not change formations when a slower capture
	// reaches the shot deadline before a faster one. Keep the real physics,
	// arrivals, rendering and other ticks; suppress only automated shot input.
#if !UE_BUILD_SHIPPING
	static const bool bPerformancePreview = FParse::Param(FCommandLine::Get(), TEXT("FlickPerformancePreview"));
	// Optional repeatable GPU load on the settled benchmark board. No shots or eliminations.
	static const bool bPreviewFX = bPerformancePreview && FParse::Param(FCommandLine::Get(), TEXT("FlickEffectStress"));
	if (bPreviewFX && FrontendScreen == EFlickFrontendScreen::Playing && GetNetMode() == NM_Standalone
		&& FMath::Fmod(GetWorld()->GetTimeSeconds(), 2.f) < DeltaSeconds)
	{
		constexpr int32 Styles[] = {4, 5, 7, 3, 12, 6};
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector Center((I%3-1)*300, I<3 ? -145 : 145, ArenaSurfaceZ + 6.f);
			SpawnWorldFeedback(Center, FLinearColor::White, I<3 ? EFlickFeedbackKind::Spawn :
				EFlickFeedbackKind::Elimination, 1.f, FVector::ZeroVector, Styles[I]);
		}
	}
#else
	constexpr bool bPerformancePreview = false;
#endif
	if (!bPerformancePreview)
	{
		UpdateShotClock();
		UpdateTrainingBot(DeltaSeconds);
	}
	UpdateTutorial(DeltaSeconds);
	if (bCinematicReplayActive)
	{
		UpdateCinematicRoundReplay(DeltaSeconds);
		return;
	}
	if (FrontendScreen != EFlickFrontendScreen::Playing
		|| !FlickGameState
		|| FlickGameState->MatchPhase != EFlickMatchPhase::ResolvingPhysics)
	{
		return;
	}

	TrackTestArenaControlZones(DeltaSeconds);
	ResolutionElapsed += DeltaSeconds;
	if (IsBobMode())
	{
		UpdateBobPieceStability();
		UpdateBobPockets();
	}
	else
	{
		UpdateClassicPieceStability();
		UpdateEliminations();
	}
	CaptureRoundReplayFrame();

	if (AreActivePiecesSettled())
	{
		SettledElapsed += DeltaSeconds;
	}
	else
	{
		SettledElapsed = 0.0f;
	}

	if (SettledElapsed >= SettledDuration)
	{
		FinishPhysicsResolution(false);
		return;
	}

	if (ResolutionElapsed >= MaximumResolutionDuration
		&& (!TestArenaActor || (!TestArenaActor->HasMovingDividers() && !TestArenaActor->HasPiecesOnDividerCrowns(Pieces)))
		&& ApplyResolutionTimeoutCleanup())
	{
		FinishPhysicsResolution(true);
	}
}
