#include "Game/FlickGameModePrivate.h"
#include "Game/FlickGuideFilm.h"
#include "Game/FlickGameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "Game/FlickProgressionSubsystem.h"
#include "Core/FlickControlBindings.h"

namespace FirstContact
{
const TCHAR* Section = TEXT("FLICK.FirstContact");
int32 Read(const TCHAR* Key)
{
	int32 Value = 0;
	GConfig->GetInt(Section, Key, Value, GGameUserSettingsIni);
	return Value;
}
void Write(const TCHAR* Key, int32 Value)
{
	if (Read(Key) == Value) return;
	GConfig->SetInt(Section, Key, Value, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool HasTutorialAward(UFlickProgressionSubsystem* Career)
{
	return Career && Career->GetEvents().ContainsByPredicate(
	    [](const FFlickCareerEvent& E) { return E.Id == TEXT("Tutorial"); });
}

void MarkCompleted()
{
	GConfig->SetBool(Section, TEXT("TutorialCompleted"), true, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool HasCompleted(UGameInstance* Instance)
{
	bool Completed = false;
	GConfig->GetBool(Section, TEXT("TutorialCompleted"), Completed, GGameUserSettingsIni);
	if (Completed) return true;

	// Migrate completed lessons from older builds, or recover from a settings reset.
	// The Training menu can change the checkpoint without rearming onboarding.
	if (Read(TEXT("Lessons")) != 255 &&
	    !HasTutorialAward(Instance ? Instance->GetSubsystem<UFlickProgressionSubsystem>() : nullptr))
		return false;
	MarkCompleted();
	return true;
}
} // namespace FirstContact

void AFlickGameMode::PrepareGuide()
{
	if (GetNetMode() != NM_Standalone || bNetworkMatchRequested || bPartyRequested || bMatchmakingRequested ||
	    !GetWorld()->IsGameWorld() || GetWorld()->WorldType == EWorldType::PIE)
		return;
	bGuideReduced = FirstContact::Read(TEXT("ReducedMotion")) != 0;
	bGuideWelcome = !FApp::IsUnattended() && !GIsEditor && FrontendScreen == EFlickFrontendScreen::MainMenu &&
	                !FirstContact::HasCompleted(GetGameInstance());
#if !UE_BUILD_SHIPPING
	FString Dir;
	if (FParse::Param(FCommandLine::Get(), TEXT("FlickGuideWalk")) &&
	    FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Dir) &&
	    FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Dir),
	                             FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/UICaptures"))))
	{
		bWalkGuide = bGuideWelcome = true;
		bWalkBob = FParse::Param(FCommandLine::Get(), TEXT("GuideBob"));
		if (FParse::Param(FCommandLine::Get(), TEXT("GuideProbe"))) bGuideReduced = true;
	}
#endif
}

void AFlickGameMode::ToggleGuideMotion()
{
	bGuideReduced = !bGuideReduced;
	FirstContact::Write(TEXT("ReducedMotion"), bGuideReduced);
}

int32 AFlickGameMode::GuideCheckpoint() const
{
	return FMath::Clamp(FirstContact::Read(TEXT("Next")), 0, 7);
}

bool AFlickGameMode::OfferBobGuide()
{
	if (FirstContact::Read(TEXT("BobSeen")) || GetNetMode() != NM_Standalone || bPartyRequested ||
	    bMatchmakingRequested || bNetworkMatchRequested)
		return false;
	FirstContact::Write(TEXT("BobSeen"), 1);
	return true;
}

void AFlickGameMode::LeaveGuide()
{
	if (GuideFilm) GuideFilm->Stop();
	GuideFilm.Reset();
	if (IsGuide())
	{
		Practice->Stop();
		if (IsValid(TestArenaActor)) TestArenaActor->SetKnockoutDrill(false);
	}
	bGuideWelcome = bGuideBob = bExample = bGuideBot = false;
	LessonPart = 0;
}

void AFlickGameMode::BeginGuide(int32 Chapter, bool bBob, bool bShowFilm)
{
	if (GetNetMode() != NM_Standalone || bNetworkMatchRequested || bPartyRequested || bMatchmakingRequested) return;
	const bool Required = IsGuideRequired();
	if (Required && (bBob || IsGuide())) return;
	LeaveGuide();
	bGuideWelcome = Required;
	if (Required)
	{
		// Unreal can discard unversioned user settings on the next launch.
		if (auto* Settings = UGameUserSettings::GetGameUserSettings()) Settings->SaveSettings();
		Chapter = 0;
		const int32 Completed = FirstContact::Read(TEXT("Lessons"));
		while (Chapter < 7 && (Completed & (1 << Chapter))) ++Chapter;
	}
	if (bBob) FirstContact::Write(TEXT("BobSeen"), 1);
	Practice->Stop();
	bGuideBob = bBob;
	SelectedMatchVariant = bBob ? EFlickMatchVariant::Bob : EFlickMatchVariant::Classic;
	MatchmakingPlayersPerTeam = 1;
	bTutorialMode = true;
	bGuideAward = false;
	Attempts = 0;
	GuideWins = FirstContact::Read(TEXT("Lessons"));
	BeginTrainingActivity(false);
	SetupTutorialStage(Chapter);
	if (!Chapter && (Required || (!bGuideReduced && bShowFilm)))
	{
		GuideFilm = MakeShared<FFlickGuideFilm>();
		if (!GuideFilm->Open(GetWorld(), bBob))
		{
			UE_LOG(LogFlick, Warning, TEXT("Guide film unavailable"));
			GuideFilm.Reset();
		}
	}
}

UTexture2D* AFlickGameMode::GuidePicture() const
{
	return GuideFilm ? GuideFilm->Picture() : nullptr;
}

bool AFlickGameMode::GuideLocked() const
{
	return !GetFlickGameState() || GetFlickGameState()->MatchPhase != EFlickMatchPhase::Aiming || GuideFilm ||
	       bTutorialCompleted || bGuideBot || bExample || bCinematicReplayActive || TutorialTransitionRemaining > 0 ||
	       (!bGuideBob && (TutorialStageIndex == 0 || (TutorialStageIndex == 6 && LessonPart < 9))) ||
	       (!bGuideReduced && GuideElapsed < 1.6f);
}

bool AFlickGameMode::GuideCamera(FVector& Eye, FRotator& Rotation, float& Fov) const
{
	if (bGuideReduced || GuideFilm || Pieces.IsEmpty()) return false;
	const bool Gallery = !bGuideBob && TutorialStageIndex == 6 && LessonPart < 9;
	const bool End = bTutorialCompleted;
	if (!Gallery && !End && (GuideElapsed >= 1.6f || bGuideBot || TutorialTransitionRemaining > 0)) return false;
	const int32 I = Gallery ? LessonPart : 0;
	if (!Pieces.IsValidIndex(I) || !IsValid(Pieces[I])) return false;
	const FVector Focus = Pieces[I]->GetActorLocation();
	const float Angle = End ? .36f * FMath::Sin(GuideElapsed * .65f) : -.28f + GuideElapsed * .32f;
	const float Radius = bGuideBob ? 172.f : 290.f;
	const FVector Start = Focus + FVector(FMath::Sin(Angle) * Radius, -FMath::Cos(Angle) * Radius, Radius * .57f);
	const float T = Gallery || End ? 0.f : FMath::SmoothStep(.38f, 1.58f, GuideElapsed);
	Eye = FMath::Lerp(Start, Eye, T);
	Rotation = FMath::Lerp((Focus - Start).Rotation(), Rotation, T);
	Fov = FMath::Lerp(39.f, Fov, T);
	return true;
}

void AFlickGameMode::SetGuidePart(int32 Part)
{
	LessonPart = Part;
	Attempts = 0;
	SetupTutorialStage(TutorialStageIndex);
}

void AFlickGameMode::AdvanceGuide()
{
	if (bTutorialAdvancePending)
	{
		PlayMenuSound(true);
		if (!bGuideBob && ((TutorialStageIndex == 5 && !LessonPart) || (TutorialStageIndex == 6 && LessonPart == 9)))
		{
			SetGuidePart(LessonPart + 1);
			return;
		}
		if (!bGuideBob)
		{
			GuideWins |= 1 << TutorialStageIndex;
			FirstContact::Write(TEXT("Lessons"), GuideWins);
		}
	}
	LessonPart = Attempts = 0;
	if (TutorialStageIndex + 1 == GetTutorialStageCount())
	{
		FinishGuide();
		return;
	}
	if (!bGuideBob) FirstContact::Write(TEXT("Next"), TutorialStageIndex + 1);
	SetupTutorialStage(TutorialStageIndex + 1);
}

void AFlickGameMode::FinishGuide()
{
	bTutorialCompleted = true;
	bTutorialAdvancePending = bGuideBot = false;
	TutorialTransitionRemaining = GuideElapsed = 0;
	Practice->Stop();
	ClearControllerAiming();
	if (auto* S = GetFlickGameState()) S->SetMatchPhase(EFlickMatchPhase::WaitingToStart);
	if (!bGuideBob && GuideWins != 255)
	{
		int32 FirstMissing = 0;
		while (FirstMissing < 8 && (GuideWins & (1 << FirstMissing)))
			++FirstMissing;
		FirstContact::Write(TEXT("Next"), FirstMissing);
	}
	if (!bGuideBob && GuideWins == 255)
	{
		bGuideWelcome = false;
		FirstContact::MarkCompleted();
		FirstContact::Write(TEXT("Next"), 0);
		if (GetGameInstance())
			if (auto* Career = GetGameInstance()->GetSubsystem<UFlickProgressionSubsystem>())
			{
				bGuideAward = !FirstContact::HasTutorialAward(Career);
				if (!bWalkGuide) Career->RecordTutorial();
			}
	}
	if (AudioDirector) AudioDirector->PlayRoundResult(EFlickTeam::Player1, false, true);
	UE_LOG(LogFlick, Log, TEXT("GUIDE finished mask=%d bob=%d"), GuideWins, bGuideBob);
}

// 0 dismiss welcome, 1 skip, 2 retry, 3 show an example. The film and replay
// consume skip first, so jumping past a cinematic never jumps past a lesson.
void AFlickGameMode::GuideAction(int32 Action)
{
	if (IsGuideRequired() && (Action == 0 || Action == 1 || GuideFilm)) return;
	if (Action == 0)
	{
		bGuideWelcome = false;

		return;
	}
	if (!IsGuide() || FrontendScreen != EFlickFrontendScreen::Playing) return;
	if (GuideFilm)
	{
		GuideFilm->Stop();
		GuideFilm.Reset();
		GuideElapsed = 0;
		if (Action != 2) return;
	}
	if (bCinematicReplayActive)
	{
		FinishCinematicRoundReplay(false);
		return;
	}
	if (Action == 2)
	{
		if (bTutorialCompleted)
			BeginGuide(0, bGuideBob);
		else
			SetupTutorialStage(TutorialStageIndex);
	}
	else if (!bTutorialCompleted && Action == 1)
	{
		if (TutorialTransitionRemaining <= 0) bTutorialAdvancePending = false;
		if (!bTutorialAdvancePending && TutorialStageIndex + 1 == GetTutorialStageCount())
		{
			ReturnToMainMenu();
			return;
		}
		if (!bGuideBob && TutorialStageIndex == 6 && LessonPart < 9)
			SetGuidePart(9);
		else
			AdvanceGuide();
	}
	else if (Action == 3 && !GuideLocked() && GetFlickGameState()->MatchPhase == EFlickMatchPhase::Aiming)
		StartExample();
}

bool AFlickGameMode::GuideAim(FVector& From, FVector& To, float& Power) const
{
	if (!IsGuide() || (!bExample && !bWalkGuide && !bGuideBot) || Pieces.IsEmpty() || !IsValid(Pieces[0])) return false;
	if (GetFlickGameState()->MatchPhase != EFlickMatchPhase::Aiming || GuideFilm || bTutorialCompleted) return false;
	From = Pieces[0]->GetActorLocation();
	To = GuideTarget;
	static constexpr float Powers[] = {0, .45f, .29f, .46f, .58f, .39f, .48f, .65f};
	Power = Powers[TutorialStageIndex];
	if (bGuideBob)
	{
		Power = TutorialStageIndex == 0 ? .42f : .37f;
		if (TutorialStageIndex > 0 && BobArenaActor && Pieces.Num() > 1 && IsValid(Pieces[1]))
		{
			const FVector Pocket = BobArenaActor->GetPocketWorldLocation(TutorialStageIndex == 2 ? 1 : 0);
			To -= (Pocket - To).GetSafeNormal2D() * (Pieces[0]->GetPieceRadius() + Pieces[1]->GetPieceRadius() - .5f);
		}
	}
	else if (TutorialStageIndex == 4)
		To.X -= 40;
	else if (TutorialStageIndex == 5 && LessonPart)
	{
		Power = .54f;
		if (TestArenaActor) To += FVector(TestArenaActor->GetDividerWorldTangent(GuideSwitch) * 42, 0);
	}
	else if (TutorialStageIndex == 7 && Pieces.Num() > 1 && IsValid(Pieces[1]))
	{
		To = Pieces[1]->GetActorLocation();
		if (bGuideBot)
		{
			Swap(From, To);
			To.X += 48;
			Power = .38f;
		}
	}
	To.Z = From.Z;
	return true;
}

void AFlickGameMode::StartExample()
{
	SetupTutorialStage(TutorialStageIndex);
	bExample = true;
}
void AFlickGameMode::GuideShot(bool bOpponent)
{
	FVector From, To;
	float Power;
	if (!GuideAim(From, To, Power)) return;
	// This guide spawns the human first and the opponent second. The
	// demonstration and bot also use the regular shot and physics path.
	const int32 Id = bOpponent ? 1 : 0;
	if (!Pieces.IsValidIndex(Id) || !IsValid(Pieces[Id])) return;
	ClearControllerAiming();
	if (bWalkGuide) UE_LOG(LogFlick, Log, TEXT("GUIDE launch %d.%d %.3f"), TutorialStageIndex, LessonPart, Power);
	if (bWalkGuide && !bExample && !bOpponent)
		TryLaunchPiece(Pieces[Id], (To - From).GetSafeNormal2D(), Power);
	else
		ExecuteValidatedLaunch(Pieces[Id], (To - From).GetSafeNormal2D(), Power);
}

FString AFlickGameMode::GuideStatus() const
{
	if (bExample) return TEXT("DEMONSTRATION   /   WATCH THE LINE");
	if (bGuideBot) return TEXT("BOT   /   AIMING");
	if (bTutorialAdvancePending) return TEXT("OBJECTIVE COMPLETE");
	if (Attempts >= 2) return TEXT("NEED A HAND?    /    SHOW ME");
	return bGuideBob ? TEXT("BOB    /    TABLE SCHOOL") : TEXT("KNOCKOUT    /    FIRST CONTACT");
}

void AFlickGameMode::UpdateTutorial(float Dt)
{
	if (IsPracticeMode())
	{
		if (FrontendScreen == EFlickFrontendScreen::Playing) Practice->Update(Dt);
		return;
	}
	if (IsGuideWelcome() && IsGuideRequired())
	{
		const auto* Instance = GetGameInstance<UFlickGameInstance>();
		if (!Instance || !Instance->ShouldShowStartupPresentation()) BeginGuide(0);
		return;
	}
	if (IsGuideWelcome())
	{
		auto* Local = GetWorld()->GetFirstPlayerController();
		if (Local && Local->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
		{
			bGuidePad = true;
			BeginGuide(GuideCheckpoint());
			return;
		}
		if (Local && Local->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
		{
			GuideAction(0);
			return;
		}
	}
	if (bWalkGuide && IsGuideWelcome() && (WelcomeTime += Dt) > 5.f) BeginGuide(0, bWalkBob);
#if !UE_BUILD_SHIPPING
	if (bWalkGuide && IsGuide() && bTutorialCompleted && GuideElapsed >= 4.f)
	{
		bWalkGuide = false;
		QuitGame();
		return;
	}
#endif
	if (!IsGuide() || FrontendScreen != EFlickFrontendScreen::Playing || bCinematicReplayActive) return;
	GuideElapsed += Dt;
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (GuideFilm)
	{
		const bool Skip = !IsGuideRequired() && PC && (PC->WasInputKeyJustPressed(EKeys::SpaceBar) ||
		                                             PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom));
		if (Skip || !GuideFilm->Update(GuideElapsed))
		{
			GuideFilm->Stop();
			GuideFilm.Reset();
			GuideElapsed = 0;
		}
		return;
	}
	if (bTutorialCompleted)
	{
		if (PC && PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) ReturnToMainMenu();
		return;
	}
	if (TutorialTransitionRemaining > 0)
	{
		TutorialTransitionRemaining = FMath::Max(0.f, TutorialTransitionRemaining - Dt);
		if (!TutorialTransitionRemaining)
		{
			if (bTutorialAdvancePending)
				AdvanceGuide();
			else
				SetupTutorialStage(TutorialStageIndex);
		}
		return;
	}
	if (!GetFlickGameState() || GetFlickGameState()->MatchPhase != EFlickMatchPhase::Aiming) return;
	if (PC && PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))
	{
		GuideAction(1);
		return;
	}
	if (PC && (PC->WasInputKeyJustPressed(EKeys::H) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
		GuideAction(3);
	if (!bGuideBob && TutorialStageIndex == 0 && CameraPawn)
	{
		if (!bGuideReduced && GuideElapsed < 1.6f) return;
		if (PC)
		{
			const float Axis = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
			if (FMath::Abs(Axis) > .2f)
			{
				bGuidePad = true;
				CameraPawn->RotateGameplayOrbit(-Axis, Dt);
			}
			if (PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder)) CameraPawn->AdjustGameplayZoom(1);
			if (PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)) CameraPawn->AdjustGameplayZoom(-1);
			if (PC->WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)) CameraPawn->ResetGameplayView(0, true);
		}
		if (bWalkGuide)
		{
			if (!LessonPart && GuideElapsed > 2.6f) CameraPawn->RotateGameplayOrbit(1, Dt, .55f);
			if (LessonPart == 1 && GuideElapsed > 4.5f) CameraPawn->AdjustGameplayZoom(1);
			if (LessonPart == 2 && GuideElapsed > 6.f) CameraPawn->ResetGameplayView(0, true);
		}
		bool Done = !LessonPart ? FMath::Abs(CameraPawn->GetGameplayOrbitAngle() - GuideOrbit) > 7.f
		            : LessonPart == 1
		                ? !FMath::IsNearlyEqual(CameraPawn->GetGameplayZoomScale(), GuideZoom)
		                : (PC && (PC->WasInputKeyJustPressed(FlickControlBindings::GetKey(TEXT("CameraReset"))) ||
		                          PC->WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick))) ||
		                      (bWalkGuide && GuideElapsed > 6.f);
		if (Done)
		{
			PlayMenuSound(true);
			GuideZoom = CameraPawn->GetGameplayZoomScale();
			if (++LessonPart == 3)
			{
				bTutorialAdvancePending = true;
				AdvanceGuide();
			}
		}
		return;
	}
	if (!bGuideBob && TutorialStageIndex == 6 && LessonPart < 9)
	{
		if (GuideElapsed >= 2.2f)
		{
			if (LessonPart == 8)
				SetGuidePart(9);
			else
			{
				++LessonPart;
				GuideElapsed = 0;
				PlayMenuSound(false);
				if (Pieces.IsValidIndex(LessonPart) && IsValid(Pieces[LessonPart]))
				{
					FVector P = Pieces[LessonPart]->GetActorLocation();
					P.Z = ArenaSurfaceZ + 3;
					Practice->ShowMarker(P, 61);
				}
			}
		}
		return;
	}
	if (bGuideBot && GuideElapsed > 1.8f)
		GuideShot(true);
	else if (!bGuideBot && (bWalkGuide || bExample) && GuideElapsed > (bGuideReduced ? 1.7f : 5.7f))
		GuideShot(false);
}
