#include "Game/FlickGameModePrivate.h"
#include "Core/FlickControlBindings.h"

namespace GuideLessons
{
using Type = EFlickPieceArchetype;
constexpr Type Collection[] = {Type::Standard, Type::Toppler, Type::Bouncer, Type::Compact, Type::Blocker,
                               Type::Slider,   Type::Grippy,  Type::Striker, Type::Heavy};
const TCHAR* Names[] = {TEXT("STANDARD"), TEXT("TOPPLER"), TEXT("BOUNCER"), TEXT("COMPACT"), TEXT("BLOCKER"),
                        TEXT("SLIDER"),   TEXT("GRIPPY"),  TEXT("STRIKER"), TEXT("HEAVY")};
} // namespace GuideLessons

const TCHAR* AFlickGameMode::GuideTitle(int32 Index)
{
	static const TCHAR* Names[] = {TEXT("TAKE CONTROL"),    TEXT("FIRST CONTACT"),   TEXT("FIND YOUR POWER"),
	                               TEXT("KNOCKOUT"),        TEXT("PLAY THE ANGLES"), TEXT("CHANGE THE ARENA"),
	                               TEXT("KNOW YOUR PUCKS"), TEXT("PROVE YOURSELF")};
	return Names[FMath::Clamp(Index, 0, 7)];
}

FString AFlickGameMode::GetTutorialTitle() const
{
	if (bTutorialCompleted)
		return bGuideBob ? TEXT("BOARD CLEARED") : GuideWins == 255 ? TEXT("TRAINING COMPLETE") : TEXT("ROUND WON");
	if (bGuideBob)
	{
		static const TCHAR* Names[] = {TEXT("THE STRIKER"), TEXT("CORNER POCKET"), TEXT("CLEAR YOUR COLOUR")};
		return Names[FMath::Clamp(TutorialStageIndex, 0, 2)];
	}
	if (TutorialStageIndex == 6 && LessonPart < 9) return GuideLessons::Names[LessonPart];
	return GuideTitle(TutorialStageIndex);
}

FString AFlickGameMode::GetTutorialObjective() const
{
	if (bTutorialCompleted) return TEXT("Choose where to play next.");
	if (bGuideBob)
	{
		if (!TutorialStageIndex) return TEXT("Shoot the pearl-faced striker from the baseline. Hit the marked puck.");
		return TutorialStageIndex == 1 ? TEXT("Pocket the marked puck. Keep your striker on the board.")
		                               : TEXT("Clear your last puck with an angled shot.");
	}
	switch (TutorialStageIndex)
	{
	case 0:
		return !LessonPart       ? TEXT("Orbit around your puck.")
		       : LessonPart == 1 ? TEXT("Zoom in or out.")
		                         : TEXT("Return to your starting view.");
	case 1:
		return TEXT("Hit the opposing puck inside the bright ring.");
	case 2:
		return TEXT("Bring your puck to rest inside the illuminated circle.");
	case 3:
		return TEXT("Knock the Compact over the edge. Keep your Striker in play.");
	case 4:
		return TEXT("Clip the side of the target and knock it out.");
	case 5:
		return LessonPart ? TEXT("Bank your Bouncer off the raised divider.")
		                  : TEXT("Cross the switch dot to raise its divider.");
	case 6:
		return LessonPart < 9    ? FlickPieceArchetypeRules::Get(GuideLessons::Collection[LessonPart]).Summary
		       : LessonPart == 9 ? TEXT("Hit the target with the Heavy.")
		                         : TEXT("Now try the same shot with the Striker.");
	default:
		return bGuideBot ? TEXT("Watch your opponent line up a shot.")
		                 : TEXT("Win one round against the bot. Be the last puck standing.");
	}
}

FString AFlickGameMode::GetTutorialHint() const
{
	if (!TutorialFeedback.IsEmpty()) return TutorialFeedback;
	if (bGuidePad && !bGuideBob && TutorialStageIndex == 0)
		return LessonPart == 0   ? TEXT("Right stick   /   Orbit")
		       : LessonPart == 1 ? TEXT("Shoulder buttons   /   Zoom")
		                         : TEXT("Press the right stick   /   Reset");
	if (bGuidePad && !GuideLocked())
		return TEXT("Hold A   /   Aim with left stick   /   RT power   /   Release A to fire");
	if (bGuideBob)
		return TutorialStageIndex == 0   ? TEXT("Players alternate shots. Only the striker can launch.")
		       : TutorialStageIndex == 1 ? TEXT("Sinking your striker costs a turn and can return a puck.")
		                                 : TEXT("In a full game, pocket all 12 of your pucks before your rival.");
	auto Key = [](const TCHAR* Id) { return FlickControlBindings::GetKey(Id).GetDisplayName().ToString(); };
	switch (TutorialStageIndex)
	{
	case 0:
		return LessonPart == 0   ? Key(TEXT("OrbitLeft")) + TEXT("   /   ") + Key(TEXT("OrbitRight"))
		       : LessonPart == 1 ? Key(TEXT("CameraZoomIn")) + TEXT("   /   ") + Key(TEXT("CameraZoomOut"))
		                         : Key(TEXT("CameraReset"));
	case 1:
		return Key(TEXT("Shoot")) + TEXT("   /   Hold your puck, pull back, release to fire.");
	case 2:
		return TEXT("A shorter drag gives a softer shot. Start near 30% power.");
	case 3:
		return TEXT("Aim through the centre of the target. Leave room to stop.");
	case 4:
		return TEXT("Glancing contact sends the two pucks in different directions.");
	case 5:
		return LessonPart ? TEXT("Use the face of the lit wall for a rebound.")
		                  : TEXT("Any moving puck can trigger a switch.");
	case 6:
		return LessonPart < 9    ? TEXT("PUCK COLLECTION    /    ") + FString::FromInt(LessonPart + 1) + TEXT(" OF 9")
		       : LessonPart == 9 ? TEXT("More mass. A slower launch.")
		                         : TEXT("Less mass. A faster launch.");
	default:
		return TEXT("Take turns. There is no shot clock in this round.");
	}
}

void AFlickGameMode::SetupTutorialStage(int32 Index)
{
	if (!IsGuide() || !GetWorld()) return;
	TutorialStageIndex = FMath::Clamp(Index, 0, GetTutorialStageCount() - 1);
	bTutorialCompleted = bTutorialAdvancePending = bGuideBot = bExample = false;
	GuideElapsed = TutorialTransitionRemaining = ResolutionElapsed = SettledElapsed = 0;
	TutorialFeedback.Reset();
	// A foul ends this attempt. Normal BOB turn resolution never runs inside a lesson.
	bPlayer1BobStrikerPocketed = bPlayer2BobStrikerPocketed = false;
	ResetTrainingBotThinking();
	ResetShotClock();
	ClearControllerAiming();
	DestroyPieces();
	Practice->Stop();
	if (IsValid(TestArenaActor))
	{
		TestArenaActor->SetKnockoutDrill(!bGuideBob && Index != 5);
		TestArenaActor->ResetMechanisms();
	}
	using Type = EFlickPieceArchetype;
	int32 Id = 1001;
	auto Spawn = [&](FVector2D Pos, Type Kind = Type::Standard, bool Other = false, bool Striker = false) {
		const float Z =
		    ArenaSurfaceZ + PieceThickness * .5f * FlickPieceArchetypeRules::Get(Kind).ThicknessMultiplier + 3;
		return SpawnPiece(Other ? EFlickTeam::Player2 : EFlickTeam::Player1, Id++, FVector(Pos, Z), Kind, Striker, 0);
	};
	AFlickPiece* Own = nullptr;
	AFlickPiece* Target = nullptr;
	GuideTarget = FVector(0, 0, ArenaSurfaceZ + 3);
	float Radius = 0;
	if (bGuideBob && BobArenaActor)
	{
		const FVector2D Hole(BobArenaActor->GetPocketWorldLocation(Index == 2 ? 1 : 0));
		const FVector2D Axis = Hole.GetSafeNormal();
		const FVector2D Spot = Index == 0 ? FVector2D(0, -125) : Hole - Axis * 140;
		Own = Spawn(Index == 0 ? FVector2D(0, -462)
		                       : Spot - Axis * 220 + FVector2D(Axis.Y, -Axis.X) * (Index == 2 ? 48 : 0),
		            Type::Standard, false, true);
		Player1BobStriker = Own;
		Target = Spawn(Spot);
		if (Index) Practice->ShowMarker(FVector(Hole, ArenaSurfaceZ + 3), BobArenaActor->GetPocketRadius(), true);
	}
	else
		switch (Index)
		{
		case 0:
			Own = Spawn({0, -195});
			break;
		case 1:
			Own = Spawn({0, -285});
			Target = Spawn({0, 90}, Type::Standard, true);
			break;
		case 2:
			Own = Spawn({0, -390});
			Radius = 126;
			break;
		case 3:
			Own = Spawn({0, 65}, Type::Striker);
			Target = Spawn({0, ArenaRadius - 110}, Type::Compact, true);
			break;
		case 4:
			Own = Spawn({-190, 100});
			Target = Spawn({155, ArenaRadius - 155}, Type::Standard, true);
			break;
		case 5:
			if (TestArenaActor)
			{
				GuideSwitch = 0;
				for (int32 I = 1; I < TestArenaActor->GetMechanismCount(); ++I)
					if (TestArenaActor->GetSwitchWorldCenter(I).Y > TestArenaActor->GetSwitchWorldCenter(GuideSwitch).Y)
						GuideSwitch = I;
				if (LessonPart) TestArenaActor->RestoreTrainingMechanisms(1 << GuideSwitch);
				GuideTarget = LessonPart ? TestArenaActor->GetDividerWorldCenter(GuideSwitch)
				                         : TestArenaActor->GetSwitchWorldCenter(GuideSwitch);
				GuideTarget.Z = ArenaSurfaceZ + 3;
				Radius = LessonPart ? 0 : 44;
			}
			Own = Spawn(FVector2D(GuideTarget) - FVector2D(GuideTarget).GetSafeNormal() * 280, Type::Bouncer);
			break;
		case 6:
			if (LessonPart < 9)
			{
				for (int32 I = 0; I < 9; ++I)
				{
					auto* P = Spawn({(I % 3 - 1) * 205., (I / 3 - 1) * 205.}, GuideLessons::Collection[I]);
					if (I == LessonPart) Own = P;
				}
				if (Own)
				{
					GuideTarget = Own->GetActorLocation();
					GuideTarget.Z = ArenaSurfaceZ + 3;
					Radius = 61;
				}
			}
			else
			{
				Own = Spawn({0, -200}, LessonPart == 9 ? Type::Heavy : Type::Striker);
				Target = Spawn({0, 90}, Type::Standard, true);
			}
			break;
		default:
			Own = Spawn({-60, -200}, Type::Standard);
			Target = Spawn({70, 255}, Type::Standard, true);
			break;
		}
	TutorialShotPieceId = Own ? Own->GetPieceId() : INDEX_NONE;
	TutorialTargetPieceId = Target ? Target->GetPieceId() : INDEX_NONE;
	if (Target)
	{
		GuideTarget = Target->GetActorLocation();
		GuideTarget.Z = ArenaSurfaceZ + 3;
		Radius = Target->GetPieceRadius() + 11;
	}
	if (Radius > 0) Practice->ShowMarker(GuideTarget, Radius);
	if (auto* State = GetFlickGameState())
	{
		State->SetCurrentTeam(EFlickTeam::Player1);
		State->SetCurrentTeamPlayerSlot(0);
		State->SetPuckArrivalState(false);
		State->SetMatchPhase(EFlickMatchPhase::Aiming);
		UpdateGameStateCounts();
	}
	SetCameraViewForTeam(EFlickTeam::Player1, true);
	if (CameraPawn)
	{
		GuideOrbit = CameraPawn->GetGameplayOrbitAngle();
		GuideZoom = CameraPawn->GetGameplayZoomScale();
	}
	if (TestArenaActor && Index == 5)
		UE_LOG(LogFlick, Log, TEXT("GUIDE switch %d at %s"), GuideSwitch, *GuideTarget.ToString());
	UE_LOG(LogFlick, Log, TEXT("GUIDE setup %d.%d bob=%d"), Index, LessonPart, bGuideBob);
}

void AFlickGameMode::ResolveTutorialShot()
{
	if (IsPracticeMode())
	{
		Practice->ResolveShot();
		return;
	}
	if (!IsGuide() || TutorialTransitionRemaining > 0 || bTutorialCompleted) return;
	const bool Hit = ResolutionDirectContactPieceIds.Contains(TutorialTargetPieceId);
	const bool Lost = ResolutionEliminatedPieceIds.Contains(TutorialShotPieceId);
	const bool Out = ResolutionEliminatedPieceIds.Contains(TutorialTargetPieceId);
	bool Ok = false;
	TutorialFeedback = TEXT("Aim through the opposing puck and try again.");
	if (bGuideBob)
	{
		Ok =
		    !bPlayer1BobStrikerPocketed &&
		    (TutorialStageIndex == 0 ? Hit
		                             : Out || (Pieces.IsValidIndex(1) && IsValid(Pieces[1]) && !Pieces[1]->IsActive()));
		TutorialFeedback = bPlayer1BobStrikerPocketed ? TEXT("Striker foul. Try a softer shot.")
		                                              : TEXT("Line the marked puck up with the pocket.");
	}
	else
		switch (TutorialStageIndex)
		{
		case 1:
		case 6:
			Ok = Hit;
			break;
		case 2:
			if (Pieces.Num() && IsValid(Pieces[0]))
			{
				const auto Pos = Pieces[0]->GetActorLocation();
				Ok = Pieces[0]->IsActive() && Pos.Size2D() <= 126;
				TutorialFeedback = FMath::Abs(Pos.X) > 126 ? TEXT("Aim closer to the centre.")
				                   : Pos.Y < 0             ? TEXT("Short. Try a little more power.")
				                                           : TEXT("Too far. Try a little less power.");
			}
			break;
		case 3:
		case 4:
			Ok = Out && !Lost;
			TutorialFeedback = Lost ? (TutorialStageIndex == 3 ? TEXT("Keep your Striker in play. Reduce the power.")
			                                                   : TEXT("Keep your puck on the board. Reduce the power."))
			                        : TEXT("Hit the target closer to its centre or add power.");
			break;
		case 5:
			Ok = LessonPart ? ResolutionDividerContactPieceIds.Contains(TutorialShotPieceId)
			                : (ResolutionActivatedSwitchMask & (1 << GuideSwitch)) != 0;
			TutorialFeedback =
			    LessonPart ? TEXT("Aim at the centre of the raised wall.") : TEXT("Aim across the bright switch dot.");
			break;
		case 7:
			if (!Lost && !Out && !bExample)
			{
				bGuideBot = !bGuideBot;
				GuideElapsed = 0;
				Practice->Stop();
				TutorialFeedback.Reset();
				auto* State = GetFlickGameState();
				State->SetCurrentTeam(bGuideBot ? EFlickTeam::Player2 : EFlickTeam::Player1);
				State->SetMatchPhase(EFlickMatchPhase::Aiming);
				if (AudioDirector) AudioDirector->PlayTurn(State->CurrentTeam);
				return;
			}
			Ok = Out && !Lost;
			TutorialFeedback = Out ? TEXT("Both went out. Try again.") : TEXT("Your puck went out. Try a softer shot.");
			break;
		}
	UE_LOG(LogFlick, Log, TEXT("GUIDE result %d.%d success=%d hit=%d lost=%d out=%d posY=%.1f"), TutorialStageIndex,
	       LessonPart, Ok, Hit, Lost, Out, Pieces.Num() && IsValid(Pieces[0]) ? Pieces[0]->GetActorLocation().Y : 0.);
	bTutorialAdvancePending = Ok && !bExample;
	if (Ok) TutorialFeedback = TEXT("Nice shot!    /    Objective complete");
	if (bExample)
		TutorialFeedback = TEXT("Your turn. Try the same setup.");
	else if (!Ok)
		++Attempts;
	TutorialTransitionRemaining = Ok ? 1.65f : 2.5f;
	if (auto* State = GetFlickGameState()) State->SetMatchPhase(EFlickMatchPhase::WaitingToStart);
	if (Ok && !bGuideBob && !bGuideReduced &&
	    (TutorialStageIndex == 1 || TutorialStageIndex == 3 || TutorialStageIndex == 7) && GetGameInstance())
	{
		bTrainingShotReplay = true;
		BeginCinematicRoundReplay(EFlickMatchOutcome::Player1Wins);
		if (!bCinematicReplayActive) bTrainingShotReplay = false;
	}
}
