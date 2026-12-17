#include "Game/FlickPracticeComponent.h"
#include "Game/FlickGameModePrivate.h"
#include "Game/FlickReplaySubsystem.h"
#include "Engine/DemoNetDriver.h"
#include "Core/FlickCosmeticCatalog.h"
#include "Core/FlickVisualSettings.h"
#include "Engine/OverlapResult.h"

using namespace FlickGameModePrivate;

void AFlickGameMode::BeginResolutionTracking(
	const EFlickTeam ShootingTeam,
	const bool bSimultaneousShot,
	AFlickPiece* ShotPiece)
{
	if (bCinematicReplayActive)
	{
		FinishCinematicRoundReplay(false);
	}
	RoundReplayFrames.Reset();
	ReplayShotSetups.Reset();
	for (const auto& Event : ReplayEffectEvents) if (Event.Playback.IsValid()) Event.Playback->Destroy();
	ReplayEffectEvents.Reset();
	LastReplayCaptureTime = -100.0f;
	bReplayPlayedForResolution = false;
	ResolutionElapsed = 0.0f;
	AchievementTracker->BeginResolution();
	BobPocketPreviousLocations.Reset();
	BobPocketEnteredPieces.Reset();
	if (IsBobMode())
		for (const AFlickPiece* Piece : Pieces)
			if (IsValid(Piece) && Piece->IsActive())
				BobPocketPreviousLocations.Add(Piece->GetPieceId(), Piece->GetActorLocation());
	ResolutionPlayer1Eliminated = 0;
	ResolutionPlayer2Eliminated = 0;
	ResolutionImpactCount = 0;
	ResolutionShootingTeam = ShootingTeam;
	bResolutionWasSimultaneous = bSimultaneousShot;
	ResolutionShotPieceId = ShotPiece ? ShotPiece->GetPieceId() : INDEX_NONE;
	ResolutionShotStart = ShotPiece
		? FVector2D(ShotPiece->GetActorLocation().X, ShotPiece->GetActorLocation().Y)
		: FVector2D::ZeroVector;
	ResolutionActivatedSwitchMask = 0;
	ResolutionNewlyRaisedDividerMask = 0;
	ResolutionInitialPieceLocations.Reset();
	ResolutionContactDepths.Reset();
	ResolutionDirectContactPieceIds.Reset();
	ResolutionEliminatedPieceIds.Reset();
	ResolutionDividerContactPieceIds.Reset();
	ResolutionNewDividerContactPieceIds.Reset();
	ResolutionFirstImpactTimes.Reset();
	ResolutionFirstOpponentImpactTimes.Reset();
	ResolutionEliminationTimes.Reset();
	ReplayPrimaryFocusPieceId = INDEX_NONE;
	ReplayKnockoutFocusPieceId = INDEX_NONE;
	ReplayFocusSwitchSourceTime = TNumericLimits<float>::Max();
	if (AFlickGameState* FlickGameState = GetFlickGameState())
	{
		bResolutionBuzzerRelease = !bSimultaneousShot
			&& FlickGameState->bShotClockActive
			&& FlickGameState->GetShotClockTimeRemaining() <= BuzzerBeaterTimeThreshold;
		FlickGameState->ClearDramaticEvent();
	}
	else
	{
		bResolutionBuzzerRelease = false;
	}
	for (const AFlickPiece* Piece : Pieces)
	{
		if (Piece && IsValid(Piece) && Piece->IsActive())
		{
			const FVector Location = Piece->GetActorLocation();
			ResolutionInitialPieceLocations.Add(Piece->GetPieceId(), FVector2D(Location.X, Location.Y));
		}
	}
	if (ResolutionShotPieceId != INDEX_NONE)
	{
		ResolutionContactDepths.Add(ResolutionShotPieceId, 0);
	}
	CaptureRoundReplayFrame(true);
}

float AFlickGameMode::GetCinematicReplayProgress() const
{
	return CinematicReplayPlaybackDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(CinematicReplayElapsed / CinematicReplayPlaybackDuration, 0.0f, 1.0f)
		: 0.0f;
}

bool AFlickGameMode::IsCinematicReplayPullbackActive() const
{
	return bCinematicReplayActive && CinematicReplayElapsed < (CinematicReplayPlaybackDuration - CinematicReplayMotionDuration);
}

float AFlickGameMode::GetCinematicReplayPullbackAlpha() const
{
	if (!bCinematicReplayActive)
	{
		return 0.0f;
	}
	if (!IsCinematicReplayPullbackActive())
	{
		return 1.0f;
	}
	const float BuildDuration = FMath::Max((CinematicReplayPlaybackDuration - CinematicReplayMotionDuration) * 0.7f, 0.01f);
	const float Alpha = FMath::Clamp(CinematicReplayElapsed / BuildDuration, 0.0f, 1.0f);
	return Alpha * Alpha * (3.0f - 2.0f * Alpha);
}

const AFlickPiece* AFlickGameMode::GetCinematicReplayShotPiece(const int32 ShotIndex) const
{
	return ReplayShotSetups.IsValidIndex(ShotIndex) ? ReplayShotSetups[ShotIndex].Piece.Get() : nullptr;
}

FVector AFlickGameMode::GetCinematicReplayShotDirection(const int32 ShotIndex) const
{
	return ReplayShotSetups.IsValidIndex(ShotIndex) ? ReplayShotSetups[ShotIndex].Direction : FVector::ZeroVector;
}

float AFlickGameMode::GetCinematicReplayShotPower(const int32 ShotIndex) const
{
	return ReplayShotSetups.IsValidIndex(ShotIndex) ? ReplayShotSetups[ShotIndex].Power : 0.0f;
}

void AFlickGameMode::CaptureTestArenaControlZones()
{
	if (bTestArenaMode && TestArenaActor && IsValid(TestArenaActor))
	{
		TestArenaActor->BeginControlZoneTracking(Pieces);
	}
}

void AFlickGameMode::TrackTestArenaControlZones(const float DeltaSeconds)
{
	if (bTestArenaMode && IsValid(TestArenaActor))
	{
		uint16 DeployedMechanisms = 0;
		const uint16 ActivatedSwitches = TestArenaActor->TrackControlZoneCrossings(Pieces, DeltaSeconds, DeployedMechanisms,
   [this](int32 PieceId)
   {
    for (const AFlickPiece* Piece : Pieces)
     if (Piece && Piece->GetPieceId() == PieceId)
      if (AFlickGameState* State = GetFlickGameState())
       { State->RecordPlayerSwitchActivation(Piece->GetTeam(), Piece->GetOwningPlayerSlot()); AchievementTracker->SwitchActivated(const_cast<AFlickPiece*>(Piece)); }
   });
		ResolutionActivatedSwitchMask |= ActivatedSwitches;
		for (int32 Index = 0; Index < TestArenaActor->GetMechanismCount(); ++Index)
		{
			const uint16 Bit = static_cast<uint16>(1 << Index);
			if (AudioDirector)
			{
				if ((ActivatedSwitches & Bit) != 0) AudioDirector->PlaySwitch(TestArenaActor->GetSwitchWorldCenter(Index));
				if ((DeployedMechanisms & Bit) != 0) AudioDirector->PlayDivider(TestArenaActor->GetDividerWorldCenter(Index));
			}
			if ((DeployedMechanisms & Bit) != 0 && TestArenaActor->IsDividerRaised(Index))
			{
				ResolutionNewlyRaisedDividerMask |= Bit;
			}
		}
	}
}

void AFlickGameMode::ResolveTestArenaControlZones()
{
	if (bTestArenaMode && IsValid(TestArenaActor))
	{
		TestArenaActor->CommitPendingControlZoneToggles(Pieces);
	}
}

void AFlickGameMode::CaptureRoundReplayFrame(const bool bForce)
{
	if ((!IsFreePlayTraining() && (!bTestArenaMode || !IsValid(TestArenaActor))) || bCinematicReplayActive)
	{
		return;
	}

	const float CaptureInterval = 1.0f / FMath::Max(ReplayCaptureRate, 1.0f);
	if (!bForce && ResolutionElapsed - LastReplayCaptureTime < CaptureInterval)
	{
		return;
	}
	if (bForce && !RoundReplayFrames.IsEmpty()
		&& FMath::IsNearlyEqual(RoundReplayFrames.Last().Time, ResolutionElapsed, KINDA_SMALL_NUMBER))
	{
		RoundReplayFrames.Pop(EAllowShrinking::No);
	}

	FFlickRoundReplayFrame& Frame = RoundReplayFrames.AddDefaulted_GetRef();
	Frame.Time = FMath::Max(0.0f, ResolutionElapsed);
	if (IsValid(TestArenaActor))
	{
		Frame.RaisedDividerMask = TestArenaActor->GetRaisedDividerMask();
		Frame.DividerLiftFractions = TestArenaActor->GetDividerLiftFractions();
	}
	Frame.Pieces.Reserve(Pieces.Num());
	for (AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece))
		{
			continue;
		}
		FFlickReplayPieceState& PieceState = Frame.Pieces.AddDefaulted_GetRef();
		PieceState.Piece = Piece;
		PieceState.Transform = Piece->GetActorTransform();
		PieceState.bVisible = Piece->IsActive();
	}
	LastReplayCaptureTime = Frame.Time;
}

void AFlickGameMode::BeginCinematicRoundReplay(const EFlickMatchOutcome Outcome)
{
	if ((!bTrainingShotReplay && (!bTestArenaMode || !IsValid(TestArenaActor))) || bCinematicReplayActive || bReplayPlayedForResolution
		|| RoundReplayFrames.Num() < 2
		|| (Outcome != EFlickMatchOutcome::Player1Wins && Outcome != EFlickMatchOutcome::Player2Wins))
	{
		return;
	}

	// Do not put a presentation rewind inside the full-match recording.
	if (auto* Replays=GetGameInstance()?GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>():nullptr;Replays&&Replays->IsRecordingMatch())
		if(auto* Demo=GetWorld()->GetDemoNetDriver()) Demo->PauseRecording(true);
	const float FirstTime = RoundReplayFrames[0].Time;
	const float LastTime = RoundReplayFrames.Last().Time;
	CinematicReplaySourceStart = FirstTime;
	CinematicReplaySourceDuration = FMath::Max(LastTime - FirstTime, 0.01f);
	const int32 TrainingStyle = bTrainingShotReplay ? FlickVisualSettings::GetTrainingReplayStyle() : 0;
	const float MotionRate = TrainingStyle == 1 ? .42f : TrainingStyle == 2 ? .85f : ReplaySlowMotionRate;
	const float MaximumDuration = TrainingStyle == 1 ? 12.f : ReplayMaximumPlaybackDuration;
	const float Pullback = TrainingStyle == 1 ? 2.4f : TrainingStyle == 2 ? .65f : ReplayPullbackDuration;
	CinematicReplayMotionDuration = FMath::Clamp(
		CinematicReplaySourceDuration / FMath::Clamp(MotionRate, 0.25f, 1.0f),
		1.25f,
		FMath::Max(MaximumDuration, 2.0f));
	CinematicReplayPlaybackDuration = Pullback + CinematicReplayMotionDuration;
	CinematicReplayElapsed = 0.0f;
	PendingReplayOutcome = Outcome;
	bCinematicReplayActive = true;
	bReplayPlayedForResolution = true;
	bReplayLaunchCuePlayed = false;
	const EFlickTeam WinningTeam = Outcome == EFlickMatchOutcome::Player1Wins
		? EFlickTeam::Player1 : EFlickTeam::Player2;
	const EFlickTeam LosingTeam = GetOpposingTeam(WinningTeam);
	ReplayPrimaryFocusPieceId = ResolutionShotPieceId;
	if (ReplayPrimaryFocusPieceId == INDEX_NONE)
	{
		const FFlickReplayShotSetup* WinningShot = ReplayShotSetups.FindByPredicate([WinningTeam](const FFlickReplayShotSetup& Shot)
		{
			return Shot.Piece.IsValid() && Shot.Piece->GetTeam() == WinningTeam;
		});
		if (!WinningShot && !ReplayShotSetups.IsEmpty())
		{
			WinningShot = &ReplayShotSetups[0];
		}
		ReplayPrimaryFocusPieceId = WinningShot && WinningShot->Piece.IsValid()
			? WinningShot->Piece->GetPieceId() : INDEX_NONE;
	}

	float LatestLosingElimination = -1.0f;
	for (const AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || Piece->GetTeam() != LosingTeam
			|| !ResolutionEliminatedPieceIds.Contains(Piece->GetPieceId()))
		{
			continue;
		}
		const float EliminationTime = ResolutionEliminationTimes.FindRef(Piece->GetPieceId());
		if (EliminationTime >= LatestLosingElimination)
		{
			LatestLosingElimination = EliminationTime;
			ReplayKnockoutFocusPieceId = Piece->GetPieceId();
		}
	}

	const FFlickReplayShotSetup* SelfKnockoutShot = ReplayShotSetups.FindByPredicate([this, LosingTeam](const FFlickReplayShotSetup& Shot)
	{
		if (!Shot.Piece.IsValid() || Shot.Piece->GetTeam() != LosingTeam
			|| !ResolutionEliminatedPieceIds.Contains(Shot.Piece->GetPieceId()))
		{
			return false;
		}
		return !bResolutionWasSimultaneous
			|| !ResolutionFirstOpponentImpactTimes.Contains(Shot.Piece->GetPieceId());
	});
	if (SelfKnockoutShot && SelfKnockoutShot->Piece.IsValid())
	{
		ReplayPrimaryFocusPieceId = SelfKnockoutShot->Piece->GetPieceId();
	}

	const AFlickPiece* PrimaryPiece = nullptr;
	if (const TObjectPtr<AFlickPiece>* Entry = Pieces.FindByPredicate([this](const TObjectPtr<AFlickPiece>& Piece)
	{
		return Piece && Piece->GetPieceId() == ReplayPrimaryFocusPieceId;
	}))
	{
		PrimaryPiece = Entry->Get();
	}
	const bool bSelfKnockout = PrimaryPiece
		&& PrimaryPiece->GetTeam() == LosingTeam
		&& ResolutionEliminatedPieceIds.Contains(ReplayPrimaryFocusPieceId);
	if (bSelfKnockout)
	{
		ReplayKnockoutFocusPieceId = ReplayPrimaryFocusPieceId;
		ReplayFocusSwitchSourceTime = TNumericLimits<float>::Max();
	}
	else if (ReplayKnockoutFocusPieceId != INDEX_NONE
		&& ReplayKnockoutFocusPieceId != ReplayPrimaryFocusPieceId)
	{
		const float* FirstImpact = ResolutionFirstImpactTimes.Find(ReplayKnockoutFocusPieceId);
		ReplayFocusSwitchSourceTime = FirstImpact
			? *FirstImpact
			: FMath::Max(FirstTime, LatestLosingElimination - 0.25f);
		ReplayFocusSwitchSourceTime = FMath::Clamp(ReplayFocusSwitchSourceTime, FirstTime, LastTime);
	}

	for (AFlickPiece* Piece : Pieces)
	{
		if (Piece && IsValid(Piece))
		{
			Piece->BeginReplayPresentation();
		}
	}
	for (const auto& Event : ReplayEffectEvents)
		if (Event.LiveFeedback.IsValid()) Event.LiveFeedback->Destroy();
	if (IsValid(TestArenaActor)) TestArenaActor->BeginReplayPresentation();
	ApplyCinematicReplayTime(CinematicReplaySourceStart);

	FVector InitialFocus = ArenaActor ? ArenaActor->GetActorLocation() : FVector::ZeroVector;
	if (const FFlickReplayPieceState* ShotState = RoundReplayFrames[0].Pieces.FindByPredicate([this](const FFlickReplayPieceState& State)
	{
		return State.Piece.IsValid() && State.Piece->GetPieceId() == ReplayPrimaryFocusPieceId;
	}))
	{
		InitialFocus = ShotState->Transform.GetLocation();
	}
	const EFlickTeam ReplayTeam = ResolutionShootingTeam != EFlickTeam::None
		? ResolutionShootingTeam
		: Outcome == EFlickMatchOutcome::Player1Wins ? EFlickTeam::Player1 : EFlickTeam::Player2;
	if (AFlickGameState* State = GetFlickGameState())
	{
		++State->ReplaySerial;
		const FFlickReplayShotSetup* Launch = ReplayShotSetups.FindByPredicate([PrimaryPiece](const FFlickReplayShotSetup& Shot)
		{
			return PrimaryPiece && Shot.Piece.Get() == PrimaryPiece;
		});
		State->ReplayLaunchSpeedCmPerSecond = Launch ? Launch->SpeedCmPerSecond : 0.f;
		State->ReplaySkipVotes.Reset();
		State->bReplaySelfKnockout = bSelfKnockout;
		State->ReplayShootingTeam = ReplayTeam;
		State->ReplayShootingPlayerSlot = State->GetLastShootingPlayerSlot(ReplayTeam);
		for (const AFlickPiece* Piece : Pieces)
		{
			if (IsValid(Piece) && Piece->GetPieceId() == ReplayPrimaryFocusPieceId)
			{
				State->ReplayShootingTeam = Piece->GetTeam();
				State->ReplayShootingPlayerSlot = Piece->GetOwningPlayerSlot();
				break;
			}
		}
		State->ForceNetUpdate();
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AFlickPlayerController* Controller = Cast<AFlickPlayerController>(It->Get()))
		{
			Controller->BeginCinematicReplayFromServer(InitialFocus, ReplayTeam);
		}
	}
	if (AudioDirector)
	{
		AudioDirector->PlayReplayMusic(CinematicReplayPlaybackDuration, ReplayTeam);
	}
	ClearControllerAiming();
	PushHudEvent(bSelfKnockout ? TEXT("REPLAY  //  SELF-KNOCKOUT") : TEXT("REPLAY  //  ROUND-WINNING SHOT"), FLinearColor::White, CinematicReplayPlaybackDuration);
	UE_LOG(LogFlick, Log, TEXT("Test arena replay started: %.2f second pullback and %.2f seconds of shot playback"),
		(CinematicReplayPlaybackDuration - CinematicReplayMotionDuration), CinematicReplayMotionDuration);
	UE_LOG(LogFlick, Log, TEXT("Replay camera narrative: primary=%d knockout=%d switch=%.2f self_ko=%d"),
		ReplayPrimaryFocusPieceId,
		ReplayKnockoutFocusPieceId,
		ReplayFocusSwitchSourceTime,
		bSelfKnockout ? 1 : 0);
}

void AFlickGameMode::RequestReplaySkip(APlayerController* Player, const int32 ReplaySerial)
{
	AFlickGameState* State = GetFlickGameState();
	APlayerState* Voter = Player ? Player->PlayerState.Get() : nullptr;
	if (bCinematicReplayActive && State) State->RegisterReplaySkipVote(Voter, ReplaySerial);
}

void AFlickGameMode::UpdateCinematicRoundReplay(const float DeltaSeconds)
{
	if (!bCinematicReplayActive)
	{
		return;
	}

	CinematicReplayElapsed += FMath::Max(0.0f, DeltaSeconds);
	if (const AFlickGameState* State = GetFlickGameState())
	{
		if (State->HasReplaySkipConsensus())
		{
			FinishCinematicRoundReplay(true);
			return;
		}
	}
	if (CinematicReplayElapsed < (CinematicReplayPlaybackDuration - CinematicReplayMotionDuration))
	{
		ApplyCinematicReplayTime(CinematicReplaySourceStart);
	}
	else
	{
		if (!bReplayLaunchCuePlayed)
		{
			bReplayLaunchCuePlayed = true;
			if (AudioDirector)
			{
				for (const FFlickReplayShotSetup& ReplayShot : ReplayShotSetups)
				{
					if (const AFlickPiece* Piece = ReplayShot.Piece.Get())
					{
						AudioDirector->PlayLaunch(
							Piece->GetArchetype(),
							ReplayShot.Power,
							Piece->GetActorLocation() + FVector(0.0f, 0.0f, PieceThickness * 0.65f));
					}
				}
			}
		}
		const float MotionProgress = CinematicReplayMotionDuration > KINDA_SMALL_NUMBER
			? FMath::Clamp((CinematicReplayElapsed - (CinematicReplayPlaybackDuration - CinematicReplayMotionDuration)) / CinematicReplayMotionDuration, 0.0f, 1.0f)
			: 1.0f;
		ApplyCinematicReplayTime(CinematicReplaySourceStart + CinematicReplaySourceDuration * MotionProgress);
	}
	if (CinematicReplayElapsed >= CinematicReplayPlaybackDuration)
	{
		FinishCinematicRoundReplay(true);
	}
}

void AFlickGameMode::ApplyCinematicReplayTime(const float SourceTime)
{
	if (RoundReplayFrames.IsEmpty())
	{
		return;
	}

	int32 UpperIndex = 0;
	while (UpperIndex < RoundReplayFrames.Num() && RoundReplayFrames[UpperIndex].Time < SourceTime)
	{
		++UpperIndex;
	}
	UpperIndex = FMath::Clamp(UpperIndex, 0, RoundReplayFrames.Num() - 1);
	const int32 LowerIndex = FMath::Max(0, UpperIndex - 1);
	const FFlickRoundReplayFrame& LowerFrame = RoundReplayFrames[LowerIndex];
	const FFlickRoundReplayFrame& UpperFrame = RoundReplayFrames[UpperIndex];
	const float FrameSpan = UpperFrame.Time - LowerFrame.Time;
	const float Alpha = FrameSpan > KINDA_SMALL_NUMBER
		? FMath::Clamp((SourceTime - LowerFrame.Time) / FrameSpan, 0.0f, 1.0f)
		: 0.0f;

	const bool bFollowKnockout = ReplayKnockoutFocusPieceId != INDEX_NONE
		&& SourceTime >= ReplayFocusSwitchSourceTime;
	const int32 FocusPieceId = bFollowKnockout
		? ReplayKnockoutFocusPieceId
		: ReplayPrimaryFocusPieceId;
	FVector ReplayFocus = FVector::ZeroVector;
	FVector VisibleCenter = FVector::ZeroVector;
	int32 VisiblePieceCount = 0;
	bool bFoundFocusPiece = false;
	for (const FFlickReplayPieceState& LowerState : LowerFrame.Pieces)
	{
		AFlickPiece* Piece = LowerState.Piece.Get();
		if (!Piece || !IsValid(Piece))
		{
			continue;
		}
		const FFlickReplayPieceState* UpperState = UpperFrame.Pieces.FindByPredicate([Piece](const FFlickReplayPieceState& State)
		{
			return State.Piece.Get() == Piece;
		});
		const FTransform& EndTransform = UpperState ? UpperState->Transform : LowerState.Transform;
		FTransform BlendedTransform;
		BlendedTransform.Blend(LowerState.Transform, EndTransform, Alpha);
		bool bVisible = LowerState.bVisible;
		if (const float* EliminationTime = ResolutionEliminationTimes.Find(Piece->GetPieceId()))
		{
			bVisible = SourceTime < *EliminationTime;
		}
		Piece->SetReplayCosmeticTime(SourceTime);
		Piece->ApplyReplayPresentation(BlendedTransform, bVisible);
		if (Piece->GetPieceId() == FocusPieceId)
		{
			ReplayFocus = BlendedTransform.GetLocation();
			bFoundFocusPiece = true;
		}
		if (bVisible)
		{
			VisibleCenter += BlendedTransform.GetLocation();
			++VisiblePieceCount;
		}
	}

	// Reuse the original cosmetic event, not a fresh gameplay elimination.
	for (FFlickReplayEffectEvent& Event : ReplayEffectEvents)
	{
		if (SourceTime < Event.Time) continue;
		if (!Event.Playback.IsValid() && AreImpactEffectsEnabled())
		{
			AFlickWorldFeedback* Feedback = GetWorld()->SpawnActor<AFlickWorldFeedback>(
				AFlickWorldFeedback::StaticClass(), Event.Location, FRotator::ZeroRotator);
			if (Feedback)
			{
				Feedback->InitializeFeedback(Event.Kind, Event.Color, Event.Strength,
					Event.Direction, Event.Style, PuckArrivalDuration);
				Event.Playback = Feedback;
			}
		}
		if (Event.Playback.IsValid()) Event.Playback->SetReplayAge(SourceTime - Event.Time);
	}
	if (!bFoundFocusPiece && VisiblePieceCount > 0)
	{
		ReplayFocus = VisibleCenter / static_cast<float>(VisiblePieceCount);
	}
	else if (!bFoundFocusPiece)
	{
		ReplayFocus = ArenaActor ? ArenaActor->GetActorLocation() : FVector::ZeroVector;
	}
	ReplayFocus.Z = ArenaSurfaceZ + PieceThickness;
	if (TestArenaActor)
	{
		TArray<float> LiftFractions = LowerFrame.DividerLiftFractions;
		if (UpperFrame.DividerLiftFractions.Num() == LiftFractions.Num())
			for (int32 Index = 0; Index < LiftFractions.Num(); ++Index)
				LiftFractions[Index] = FMath::Lerp(LiftFractions[Index], UpperFrame.DividerLiftFractions[Index], Alpha);
		TestArenaActor->ApplyReplayDividerState(LowerFrame.RaisedDividerMask, LiftFractions);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AFlickPlayerController* Controller = Cast<AFlickPlayerController>(It->Get()))
		{
			Controller->UpdateCinematicReplayFromServer(
				ReplayFocus,
				GetCinematicReplayProgress(),
				GetCinematicReplayPullbackAlpha());
		}
	}
}

void AFlickGameMode::FinishCinematicRoundReplay(const bool bCompleteRound)
{
	if (!bCinematicReplayActive)
	{
		return;
	}

	const EFlickMatchOutcome CompletedOutcome = PendingReplayOutcome;
	for (AFlickPiece* Piece : Pieces)
	{
		if (Piece && IsValid(Piece))
		{
			Piece->EndReplayPresentation();
		}
	}
	if (TestArenaActor && IsValid(TestArenaActor))
	{
		TestArenaActor->EndReplayPresentation();
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AFlickPlayerController* Controller = Cast<AFlickPlayerController>(It->Get()))
		{
			Controller->EndCinematicReplayFromServer();
		}
	}
	if (AudioDirector)
	{
		AudioDirector->StopReplayMusic();
	}

	bCinematicReplayActive = false;
	if (auto* Replays=GetGameInstance()?GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>():nullptr;Replays&&Replays->IsRecordingMatch())
		if(auto* Demo=GetWorld()->GetDemoNetDriver()) Demo->PauseRecording(false);
	CinematicReplayElapsed = 0.0f;
	CinematicReplaySourceStart = 0.0f;
	CinematicReplaySourceDuration = 0.0f;
	CinematicReplayMotionDuration = 0.0f;
	CinematicReplayPlaybackDuration = 0.0f;
	PendingReplayOutcome = EFlickMatchOutcome::Continue;
	// A requested training replay returns to the settled board, without awarding
	// a round or consuming the recording / Undo snapshot.
	const bool bTrainingReplay = bTrainingShotReplay;
	bTrainingShotReplay = false;
	if (!bTrainingReplay)
	{
		RoundReplayFrames.Reset();
		ReplayShotSetups.Reset();
		for (const auto& Event : ReplayEffectEvents) if (Event.Playback.IsValid()) Event.Playback->Destroy();
		ReplayEffectEvents.Reset();
	}
	else
	{
		for (auto& Event : ReplayEffectEvents)
		{
			if (Event.Playback.IsValid()) Event.Playback->Destroy();
			Event.Playback.Reset();
		}
		bReplayPlayedForResolution = false;
	}
	bReplayLaunchCuePlayed = false;
	ReplayPrimaryFocusPieceId = INDEX_NONE;
	ReplayKnockoutFocusPieceId = INDEX_NONE;
	ReplayFocusSwitchSourceTime = TNumericLimits<float>::Max();
	if (bCompleteRound && !bTrainingReplay)
	{
		CompleteRoundForOutcome(CompletedOutcome);
	}
}

void AFlickGameMode::PresentDramaticResolutionEvent()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState || IsBobMode())
	{
		return;
	}

	const FFlickDramaticEventResult Result = EvaluateDramaticEvent(
		ResolutionPlayer1Eliminated,
		ResolutionPlayer2Eliminated,
		CountActivePieces(EFlickTeam::Player1),
		CountActivePieces(EFlickTeam::Player2),
		ResolutionImpactCount,
		DramaticChainImpactThreshold,
		ResolutionShootingTeam,
		bResolutionWasSimultaneous);
	if (!Result.IsValid())
	{
		return;
	}

	int32 BonusPoints = 0;
	TArray<EFlickTeam, TInlineAllocator<2>> AwardedTeams;
	switch (Result.Event)
	{
	case EFlickDramaticEvent::Trade:
		BonusPoints = TradeBonusPoints;
		AwardedTeams.Add(EFlickTeam::Player1);
		AwardedTeams.Add(EFlickTeam::Player2);
		break;
	case EFlickDramaticEvent::DoubleKnockout:
		BonusPoints = DoubleKnockoutBonusPoints;
		if (Result.HighlightedTeam != EFlickTeam::None)
		{
			AwardedTeams.Add(Result.HighlightedTeam);
		}
		break;
	case EFlickDramaticEvent::MultiKnockout:
		BonusPoints = MultiKnockoutBonusPerPuck * Result.Value;
		if (Result.HighlightedTeam == EFlickTeam::None)
		{
			AwardedTeams.Add(EFlickTeam::Player1);
			AwardedTeams.Add(EFlickTeam::Player2);
		}
		else
		{
			AwardedTeams.Add(Result.HighlightedTeam);
		}
		break;
	case EFlickDramaticEvent::LastPuckStanding:
		BonusPoints = LastPuckStandingBonusPoints;
		if (Result.HighlightedTeam != EFlickTeam::None)
		{
			AwardedTeams.Add(Result.HighlightedTeam);
		}
		break;
	case EFlickDramaticEvent::ChainReaction:
		BonusPoints = ChainReactionBonusPoints;
		if (Result.HighlightedTeam != EFlickTeam::None)
		{
			AwardedTeams.Add(Result.HighlightedTeam);
		}
		break;
	case EFlickDramaticEvent::SelfKnockout:
	case EFlickDramaticEvent::None:
	default:
		break;
	}

	BonusPoints = FMath::Max(0, BonusPoints);
	for (const EFlickTeam AwardedTeam : AwardedTeams)
	{
		const int32 PlayerSlot = FlickGameState->GetLastShootingPlayerSlot(AwardedTeam);
		if (Result.Event == EFlickDramaticEvent::DoubleKnockout)
		{
			FlickGameState->RecordPlayerDoubleKnockout(AwardedTeam, PlayerSlot);
		}
		FlickGameState->RecordPlayerBonus(
			AwardedTeam,
			PlayerSlot,
			BonusPoints);
	}

	FlickGameState->ShowDramaticEvent(
		Result.Event,
		Result.HighlightedTeam,
		Result.Value,
		ResolutionImpactCount,
		BonusPoints,
		DramaticEventDuration);
}

void AFlickGameMode::PresentShotAccolades()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState || IsBobMode() || bResolutionWasSimultaneous
		|| ResolutionShootingTeam == EFlickTeam::None || ResolutionShotPieceId == INDEX_NONE)
	{
		return;
	}

	const bool bShooterIsPlayer1 = ResolutionShootingTeam == EFlickTeam::Player1;
	const int32 OpponentEliminated = bShooterIsPlayer1
		? ResolutionPlayer2Eliminated : ResolutionPlayer1Eliminated;
	const int32 OwnEliminated = bShooterIsPlayer1
		? ResolutionPlayer1Eliminated : ResolutionPlayer2Eliminated;
	const EFlickTeam OpponentTeam = GetOpposingTeam(ResolutionShootingTeam);

	bool bDominoKnockout = false;
	bool bLongRangeKnockout = false;
	for (const AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || Piece->GetTeam() != OpponentTeam
			|| !ResolutionEliminatedPieceIds.Contains(Piece->GetPieceId()))
		{
			continue;
		}
		if (const int32* ContactDepth = ResolutionContactDepths.Find(Piece->GetPieceId()))
		{
			bDominoKnockout |= *ContactDepth >= 2
				&& !ResolutionDirectContactPieceIds.Contains(Piece->GetPieceId());
		}
		if (const FVector2D* InitialTargetLocation = ResolutionInitialPieceLocations.Find(Piece->GetPieceId()))
		{
			bLongRangeKnockout |= FVector2D::Distance(ResolutionShotStart, *InitialTargetLocation)
				>= LongRangeKnockoutDistance;
		}
	}

	bool bPrecisionStop = false;
	const TObjectPtr<AFlickPiece>* ShotPieceEntry = Pieces.FindByPredicate([this](const TObjectPtr<AFlickPiece>& Piece)
	{
		return Piece && Piece->GetPieceId() == ResolutionShotPieceId;
	});
	if (const AFlickPiece* ShotPiece = ShotPieceEntry ? ShotPieceEntry->Get() : nullptr)
	{
		if (IsValid(ShotPiece) && ShotPiece->IsActive())
		{
			const FVector ArenaLocation = ArenaActor ? ArenaActor->GetActorLocation() : FVector::ZeroVector;
			const float Radius = FVector2D::Distance(
				FVector2D(ShotPiece->GetActorLocation().X, ShotPiece->GetActorLocation().Y),
				FVector2D(ArenaLocation.X, ArenaLocation.Y));
			const float ActiveRadius = ArenaActor ? ArenaActor->GetRadius() : ArenaRadius;
			bPrecisionStop = Radius >= ActiveRadius * PrecisionStopMinimumRadiusFraction
				&& Radius <= ActiveRadius * PrecisionStopMaximumRadiusFraction;
		}
	}

	FFlickShotAccoladeContext Context;
	Context.OpponentEliminated = OpponentEliminated;
	Context.OwnEliminated = OwnEliminated;
	Context.OpponentRemaining = CountActivePieces(OpponentTeam);
	Context.OwnRemaining = CountActivePieces(ResolutionShootingTeam);
	Context.DirectlyContactedPucks = ResolutionDirectContactPieceIds.Num();
	Context.bSwitchActivated = ResolutionActivatedSwitchMask != 0;
	Context.bShotPieceHitDivider = ResolutionDividerContactPieceIds.Contains(ResolutionShotPieceId);
	Context.bNewDividerAffectedPlay = !ResolutionNewDividerContactPieceIds.IsEmpty();
	Context.bDominoKnockout = bDominoKnockout;
	Context.bLongRangeKnockout = bLongRangeKnockout;
	Context.bShotPieceSurvivedNearEdge = bPrecisionStop;
	Context.bBuzzerRelease = bResolutionBuzzerRelease;

	const int32 ShootingPlayerSlot = FlickGameState->GetLastShootingPlayerSlot(ResolutionShootingTeam);
	for (const EFlickAccolade Accolade : FlickAccoladeRules::EvaluateShot(Context))
	{
		const int32 BonusPoints = GetFlickAccoladeBonusPoints(Accolade);
		FlickGameState->RecordPlayerAccolade(
			ResolutionShootingTeam,
			ShootingPlayerSlot,
			Accolade,
			BonusPoints);
		FlickGameState->ShowAccolade(Accolade, ResolutionShootingTeam, BonusPoints);
	}
}

void AFlickGameMode::AwardFlawlessRound(const EFlickMatchOutcome Outcome)
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState || IsBobMode())
	{
		return;
	}
	const EFlickTeam WinningTeam = Outcome == EFlickMatchOutcome::Player1Wins
		? EFlickTeam::Player1
		: Outcome == EFlickMatchOutcome::Player2Wins ? EFlickTeam::Player2 : EFlickTeam::None;
	if (WinningTeam == EFlickTeam::None
		|| !FlickAccoladeRules::IsFlawlessRound(
			CountActivePieces(WinningTeam),
			CurrentStartingPiecesPerTeam))
	{
		return;
	}
	for (int32 PlayerSlot = 0; PlayerSlot < CurrentPlayersPerTeam; ++PlayerSlot)
	{
		FlickGameState->RecordPlayerAccolade(WinningTeam, PlayerSlot, EFlickAccolade::FlawlessRound);
	}
	FlickGameState->ShowAccolade(EFlickAccolade::FlawlessRound, WinningTeam);
}

void AFlickGameMode::UpdateEliminations()
{
	bool bAnyEliminated = false;
	for (AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive())
		{
			continue;
		}

		const FVector PieceLocation = Piece->GetActorLocation();
		const FVector ArenaLocation = ArenaActor ? ArenaActor->GetActorLocation() : FVector::ZeroVector;
		const float ActiveArenaRadius = ArenaActor ? ArenaActor->GetRadius() : ArenaRadius;
		const bool bBelowKillPlane = PieceLocation.Z <= KillZ;
		const bool bOutsideTabletop = ArenaActor && FlickModeRules::IsPieceOutsideCircularTabletop(
			PieceLocation,
			Piece->GetActorUpVector(),
			Piece->GetPieceRadius(),
			Piece->GetPieceThickness(),
			ArenaLocation,
			ActiveArenaRadius,
			ArenaSurfaceZ,
			KnockoutBoundsTolerance);
		if (bBelowKillPlane || bOutsideTabletop)
		{
			ResolutionEliminatedPieceIds.Add(Piece->GetPieceId());
			ResolutionEliminationTimes.FindOrAdd(Piece->GetPieceId()) = ResolutionElapsed;
			const EFlickTeam EliminatedTeam = Piece->GetTeam();
			if (EliminatedTeam == EFlickTeam::Player1)
			{
				++ResolutionPlayer1Eliminated;
			}
			else if (EliminatedTeam == EFlickTeam::Player2)
			{
				++ResolutionPlayer2Eliminated;
			}
			FVector EdgeDirection(
				PieceLocation.X - ArenaLocation.X,
				PieceLocation.Y - ArenaLocation.Y,
				0.0f);
			if (!EdgeDirection.Normalize())
			{
				EdgeDirection = FVector::ForwardVector;
			}
			const FVector FeedbackLocation = ArenaLocation
				+ EdgeDirection * (ActiveArenaRadius - 20.0f)
				+ FVector(0.0f, 0.0f, ArenaSurfaceZ + 22.0f - ArenaLocation.Z);

			SpawnWorldFeedback(
				FeedbackLocation,
				GetTeamColor(EliminatedTeam),
				EFlickFeedbackKind::Elimination,
				1.0f,
				EdgeDirection,
				Piece->GetPuckEffect(2));
			if (AFlickGameState* FlickGameState = GetFlickGameState())
			{
				FlickGameState->RecordElimination(EliminatedTeam);
				// Own losses belong to the shooter, including losses of a teammate's puck.
				if (!bResolvingKickoff && FlickGameState->LastShotTeam == EliminatedTeam)
					FlickGameState->RecordPlayerSelfKnockout(EliminatedTeam, FlickGameState->GetLastShootingPlayerSlot(EliminatedTeam));
				else if (bResolvingKickoff && !ResolutionFirstOpponentImpactTimes.Contains(Piece->GetPieceId()))
					FlickGameState->RecordPlayerSelfKnockout(EliminatedTeam, FlickGameState->GetLastShootingPlayerSlot(EliminatedTeam));
				const EFlickTeam CreditingTeam = GetOpposingTeam(EliminatedTeam);
				if ((bResolvingKickoff && ResolutionFirstOpponentImpactTimes.Contains(Piece->GetPieceId())) || FlickGameState->LastShotTeam == CreditingTeam)
				{
					FlickGameState->RecordPlayerKnockout(
						CreditingTeam,
						FlickGameState->GetLastShootingPlayerSlot(CreditingTeam));
					AchievementTracker->OpponentKnockedOut(Piece, CreditingTeam, FlickGameState->GetLastShootingPlayerSlot(CreditingTeam));
				}
			}
			PushHudEvent(
				FString::Printf(TEXT("PLAYER %d PUCK OUT"), GetTeamNumber(EliminatedTeam)),
				GetTeamColor(EliminatedTeam),
				2.2f);
			AddCameraFeedback(0.32f);
			AddControllerFeedback(0.78f, 0.24f);
			if (AudioDirector)
			{
				AudioDirector->PlayRingOut(FeedbackLocation);
			}
			Piece->Eliminate();
			bAnyEliminated = true;
		}
	}

	if (bAnyEliminated)
	{
		UpdateGameStateCounts();
	}
}

void AFlickGameMode::UpdateBobPockets()
{
	if (!BobArenaActor)
	{
		return;
	}

	bool bPocketedAnyPiece = false;
	for (AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive())
		{
			continue;
		}

		const FVector Location = Piece->GetActorLocation();
		const FVector* Previous = BobPocketPreviousLocations.Find(Piece->GetPieceId());
		const FVector Local = BobArenaActor->GetActorTransform().InverseTransformPosition(Location);
		// A lip bounce can return to play. A confirmed entry that continues below
		// the scoring depth remains a pocket even after drifting outside the well.
		if (Local.Z >= BobArenaActor->SurfaceZ)
			BobPocketEnteredPieces.Remove(Piece->GetPieceId());
		if (Previous && BobArenaActor->HasEnteredPocketOnPath(*Previous, Location))
			BobPocketEnteredPieces.Add(Piece->GetPieceId());
		const bool bCaptured = BobArenaActor->IsCapturedByPocketOnPath(
			Previous ? *Previous : Location, Location, Piece->GetPieceRadius())
			|| (BobPocketEnteredPieces.Contains(Piece->GetPieceId())
				&& Local.Z <= BobArenaActor->SurfaceZ - BobArenaActor->PocketCaptureDepth);
		BobPocketPreviousLocations.Add(Piece->GetPieceId(), Location);
		if (!bCaptured)
		{
			// An escaped puck is not a scored pocket or striker foul. Restore it
			// only after it is clearly below the playing bed; never cancel flight.
			const float OutsideExtent = BobArenaActor->BoardHalfExtent + Piece->GetPieceRadius();
			const bool bOutside = FMath::Abs(Local.X) > OutsideExtent || FMath::Abs(Local.Y) > OutsideExtent;
			const bool bOnStadiumFloor = bOutside && Local.Z < BobArenaActor->SurfaceZ - Piece->GetPieceThickness();
			const bool bBelowBoard = Local.Z < BobArenaActor->SurfaceZ
				- FMath::Max(BobArenaActor->BoardThickness * 1.5f, Piece->GetPieceThickness() * 4.f);
			if (bOnStadiumFloor || bBelowBoard || Location.Z < KillZ)
			{
				const FVector Recovery = FindBobRespawnLocation();
				ResetBobPieceAt(Piece, Piece->GetTeam(), Recovery, Piece->IsBobStriker());
				BobPocketPreviousLocations.Add(Piece->GetPieceId(), Recovery);
				BobPocketEnteredPieces.Remove(Piece->GetPieceId());
				UE_LOG(LogFlick, Warning, TEXT("BOB recovered escaped puck %d without awarding a pocket"), Piece->GetPieceId());
			}
			continue;
		}

		int32 AchievementPocket = 0;
		double NearestPocket = TNumericLimits<double>::Max();
		for (int32 I = 0; I < 4; ++I)
		{
			const double Distance = FVector::DistSquared2D(Location, BobArenaActor->GetPocketWorldLocation(I));
			if (Distance < NearestPocket) { NearestPocket = Distance; AchievementPocket = I; }
		}
		AchievementTracker->BobPocket(Piece, AchievementPocket);
		// Centre the existing cosmetic pulse on the well even after a glancing entry.
		const FVector PocketLocation = BobArenaActor->GetPocketWorldLocation(AchievementPocket) + FVector(0,0,6);
		if (Piece->IsBobStriker())
		{
			const bool bShooterPocketedOwnStriker = GetFlickGameState()
				&& GetFlickGameState()->CurrentTeam == Piece->GetTeam();
			if (bShooterPocketedOwnStriker)
				GetFlickGameState()->RecordPlayerSelfKnockout(Piece->GetTeam(), GetFlickGameState()->GetLastShootingPlayerSlot(Piece->GetTeam()));
			if (Piece->GetTeam() == EFlickTeam::Player1)
			{
				bPlayer1BobStrikerPocketed = true;
			}
			else if (Piece->GetTeam() == EFlickTeam::Player2)
			{
				bPlayer2BobStrikerPocketed = true;
			}
			PushHudEvent(
				bShooterPocketedOwnStriker
					? TEXT("STRIKER POCKETED  |  PENALTY")
					: FString::Printf(TEXT("PLAYER %d STRIKER RETURNED"), GetTeamNumber(Piece->GetTeam())),
				bShooterPocketedOwnStriker
					? FLinearColor(1.0f, 0.72f, 0.12f, 1.0f)
					: GetTeamColor(Piece->GetTeam()),
				2.4f);
		}
		else
		{
			const EFlickTeam ScoringTeam = Piece->GetTeam();
			if (AFlickGameState* FlickGameState = GetFlickGameState())
			{
				FlickGameState->RecordElimination(ScoringTeam);
				if (FlickGameState->LastShotTeam == ScoringTeam)
				{
					FlickGameState->RecordPlayerKnockout(
						ScoringTeam,
						FlickGameState->GetLastShootingPlayerSlot(ScoringTeam));
				}
			}
			PushHudEvent(
				FString::Printf(TEXT("PLAYER %d PUCK POCKETED"), GetTeamNumber(ScoringTeam)),
				GetTeamColor(ScoringTeam),
				2.0f);
		}

		SpawnWorldFeedback(
			PocketLocation,
			Piece->IsBobStriker() ? FLinearColor::White : GetTeamColor(Piece->GetTeam()),
			EFlickFeedbackKind::Elimination,
			0.82f,
			FVector::ZeroVector,
			Piece->GetPuckEffect(2));
		if (AudioDirector)
		{
			AudioDirector->PlayPocket(PocketLocation);
		}
		Piece->Eliminate();
		BobPocketEnteredPieces.Remove(Piece->GetPieceId());
		bPocketedAnyPiece = true;
	}

	if (bPocketedAnyPiece)
	{
		AddCameraFeedback(0.2f);
		AddControllerFeedback(0.55f, 0.2f);
		UpdateGameStateCounts();
	}
}

void AFlickGameMode::UpdateBobPieceStability()
{
	if (!BobArenaActor)
	{
		return;
	}

	for (AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive()
			|| Piece->GetLinearVelocity().Size() > BobSelfRightingMaxLinearSpeed
			|| Piece->GetAngularVelocityDegrees().Size() > BobSelfRightingMaxAngularSpeed
			|| !BobArenaActor->IsSafeForTabletopSelfRighting(
				Piece->GetActorLocation(),
				Piece->GetPieceRadius()))
		{
			continue;
		}

		UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Piece->GetRootComponent());
		// A resting coin can legitimately lean on its neighbours in the rack.
		// Waking it and forcing it flat every frame fights those contacts forever.
		if (!Body || !Body->IsAnyRigidBodyAwake()) continue;
		const FVector Up = Piece->GetActorUpVector().GetSafeNormal();
		const float Alignment = FMath::Abs(Up.Z);
		if (Alignment >= FMath::Cos(FMath::DegreesToRadians(BobSelfRightingMinimumTilt))) continue;
		// Reserve the full rotational envelope of BOTH coins, plus a small gap.
		// A narrow-phase overlap can alternate at each contact during rocking;
		// switching the assist on in those gaps keeps feeding energy into the rack.
		// Use the same published poses as the tilt check, rather than mixing an
		// interpolated pose with the async physics scene's query pose.
		const float Clearance = FMath::Sqrt(FMath::Square(Piece->GetPieceRadius())
			+ FMath::Square(Piece->GetPieceThickness() * .5f));
		const bool bNeighbourConstrainsRotation = Pieces.ContainsByPredicate([&](const AFlickPiece* Other)
		{
			if (!IsValid(Other) || Other == Piece || !Other->IsActive()) return false;
			const float OtherClearance = FMath::Sqrt(FMath::Square(Other->GetPieceRadius())
				+ FMath::Square(Other->GetPieceThickness() * .5f));
			return FVector::DistSquared(Piece->GetActorLocation(), Other->GetActorLocation())
				<= FMath::Square(Clearance + OtherClearance + FMath::Max(0.f, BobSelfRightingNeighbourClearance));
		});
		if (bNeighbourConstrainsRotation) continue;

		Piece->ApplyTabletopSelfRighting(
			BobSelfRightingTorque,
			BobSelfRightingDamping,
			BobSelfRightingMinimumTilt);
	}
}

bool AFlickGameMode::IsPieceSafeOnClassicTabletop(const AFlickPiece* Piece) const
{
	if (!Piece || !IsValid(Piece) || !Piece->IsActive() || !ArenaActor)
	{
		return false;
	}
	// A divider is legitimate support. Do not clamp its lift or flatten a resting puck through it.
	if (TestArenaActor && TestArenaActor->IsPieceNearRaisedDivider(Piece)) return false;
	const FVector ArenaLocation = ArenaActor->GetActorLocation();
	const FVector PieceLocation = Piece->GetActorLocation();
	const float SafeRadius = FMath::Max(
		0.0f,
		ArenaActor->GetRadius() - Piece->GetPieceRadius() * 1.35f);
	return FVector2D::DistSquared(
		FVector2D(PieceLocation.X, PieceLocation.Y),
		FVector2D(ArenaLocation.X, ArenaLocation.Y)) <= FMath::Square(SafeRadius)
		&& PieceLocation.Z >= ArenaSurfaceZ - Piece->GetPieceThickness();
}

void AFlickGameMode::UpdateClassicPieceStability()
{
	for (AFlickPiece* Piece : Pieces)
	{
		if (!IsPieceSafeOnClassicTabletop(Piece))
		{
			continue;
		}
		Piece->ApplyTabletopFlightContainment(
			ArenaSurfaceZ,
			TabletopMaximumUpwardSpeed,
			TabletopDownwardAcceleration);
		if (Piece->GetLinearVelocity().Size() <= BobSelfRightingMaxLinearSpeed
			&& Piece->GetAngularVelocityDegrees().Size() <= BobSelfRightingMaxAngularSpeed)
		{
			Piece->ApplyTabletopSelfRighting(
				TabletopSelfRightingTorque,
				TabletopSelfRightingDamping,
				TabletopSelfRightingMinimumTilt);
		}
	}
}

void AFlickGameMode::SettleClassicPiecesOnTabletop()
{
	for (AFlickPiece* Piece : Pieces)
	{
		if (IsPieceSafeOnClassicTabletop(Piece))
		{
			Piece->SettleFlatOnTabletop(ArenaSurfaceZ);
		}
	}
}

void AFlickGameMode::UpdateGameStateCounts() const
{
	if (AFlickGameState* FlickGameState = GetFlickGameState())
	{
		FlickGameState->SetActivePieceCounts(
			CountActivePieces(EFlickTeam::Player1),
			CountActivePieces(EFlickTeam::Player2));
	}
}

bool AFlickGameMode::HasRestingSupport(const AFlickPiece* Piece) const
{
	if (!Piece || !GetWorld()) return false;
	const FVector Up = Piece->GetActorUpVector().GetSafeNormal();
	const float Extent = Piece->GetPieceRadius() * FMath::Sqrt(FMath::Max(0.f, 1.f - Up.Z * Up.Z))
		+ Piece->GetPieceThickness() * .5f * FMath::Abs(Up.Z);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FlickRestingSupport), false, Piece);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByChannel(Hit, Piece->GetActorLocation(),
		Piece->GetActorLocation() - FVector(0, 0, Extent + KnockoutBoundsTolerance + 2.f), ECC_Visibility, Query)
		&& Hit.Component.IsValid() && Hit.Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
}

bool AFlickGameMode::AreActivePiecesSettled() const
{
	if (TestArenaActor && (TestArenaActor->HasMovingDividers() || TestArenaActor->HasPiecesOnDividerCrowns(Pieces))) return false;
	for (const AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive())
		{
			continue;
		}

		// An airborne puck is not settled at the apex, even if its speed is tiny.
		const FVector Up = Piece->GetActorUpVector().GetSafeNormal();
		const float VerticalExtent = Piece->GetPieceRadius() * FMath::Sqrt(FMath::Max(0.f, 1.f - Up.Z * Up.Z))
			+ Piece->GetPieceThickness() * .5f * FMath::Abs(Up.Z);
		if (Piece->GetLinearVelocity().Size() > SleepLinearVelocityThreshold
			|| Piece->GetAngularVelocityDegrees().Size() > SleepAngularVelocityThreshold
			|| (Piece->GetActorLocation().Z - VerticalExtent > ArenaSurfaceZ + KnockoutBoundsTolerance
				&& (!IsBobMode() || !HasRestingSupport(Piece))))
		{
			return false;
		}
	}
	return true;
}

bool AFlickGameMode::ApplyResolutionTimeoutCleanup()
{
	bool bHasMeaningfulMotion = false;
	for (AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive())
		{
			continue;
		}

		const float LinearSpeed = Piece->GetLinearVelocity().Size();
		const float AngularSpeed = Piece->GetAngularVelocityDegrees().Size();
		const FVector Up = Piece->GetActorUpVector().GetSafeNormal();
		const float VerticalExtent = Piece->GetPieceRadius() * FMath::Sqrt(FMath::Max(0.f, 1.f - Up.Z * Up.Z))
			+ Piece->GetPieceThickness() * .5f * FMath::Abs(Up.Z);
		if (LinearSpeed > SleepLinearVelocityThreshold * 6.0f || AngularSpeed > SleepAngularVelocityThreshold * 4.0f
			|| (Piece->GetActorLocation().Z - VerticalExtent > ArenaSurfaceZ + KnockoutBoundsTolerance
				&& (!IsBobMode() || !HasRestingSupport(Piece))))
		{
			bHasMeaningfulMotion = true;
			continue;
		}

		if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Piece->GetRootComponent()))
		{
			RootPrimitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
			RootPrimitive->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			RootPrimitive->PutRigidBodyToSleep();
		}
	}

	if (bHasMeaningfulMotion)
	{
		ResolutionElapsed = MaximumResolutionDuration * 0.5f;
		UE_LOG(LogFlick, Warning, TEXT("Resolution timeout reached, but at least one puck is still moving meaningfully. Extending resolution."));
		return false;
	}

	UE_LOG(LogFlick, Warning, TEXT("Resolution timeout cleanup used"));
	return true;
}

void AFlickGameMode::FinishPhysicsResolution(const bool bUsedTimeout)
{
	if (IsBobMode())
	{
		UpdateBobPockets();
	}
	else
	{
		UpdateEliminations();
		SettleClassicPiecesOnTabletop();
	}
	UpdateGameStateCounts();
	AchievementTracker->ResolutionFinished();
	PresentDramaticResolutionEvent();
	PresentShotAccolades();
	ResolveTestArenaControlZones();
	CaptureRoundReplayFrame(true);
	// Send the authority's final sleeping/resting transforms immediately. This
	// prevents a remote physics proxy from keeping a locally divergent tilt after
	// the server has already declared the shot settled.
	for (AFlickPiece* Piece : Pieces)
	{
		if (Piece && IsValid(Piece))
		{
			Piece->ForceNetUpdate();
		}
	}

	if (bLogPhysicsResolution)
	{
		UE_LOG(
			LogFlick,
			Log,
			TEXT("Physics resolved in %.2f s%s"),
			ResolutionElapsed,
			bUsedTimeout ? TEXT(" using timeout cleanup") : TEXT(""));
	}

	CheckWinOrAdvanceTurn();
}

void AFlickGameMode::CheckWinOrAdvanceTurn()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState)
	{
		return;
	}
	if (IsTutorialMode())
	{
		ResolveTutorialShot();
		return;
	}
	if (IsFreePlayTraining())
	{
		ResolveTrainingTurn();
		return;
	}
	if (IsBobMode())
	{
		ResolveBobTurn();
		return;
	}
	const bool bCompletedKickoff = bResolvingKickoff;
	bResolvingKickoff = false;

	const int32 Player1Count = CountActivePieces(EFlickTeam::Player1);
	const int32 Player2Count = CountActivePieces(EFlickTeam::Player2);
	FlickGameState->SetActivePieceCounts(Player1Count, Player2Count);

	const EFlickMatchOutcome Outcome = EvaluateMatchOutcome(Player1Count, Player2Count);
	switch (Outcome)
	{
	case EFlickMatchOutcome::Draw:
	case EFlickMatchOutcome::Player2Wins:
	case EFlickMatchOutcome::Player1Wins:
		if (bTestArenaMode && Outcome != EFlickMatchOutcome::Draw && !bReplayPlayedForResolution)
		{
			BeginCinematicRoundReplay(Outcome);
			if (bCinematicReplayActive)
			{
				return;
			}
		}
		CompleteRoundForOutcome(Outcome);
		return;
	case EFlickMatchOutcome::Continue:
	default:
		break;
	}

	// Kickoff submissions advance each team's planning cursor. Restore the round's
	// normal-turn seats before entering the interleaved blue/orange cycle.
	if (bCompletedKickoff)
	{
		Player1NextPlayerSlot = FlickTeamRules::GetRoundOpeningPlayerSlot(
			FlickGameState->RoundNumber, EFlickTeam::Player1, CurrentPlayersPerTeam);
		Player2NextPlayerSlot = FlickTeamRules::GetRoundOpeningPlayerSlot(
			FlickGameState->RoundNumber, EFlickTeam::Player2, CurrentPlayersPerTeam);
	}
	FlickGameState->SetCurrentTeam(bCompletedKickoff
		? FlickGameState->RoundStartingTeam
		: GetOpposingTeam(FlickGameState->CurrentTeam));
	ActivateNextPlayerForTeam(FlickGameState->CurrentTeam);
	FlickGameState->AdvanceTurn();
	FlickGameState->SetMatchPhase(EFlickMatchPhase::Aiming);
	SetCameraViewForTeam(FlickGameState->CurrentTeam);
	if (bCompletedKickoff)
	{
		PushHudEvent(
			TEXT("KICKOFF COMPLETE"),
			GetTeamColor(FlickGameState->CurrentTeam),
			1.5f);
	}
	if (AudioDirector)
	{
		AudioDirector->PlayTurn(FlickGameState->CurrentTeam);
	}
	ResolutionElapsed = 0.0f;
	SettledElapsed = 0.0f;

	UE_LOG(LogFlick, Log, TEXT("Turn changed to %s"), *GetTeamDisplayName(FlickGameState->CurrentTeam));
}

void AFlickGameMode::ResolveTrainingTurn()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState)
	{
		return;
	}

	if (bPlayer1BobStrikerPocketed)
	{
		ResetBobStrikerForTeam(EFlickTeam::Player1);
	}
	if (bPlayer2BobStrikerPocketed)
	{
		ResetBobStrikerForTeam(EFlickTeam::Player2);
	}
	bPlayer1BobStrikerPocketed = false;
	bPlayer2BobStrikerPocketed = false;
	bResolvingKickoff = false;
	for (int32 PieceIndex = Pieces.Num() - 1; PieceIndex >= 0; --PieceIndex)
	{
		AFlickPiece* Piece = Pieces[PieceIndex];
		if (Piece && IsValid(Piece))
		{
			continue;
		}
		if (Piece && IsValid(Piece))
		{
			Piece->Destroy();
		}
		Pieces.RemoveAtSwap(PieceIndex, 1, EAllowShrinking::No);
	}
	UpdateGameStateCounts();

	FlickGameState->AdvanceTurn();
	FlickGameState->SetCurrentTeam(EFlickTeam::Player1);
	ActivateNextPlayerForTeam(EFlickTeam::Player1);
	FlickGameState->SetMatchPhase(EFlickMatchPhase::Aiming);
	SetCameraViewForTeam(EFlickTeam::Player1);
	ResolutionElapsed = 0.0f;
	SettledElapsed = 0.0f;
	UE_LOG(LogFlick, Log, TEXT("Training shot resolved; Player 1 remains active"));
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickTrailerReplay")))
	{
		FTimerHandle Replay;
		GetWorldTimerManager().SetTimer(Replay, [this]() { ReplayTrainingShot(); }, .2f, false);
	}
#endif
}

void AFlickGameMode::CaptureTrainingResetSnapshot()
{
	if (!IsFreePlayTraining())
	{
		return;
	}

	TrainingResetSnapshot.Reset();
	for (const AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive())
		{
			continue;
		}

		FFlickTrainingPieceSnapshot& Snapshot = TrainingResetSnapshot.AddDefaulted_GetRef();
		Snapshot.Team = Piece->GetTeam();
		Snapshot.Archetype = Piece->GetArchetype();
		Snapshot.Location = Piece->GetActorLocation();
		Snapshot.PieceId = Piece->GetPieceId();
		Snapshot.OwningPlayerSlot = Piece->GetOwningPlayerSlot();
		Snapshot.bBobStriker = Piece->IsBobStriker();
		Snapshot.PuckSkin = Piece->GetPuckSkin();
	}
	bHasTrainingResetSnapshot = true;
	UE_LOG(LogFlick, Log, TEXT("Saved training reset setup with %d pucks"), TrainingResetSnapshot.Num());
}

void AFlickGameMode::RestoreTrainingResetSnapshot()
{
	if (!bTrainingMode || !bHasTrainingResetSnapshot)
	{
		return;
	}

	for (const FFlickTrainingPieceSnapshot& Snapshot : TrainingResetSnapshot)
	{
		AFlickPiece* Piece = SpawnPiece(
			Snapshot.Team,
			Snapshot.PieceId,
			Snapshot.Location,
			Snapshot.Archetype,
			Snapshot.bBobStriker,
			Snapshot.OwningPlayerSlot);
		if (!Piece)
		{
			continue;
		}
		Piece->SetPuckSkin(Snapshot.PuckSkin);
		if (Snapshot.bBobStriker)
		{
			if (Snapshot.Team == EFlickTeam::Player1)
			{
				Player1BobStriker = Piece;
			}
			else if (Snapshot.Team == EFlickTeam::Player2)
			{
				Player2BobStriker = Piece;
			}
		}
		if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Piece->GetRootComponent()))
		{
			Primitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Primitive->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			// Older saved setups may include the editor's former 3-unit air gap.
			// Let gravity establish contact rather than freezing restored pucks in air.
			Primitive->WakeRigidBody();
		}
	}
}

void AFlickGameMode::ResetTrainingBoard()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!bTrainingMode || !FlickGameState)
	{
		return;
	}

	ClearControllerAiming();
	DestroyPieces();
	if (bHasTrainingResetSnapshot)
	{
		RestoreTrainingResetSnapshot();
	}
	else
	{
		SpawnPieces();
		CaptureTrainingResetSnapshot();
	}
	ResolutionElapsed = 0.0f;
	SettledElapsed = 0.0f;
	LastImpactFeedbackTime = -100.0f;
	LastStrongImpactEventTime = -100.0f;
	Player1NextPlayerSlot = 0;
	Player2NextPlayerSlot = 0;
	FlickGameState->SetCurrentTeam(EFlickTeam::Player1);
	FlickGameState->SetCurrentTeamPlayerSlot(0);
	FlickGameState->SetMatchPhase(EFlickMatchPhase::Aiming);
	UpdateGameStateCounts();
	SetCameraViewForTeam(EFlickTeam::Player1);
	PushHudEvent(TEXT("TRAINING SETUP RESTORED"), FLinearColor(0.2f, 0.78f, 0.5f, 1.0f), 2.0f);
	UE_LOG(LogFlick, Log, TEXT("Training board reset to saved setup"));
}

void AFlickGameMode::ResolveBobTurn()
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState)
	{
		return;
	}

	const EFlickTeam ShootingTeam = FlickGameState->CurrentTeam;
	const bool bShootingStrikerPocketed = ShootingTeam == EFlickTeam::Player1
		? bPlayer1BobStrikerPocketed
		: bPlayer2BobStrikerPocketed;
	if (bShootingStrikerPocketed)
	{
		const bool bRestoredPuck = RestoreBobPenaltyPiece(ShootingTeam);
		PushHudEvent(
			bRestoredPuck ? TEXT("PENALTY  |  OWN PUCK RETURNED") : TEXT("PENALTY  |  TURN LOST"),
			FLinearColor(1.0f, 0.72f, 0.12f, 1.0f),
			2.2f);
	}
	if (bPlayer1BobStrikerPocketed)
	{
		ResetBobStrikerForTeam(EFlickTeam::Player1);
	}
	if (bPlayer2BobStrikerPocketed)
	{
		ResetBobStrikerForTeam(EFlickTeam::Player2);
	}
	bPlayer1BobStrikerPocketed = false;
	bPlayer2BobStrikerPocketed = false;
	UpdateGameStateCounts();

	const int32 Player1Remaining = CountActivePieces(EFlickTeam::Player1);
	const int32 Player2Remaining = CountActivePieces(EFlickTeam::Player2);
	const EFlickMatchOutcome Outcome = FlickBobRules::EvaluateOutcome(
		Player1Remaining,
		Player2Remaining,
		ShootingTeam);
	if (Outcome != EFlickMatchOutcome::Continue)
	{
		CompleteRoundForOutcome(Outcome);
		return;
	}

	FlickGameState->SetCurrentTeam(GetOpposingTeam(ShootingTeam));
	ActivateNextPlayerForTeam(FlickGameState->CurrentTeam);
	FlickGameState->AdvanceTurn();
	FlickGameState->SetMatchPhase(EFlickMatchPhase::Aiming);
	SetCameraViewForTeam(FlickGameState->CurrentTeam);
	PushHudEvent(
		FString::Printf(TEXT("PLAYER %d STRIKER ACTIVE"), GetTeamNumber(FlickGameState->CurrentTeam)),
		GetTeamColor(FlickGameState->CurrentTeam),
		1.6f);
	if (AudioDirector)
	{
		AudioDirector->PlayTurn(FlickGameState->CurrentTeam);
	}
	ResolutionElapsed = 0.0f;
	SettledElapsed = 0.0f;
	UE_LOG(
		LogFlick,
		Log,
		TEXT("BOB turn changed to %s. Both strikers remain at their settled positions."),
		*GetTeamDisplayName(FlickGameState->CurrentTeam));
}

void AFlickGameMode::CompleteRoundForOutcome(const EFlickMatchOutcome Outcome)
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState)
	{
		return;
	}
	if (!IsBobMode())
	{
		AwardFlawlessRound(Outcome);
		AwardRoundSurvivalPoints();
	}
	ResetShotClock();
	FlickGameState->CompleteRound(Outcome);
	AchievementTracker->RoundFinished();
	SetCameraViewForTeam(EFlickTeam::Player1, true);
	FlickGameState->SetRoundAdvanceTimerState(
		!FlickGameState->bSeriesComplete,
		RoundAdvanceTimeLimit);
	if (FlickGameState->bSeriesComplete)
	{
		const EFlickMatchOutcome FinalOutcome = FlickGameState->WinnerTeam == EFlickTeam::Player1
			? EFlickMatchOutcome::Player1Wins
			: FlickGameState->WinnerTeam == EFlickTeam::Player2
				? EFlickMatchOutcome::Player2Wins
				: EFlickMatchOutcome::Draw;
		FlickGameState->DecisiveShotTeam = bResolutionWasSimultaneous ? FlickGameState->ReplayShootingTeam : FlickGameState->LastShotTeam;
		FlickGameState->DecisiveShotPlayerSlot = FlickGameState->GetLastShootingPlayerSlot(FlickGameState->DecisiveShotTeam);
		// A simultaneous kickoff is a shared moment, not one player's decisive shot.
		FlickGameState->DecisiveShotTurn = bResolutionWasSimultaneous ? 0 : FlickGameState->TurnNumber;
		FlickGameState->bDecisiveShotSelfKnockout = !IsBobMode() && FlickGameState->DecisiveShotTeam != FlickGameState->WinnerTeam;
		FlickGameState->RematchDeadlineServerTime = CoordinatorMatchId.IsEmpty() ? 0.0f : FlickGameState->GetServerWorldTimeSeconds() + FMath::Clamp(PublicRematchTimeLimit, 5.0f, 80.0f);
		FlickGameState->FinalizeAuthoritativeMatch(FinalOutcome);
		DispatchRankedMatchResults();
		if (UFlickMatchmakingCoordinatorSubsystem* Coordinator = GetFlickMatchmakingCoordinatorSubsystem())
		{
			Coordinator->NotifyServerMatchComplete(FinalOutcome, false);
		}
		UE_LOG(
			LogFlick,
			Log,
			TEXT("AUTHORITATIVE_MATCH_RESULT: id=%s outcome=%d forfeit=0"),
			*FlickGameState->MatchId,
			static_cast<int32>(FinalOutcome));
	}
	if (AudioDirector)
	{
		AudioDirector->PlayRoundResult(
			FlickGameState->WinnerTeam,
			FlickGameState->bDraw,
			FlickGameState->bSeriesComplete);
	}
	if (FlickGameState->bDraw)
	{
		PushHudEvent(
			TEXT("ROUND DRAW"),
			FLinearColor(1.0f, 0.8f, 0.15f, 1.0f),
			3.0f);
	}
	else
	{
		const FString ResultMessage = IsBobMode()
			? FString::Printf(TEXT("PLAYER %d CLEARS BOB"), GetTeamNumber(FlickGameState->WinnerTeam))
			: FlickGameState->bSeriesComplete
				? FString::Printf(TEXT("PLAYER %d WINS THE MATCH"), GetTeamNumber(FlickGameState->WinnerTeam))
				: FString::Printf(TEXT("PLAYER %d TAKES ROUND %d"), GetTeamNumber(FlickGameState->WinnerTeam), FlickGameState->RoundNumber);
		PushHudEvent(ResultMessage, GetTeamColor(FlickGameState->WinnerTeam), 3.0f);
	}
	UE_LOG(
		LogFlick,
		Log,
		TEXT("%s complete. Rounds %d-%d, scoreboard %d-%d%s"),
		IsBobMode() ? TEXT("BOB board") : *FString::Printf(TEXT("Round %d"), FlickGameState->RoundNumber),
		FlickGameState->Player1RoundsWon,
		FlickGameState->Player2RoundsWon,
		FlickGameState->GetTeamScore(EFlickTeam::Player1),
		FlickGameState->GetTeamScore(EFlickTeam::Player2),
		FlickGameState->bSeriesComplete ? TEXT(" (match complete)") : TEXT(""));
}

void AFlickGameMode::AwardRoundSurvivalPoints() const
{
	AFlickGameState* FlickGameState = GetFlickGameState();
	if (!FlickGameState)
	{
		return;
	}

	int32 SurvivorCounts[2][3] = {};
	for (const AFlickPiece* Piece : Pieces)
	{
		if (!Piece || !IsValid(Piece) || !Piece->IsActive() || Piece->IsBobStriker())
		{
			continue;
		}
		const int32 TeamIndex = Piece->GetTeam() == EFlickTeam::Player1
			? 0
			: Piece->GetTeam() == EFlickTeam::Player2 ? 1 : INDEX_NONE;
		const int32 PlayerSlot = Piece->GetOwningPlayerSlot();
		if (TeamIndex != INDEX_NONE && PlayerSlot >= 0 && PlayerSlot < 3)
		{
			++SurvivorCounts[TeamIndex][PlayerSlot];
		}
	}

	for (int32 TeamIndex = 0; TeamIndex < 2; ++TeamIndex)
	{
		const EFlickTeam Team = TeamIndex == 0 ? EFlickTeam::Player1 : EFlickTeam::Player2;
		for (int32 PlayerSlot = 0; PlayerSlot < 3; ++PlayerSlot)
		{
			FlickGameState->RecordPlayerSurvivingPucks(
				Team,
				PlayerSlot,
				SurvivorCounts[TeamIndex][PlayerSlot]);
		}
	}
}

AFlickPiece* AFlickGameMode::GetBobStriker(const EFlickTeam Team) const
{
	return Team == EFlickTeam::Player1
		? Player1BobStriker.Get()
		: Team == EFlickTeam::Player2
			? Player2BobStriker.Get()
			: nullptr;
}

void AFlickGameMode::ResetBobStrikerForTeam(const EFlickTeam Team)
{
	AFlickPiece* BobStriker = GetBobStriker(Team);
	if (!BobStriker || !BobArenaActor || Team == EFlickTeam::None)
	{
		return;
	}
	ResetBobPieceAt(
		BobStriker,
		Team,
		BobArenaActor->GetStrikerStart(Team, PieceThickness),
		true);
}

bool AFlickGameMode::RestoreBobPenaltyPiece(const EFlickTeam Team)
{
	for (AFlickPiece* Piece : Pieces)
	{
		if (Piece && IsValid(Piece) && !Piece->IsBobStriker()
			&& Piece->GetTeam() == Team && Piece->IsEliminated())
		{
			ResetBobPieceAt(Piece, Team, FindBobRespawnLocation(), false);
			UpdateGameStateCounts();
			return true;
		}
	}
	return false;
}

FVector AFlickGameMode::FindBobRespawnLocation() const
{
	const float CandidateSpacing = PieceRadius * 2.55f;
	for (int32 RingIndex = 0; RingIndex <= 4; ++RingIndex)
	{
		const int32 CandidateCount = RingIndex == 0 ? 1 : RingIndex * 8;
		for (int32 CandidateIndex = 0; CandidateIndex < CandidateCount; ++CandidateIndex)
		{
			const float Angle = CandidateCount == 1
				? 0.0f
				: 2.0f * PI * static_cast<float>(CandidateIndex) / CandidateCount;
			const FVector Candidate(
				FMath::Cos(Angle) * CandidateSpacing * RingIndex,
				FMath::Sin(Angle) * CandidateSpacing * RingIndex,
				ArenaSurfaceZ + PieceThickness * 0.5f + 3.0f);
			bool bBlocked = false;
			for (const AFlickPiece* OtherPiece : Pieces)
			{
				if (!OtherPiece || !IsValid(OtherPiece) || !OtherPiece->IsActive())
				{
					continue;
				}
				const FVector Delta = OtherPiece->GetActorLocation() - Candidate;
				if (FVector2D(Delta.X, Delta.Y).Size() < PieceRadius + OtherPiece->GetPieceRadius() + 7.0f)
				{
					bBlocked = true;
					break;
				}
			}
			if (!bBlocked && (!BobArenaActor || !BobArenaActor->IsInsidePocket(Candidate)))
			{
				return Candidate;
			}
		}
	}
	return FVector(0.0f, 0.0f, ArenaSurfaceZ + PieceThickness * 0.5f + 3.0f);
}

void AFlickGameMode::ResetBobPieceAt(
	AFlickPiece* Piece,
	const EFlickTeam Team,
	const FVector& Location,
	const bool bIsStriker) const
{
	if (!Piece)
	{
		return;
	}
	if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Piece->GetRootComponent()))
	{
		Primitive->SetSimulatePhysics(false);
	}
	Piece->SetActorLocationAndRotation(
		Location,
		FRotator::ZeroRotator,
		false,
		nullptr,
		ETeleportType::TeleportPhysics);
	Piece->InitializePiece(
		Team,
		Piece->GetPieceId(),
		PieceRadius,
		PieceThickness,
		EFlickPieceArchetype::Standard,
		bIsStriker,
		Piece->GetOwningPlayerSlot());
}

void AFlickGameMode::SpawnWorldFeedback(
	const FVector& Location,
	const FLinearColor& Color,
	const EFlickFeedbackKind FeedbackKind,
	const float Strength,
	const FVector& BiasDirection,
	const int32 Style) const
{
	int32 RecordedEventIndex = INDEX_NONE;
	const AFlickGameState* EffectState = GetFlickGameState();
	if (!bCinematicReplayActive && bTestArenaMode && !RoundReplayFrames.IsEmpty()
		&& EffectState && EffectState->MatchPhase == EFlickMatchPhase::ResolvingPhysics
		&& (FeedbackKind == EFlickFeedbackKind::Elimination || FeedbackKind == EFlickFeedbackKind::Spawn))
	{
		FFlickReplayEffectEvent& Event = ReplayEffectEvents.AddDefaulted_GetRef();
		Event.Time = ResolutionElapsed;
		Event.Location = Location;
		Event.Color = Color;
		Event.Kind = FeedbackKind;
		Event.Strength = Strength;
		Event.Direction = BiasDirection;
		Event.Style = Style;
		RecordedEventIndex = ReplayEffectEvents.Num() - 1;
	}
	if (!GetWorld() || !AreImpactEffectsEnabled())
	{
		return;
	}

	AFlickWorldFeedback* Feedback = GetWorld()->SpawnActor<AFlickWorldFeedback>(
		AFlickWorldFeedback::StaticClass(), Location, FRotator::ZeroRotator);
	if (Feedback)
	{
		if (FeedbackKind == EFlickFeedbackKind::Elimination && FrontendScreen == EFlickFrontendScreen::Profile
			&& LockerPreviewCategory == FlickCosmeticCatalog::KnockoutCategory)
		{
			if (LockerKnockoutFeedback.IsValid()) LockerKnockoutFeedback->Destroy();
			LockerKnockoutFeedback = Feedback;
		}
		if (FeedbackKind == EFlickFeedbackKind::Spawn && FrontendScreen == EFlickFrontendScreen::Profile
			&& LockerPreviewCategory == FlickCosmeticCatalog::SpawnCategory)
		{
			if (LockerSpawnFeedback.IsValid()) LockerSpawnFeedback->Destroy();
			LockerSpawnFeedback = Feedback;
		}
		Feedback->InitializeFeedback(FeedbackKind, Color, Strength, BiasDirection, Style, PuckArrivalDuration);
		if (ReplayEffectEvents.IsValidIndex(RecordedEventIndex))
			ReplayEffectEvents[RecordedEventIndex].LiveFeedback = Feedback;
	}
}

void AFlickGameMode::PushHudEvent(
	const FString& Message,
	const FLinearColor& Color,
	const float Duration) const
{
	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (PlayerController)
	{
		if (AFlickHUD* FlickHUD = Cast<AFlickHUD>(PlayerController->GetHUD()))
		{
			FlickHUD->PushEventMessage(Message, Color, Duration);
		}
	}
}

AFlickPiece* AFlickGameMode::SpawnPiece(
	const EFlickTeam Team,
	const int32 PieceId,
	const FVector& Location,
	const EFlickPieceArchetype Archetype,
	const bool bIsBobStriker,
	const int32 OwningPlayerSlot)
{
	AFlickPiece* Piece = GetWorld()->SpawnActor<AFlickPiece>(AFlickPiece::StaticClass(), Location, FRotator::ZeroRotator);
	if (!Piece)
	{
		return nullptr;
	}

	const FFlickPieceArchetypeRules& ArchetypeRules = FlickPieceArchetypeRules::Get(Archetype);
	Piece->PieceMassKg = PieceMassKg * ArchetypeRules.MassMultiplier;
	Piece->PieceFriction = PieceFriction * ArchetypeRules.FrictionMultiplier;
	Piece->PieceRestitution = PieceRestitution * ArchetypeRules.RestitutionMultiplier;
	Piece->LinearDamping = LinearDamping * ArchetypeRules.LinearDampingMultiplier;
	Piece->AngularDamping = AngularDamping * ArchetypeRules.AngularDampingMultiplier;
	Piece->LaunchSpeedMultiplier = ArchetypeRules.LaunchSpeedMultiplier;
	Piece->CenterOfMassOffsetZ = PieceThickness
		* ArchetypeRules.ThicknessMultiplier
		* ArchetypeRules.CenterOfMassHeightFraction;
	Piece->bAllowEdgeTipping = bAllowEdgeTipping;
	Piece->bUseContinuousCollisionDetection = bUseContinuousCollisionDetection;
	Piece->PositionSolverIterations = PositionSolverIterations;
	Piece->VelocitySolverIterations = VelocitySolverIterations;
	Piece->InitializePiece(
		Team,
		PieceId,
		PieceRadius * ArchetypeRules.RadiusMultiplier,
		PieceThickness * ArchetypeRules.ThicknessMultiplier,
		Archetype,
		bIsBobStriker,
		OwningPlayerSlot);
	if (bTestArenaMode || IsBobMode())
	{
		Piece->EnableTestArenaVisuals();
	}
	int32 Skin = GetNetMode() == NM_Standalone && Team == EFlickTeam::Player1
		? FlickCosmeticCatalog::LoadPuckSkins()[static_cast<int32>(Archetype)] : 0;
	TArray<int32> Effects;
	Effects.SetNumZeroed(3);
	if (GetNetMode() == NM_Standalone && Team == EFlickTeam::Player1) Effects = FlickCosmeticCatalog::LoadPuckEffects();
	if (const AFlickGameState* SkinState = GetFlickGameState())
	{
		for (APlayerState* BaseState : SkinState->PlayerArray)
		{
			const AFlickPlayerState* SkinOwner = Cast<AFlickPlayerState>(BaseState);
			if (SkinOwner && (SkinOwner->ControlsPrivateSlot(Team, OwningPlayerSlot)
				|| (SkinOwner->GetTeam() == Team && SkinOwner->GetTeamPlayerSlot() == OwningPlayerSlot)))
			{
				Skin = SkinOwner->GetPuckSkin(Archetype);
				for (int32 Index = 0; Index < 3; ++Index) Effects[Index] = SkinOwner->GetPuckEffect(Index);
				break;
			}
		}
	}
	if (IsBotLoadoutSeat(Team, OwningPlayerSlot))
	{
		const FFlickBotLoadout& Loadout = GetBotLoadout(Team, OwningPlayerSlot);
		Skin = Loadout.Skin;
		Effects = Loadout.Effects;
	}
	Piece->SetPuckSkin(Skin);
	Piece->SetPuckEffects(Effects);
	const AFlickGameState* State = GetFlickGameState();
	if (bPregamePreviewActive && !(State && State->bPuckArrivalActive))
	{
		Piece->SetPregamePreview(true);
	}
	if (bPregamePreviewActive || (State && State->bPuckArrivalActive))
	{
		Piece->BeginArrival(PuckArrivalDuration);
		if (Piece->GetPuckEffect(1) > 0)
		{
			SpawnWorldFeedback(FVector(Location.X, Location.Y, ArenaSurfaceZ + 2.0f),
				GetTeamColor(Team), EFlickFeedbackKind::Spawn, 0.75f,
				FVector::ZeroVector, Piece->GetPuckEffect(1));
		}
	}
	Pieces.Add(Piece);
	return Piece;
}

UFlickGameInstance* AFlickGameMode::GetFlickGameInstance() const
{
	return GetGameInstance<UFlickGameInstance>();
}

UFlickSessionSubsystem* AFlickGameMode::GetFlickSessionSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlickSessionSubsystem>() : nullptr;
}

UFlickMatchmakingCoordinatorSubsystem* AFlickGameMode::GetFlickMatchmakingCoordinatorSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlickMatchmakingCoordinatorSubsystem>() : nullptr;
}

UFlickRankingSubsystem* AFlickGameMode::GetFlickRankingSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlickRankingSubsystem>() : nullptr;
}

UFlickRankedBackendSubsystem* AFlickGameMode::GetFlickRankedBackendSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlickRankedBackendSubsystem>() : nullptr;
}
