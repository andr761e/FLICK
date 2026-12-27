#include "Core/FlickRingSettings.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Core/FlickPieceArchetypeRules.h"
#include "Game/FlickGameState.h"
#include "Pieces/FlickPiece.h"
#include "Player/FlickPlayerState.h"
#include "Player/FlickPlayerController.h"
#include "UI/FlickPuckHoverWidget.h"
#include "Core/FlickVisualSettings.h"
#include "UI/FlickGameLayer.h"
#include "UI/FlickPlaylistPreview.h"
#include "Game/FlickGameMode.h"
#include "Widgets/Input/SButton.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickPuckInspectionTest, "FLICK.Cosmetics.InspectionAndOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlickPuckInspectionTest::RunTest(const FString& Parameters)
{
	const int32 SavedHoverSize = FlickVisualSettings::GetPuckHoverSize();
	const int32 SavedHoverDetail = FlickVisualSettings::GetPuckHoverDetail();
	const bool bSavedColorBlindAssist = FlickVisualSettings::IsColorBlindAssistEnabled();
	const int32 SavedIndicatorStyle = FlickVisualSettings::GetPuckIndicatorStyle();
	const int32 SavedOpponentColor = FlickVisualSettings::GetOpponentRingColor();
	FlickVisualSettings::SetPuckIndicatorStyle(0);
	FlickVisualSettings::SetColorBlindAssistEnabled(false);
	FlickVisualSettings::SetPuckHoverDetail(3);
	const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Inspection world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AFlickGameState* GameState = World->SpawnActor<AFlickGameState>();
	World->SetGameState(GameState);
	GameState->MatchPhase = EFlickMatchPhase::Aiming;
	GameState->CurrentTeam = EFlickTeam::Player2;
	AFlickPlayerState* Player = World->SpawnActor<AFlickPlayerState>();
	Player->SetTeam(EFlickTeam::Player1);
	Player->SetTeamPlayerSlot(0);
	AFlickPlayerController* Controller = World->SpawnActor<AFlickPlayerController>();
	Controller->SetAsLocalPlayerController();
	// This isolated world has not begun play, so register the viewport controller explicitly.
	World->AddController(Controller);
	TestTrue(TEXT("Fixture has a local viewing controller"), World->GetFirstPlayerController() == Controller && Controller->IsLocalController());
	Controller->PlayerState = Player;
	AFlickPiece* Own = World->SpawnActor<AFlickPiece>();
	AFlickPiece* Other = World->SpawnActor<AFlickPiece>();
	AFlickPiece* Teammate = World->SpawnActor<AFlickPiece>();
	Own->InitializePiece(EFlickTeam::Player1, 1, 45, 20, EFlickPieceArchetype::Standard);
	Other->InitializePiece(EFlickTeam::Player2, 2, 45, 20, EFlickPieceArchetype::Heavy);
	Teammate->InitializePiece(EFlickTeam::Player1, 3, 45, 20, EFlickPieceArchetype::Standard, false, 1);
	const auto RingColour = [](AFlickPiece* Piece)
	{
		Piece->Tick(0.016f);
		for (UStaticMeshComponent* Component : TInlineComponentArray<UStaticMeshComponent*>(Piece))
			if (Component->GetFName() == TEXT("SelectionHalo"))
				if (auto* Material = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0)))
					return Material->K2_GetVectorParameterValue(TEXT("Color"));
		return FLinearColor::Black;
	};
	// Exercise overrides in memory without touching the player's saved profiles.
	FlickRingSettings::FStyle SavedProfiles[5];
	for (int32 Index = 0; Index < 5; ++Index)
	{
		SavedProfiles[Index] = FlickRingSettings::Get(Index);
		FlickRingSettings::Styles()[Index] = {};
	}
	GameState->PlayersPerTeam = 3;
	Player->SetTeamPlayerSlot(1);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const auto Side = Index < 3 ? EFlickTeam::Player2 : EFlickTeam::Player1;
		const int32 Seat = Index < 3 ? Index : Index == 3 ? 0 : 2;
		auto* Probe = World->SpawnActor<AFlickPiece>();
		Probe->InitializePiece(Side, 10+Index,45,20,EFlickPieceArchetype::Standard,false,Seat);
		FlickRingSettings::Styles()[Index] = {Index,3,1};
		RingColour(Probe);
		TestTrue(TEXT("Seat uses its wide solid profile"), Probe->SelectionHalo->IsVisible()
			&& Probe->SelectionHalo->GetRelativeScale3D().X > 1.2);
		FlickRingSettings::Styles()[Index].Pattern = 3;
		RingColour(Probe);
		TestTrue(TEXT("Live change to short dashes"), Probe->TeamIndicatorDashes[0]->IsVisible() && !Probe->SelectionHalo->IsVisible());
		FlickRingSettings::Styles()[Index] = {};
		Probe->Destroy();
	}
	Player->SetTeamPlayerSlot(0);
	for (int32 TeamSize : {2, 3})
	{
		GameState->PlayersPerTeam = TeamSize;
		TestTrue(TEXT("Own puck identified regardless of turn"), Controller->OwnsPieceLocally(Own));
		TestFalse(TEXT("Teammate is not locally owned"), Controller->OwnsPieceLocally(Teammate));
		TestFalse(TEXT("Opponent is not locally owned"), Controller->OwnsPieceLocally(Other));
		RingColour(Own);
		const FLinearColor TeammateColour = RingColour(Teammate);
		TestFalse(TEXT("Own puck has no ownership ring"), Own->SelectionHalo->IsVisible());
		TestTrue(TEXT("Teammate retains blue team ring"), TeammateColour.B > TeammateColour.G);
	}
	GameState->PlayersPerTeam = 1;
	FlickVisualSettings::SetOpponentRingColor(3);
	const FLinearColor WhiteOpponent = RingColour(Other);
	TestTrue(TEXT("Opponent preference changes a live unselected ring"), FMath::IsNearlyEqual(WhiteOpponent.R, WhiteOpponent.G) && WhiteOpponent.R > .1f);
	GameState->ActiveMatchVariant = EFlickMatchVariant::Bob;
	Other->SetHovered(true); Other->Tick(.016f);
	TestTrue(TEXT("BOB ring is wider for small scoring pucks"), Other->SelectionHalo->GetRelativeScale3D().X >= 1.29f);
	Other->SetHovered(false);
	GameState->ActiveMatchVariant = EFlickMatchVariant::Classic;
	FlickVisualSettings::SetOpponentRingColor(SavedOpponentColor);
	RingColour(Own);
	TestFalse(TEXT("1v1 also hides the local ownership ring"), Own->SelectionHalo->IsVisible());
	FlickVisualSettings::SetColorBlindAssistEnabled(true);
	RingColour(Teammate);
	RingColour(Other);
	TestTrue(TEXT("Assistance distinguishes enemy ring by width"),
		Other->SelectionHalo->GetRelativeScale3D().X
		> Teammate->SelectionHalo->GetRelativeScale3D().X + 0.06f);
	FlickVisualSettings::SetColorBlindAssistEnabled(false);
	GameState->PlayersPerTeam = 3;
	Own->EnableTestArenaVisuals();
	Teammate->EnableTestArenaVisuals();
	Other->EnableTestArenaVisuals();
	for (int32 Style : {1, 2})
	{
		FlickVisualSettings::SetPuckIndicatorStyle(Style);
		RingColour(Own);
		RingColour(Teammate);
		RingColour(Other);
		TestTrue(TEXT("Ally keeps a continuous ring"), Teammate->SelectionHalo->IsVisible());
		TestFalse(TEXT("Enemy uses dashes instead of a continuous ring"), Other->SelectionHalo->IsVisible());
		for (UStaticMeshComponent* Dash : Other->TeamIndicatorDashes)
		{
			TestTrue(TEXT("Enemy dashes are visible"), Dash->IsVisible());
			TestEqual(TEXT("Indicators cannot affect physics"), Dash->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		}
		TestFalse(TEXT("Own puck has no label"), Own->TeamIndicatorLabel->IsVisible());
		TestFalse(TEXT("Own puck has no patterned ring"), Own->TeamIndicatorDashes[0]->IsVisible());
		TestEqual(TEXT("Labels follow the chosen style"), Other->TeamIndicatorLabel->IsVisible(), Style == 2);
		TestEqual(TEXT("Ally relationship label"), Teammate->TeamIndicatorLabel->Text.ToString(), FString(TEXT("ALLY")));
		TestEqual(TEXT("Enemy relationship label"), Other->TeamIndicatorLabel->Text.ToString(), FString(TEXT("FOE")));
	}
	FlickVisualSettings::SetPuckIndicatorStyle(0);
	Player->SetTeamPlayerSlot(1);
	TestTrue(TEXT("Ownership follows reassigned player slot"), Controller->OwnsPieceLocally(Teammate));
	TestFalse(TEXT("Previous slot no longer locally owned"), Controller->OwnsPieceLocally(Own));
	RingColour(Teammate);
	TestFalse(TEXT("Ring removal follows reassignment on the next frame"), Teammate->SelectionHalo->IsVisible());
	Player->SetTeamPlayerSlot(0);

	Controller->ApplyHoveredPiece(Other);
	TestTrue(TEXT("Opponent can be inspected during their turn"), Controller->GetInspectedPiece() == Other);
	TestNull(TEXT("Opponent cannot be hover-highlighted"), Controller->HoveredPiece.Get());
	TestFalse(TEXT("Opponent cannot be aimed from"), Controller->CanSelectPieceLocally(Other));
	TestFalse(TEXT("Inspection does not start aiming"), Controller->IsAimingShot());

	auto Widget = SNew(SFlickPuckHoverWidget).Controller(Controller)
		.OwnerName([](const AFlickPiece*) { return FString(TEXT("Test player")); });
	Widget->Tick(FGeometry(), 0, .016f);
	TestEqual(TEXT("Exact hover format uses the player's name and type"), Widget->GetLabelText(Other), FString(TEXT("Test player - Heavy")));
	FlickVisualSettings::SetColorBlindAssistEnabled(true);
	TestEqual(TEXT("Assistance spells out opponent relationship"), Widget->GetLabelText(Other), FString(TEXT("OPPONENT | Test player - Heavy")));
	TestEqual(TEXT("Assistance spells out local ownership"), Widget->GetLabelText(Own), FString(TEXT("YOU | Test player - Standard")));
	TestEqual(TEXT("Assistance spells out teammate relationship"), Widget->GetLabelText(Teammate), FString(TEXT("TEAMMATE | Test player - Standard")));
	FlickVisualSettings::SetColorBlindAssistEnabled(false);
	FlickVisualSettings::SetPuckHoverDetail(1);
	TestEqual(TEXT("Name-only preference"), Widget->GetLabelText(Other), FString(TEXT("Test player")));
	FlickVisualSettings::SetPuckHoverDetail(2);
	TestEqual(TEXT("Type-only preference"), Widget->GetLabelText(Other), FString(TEXT("Heavy")));
	FlickVisualSettings::SetPuckHoverDetail(0);
	TestTrue(TEXT("Off hides hover text"), Widget->GetLabelText(Other).IsEmpty());
	FlickVisualSettings::SetPuckHoverSize(1);
	TestEqual(TEXT("Hover size clamps at readable minimum"), FlickVisualSettings::GetPuckHoverSize(), 10);
	FlickVisualSettings::SetPuckHoverSize(100);
	TestEqual(TEXT("Hover size clamps at maximum"), FlickVisualSettings::GetPuckHoverSize(), 18);
	FlickVisualSettings::SetPuckHoverSize(SavedHoverSize);
	FlickVisualSettings::SetPuckHoverDetail(SavedHoverDetail);
	FlickVisualSettings::SetColorBlindAssistEnabled(bSavedColorBlindAssist);
	FlickVisualSettings::SetPuckIndicatorStyle(SavedIndicatorStyle);
	FlickVisualSettings::SetOpponentRingColor(SavedOpponentColor);
	TestTrue(TEXT("Hover appears in the first frame, without a dwell timer"), Widget->Alpha > 0);
	Widget->Tick(FGeometry(), 0, .04f);
	TestEqual(TEXT("Short entrance fade completes within 56 ms"), Widget->Alpha, 1.0f);
	Controller->ApplyHoveredPiece(Teammate);
	Widget->Tick(FGeometry(), 0, .001f);
	TestTrue(TEXT("Fast switch updates the label target in the same frame"), Widget->LastPiece.Get() == Teammate);
	TestEqual(TEXT("Switching pucks does not fade out or leave an old label"), Widget->Alpha, 1.0f);
	TestNull(TEXT("Teammate cannot be hover-highlighted"), Controller->HoveredPiece.Get());

	GameState->CurrentTeam = EFlickTeam::Player1;
	Controller->ApplyHoveredPiece(Own);
	TestTrue(TEXT("Own puck remains selectable on own turn"), Controller->CanSelectPieceLocally(Own));
	TestTrue(TEXT("Own selectable puck retains its normal hover"), Controller->HoveredPiece == Own);
	GameState->MatchPhase = EFlickMatchPhase::KickoffPlanning;
	Controller->ApplyHoveredPiece(Other);
	TestNull(TEXT("Kickoff inspection cannot reveal an opponent highlight"), Controller->HoveredPiece.Get());
	TestFalse(TEXT("Kickoff cannot select an opponent"), Controller->CanSelectPieceLocally(Other));
	Controller->bCinematicReplayPresentationActive = true;
	Controller->UpdateHoveredPiece();
	TestNull(TEXT("Cinematic replay cannot show gameplay hover labels"), Controller->GetInspectedPiece());
	Controller->bCinematicReplayPresentationActive = false;
	Controller->ApplyHoveredPiece(nullptr);
	Widget->Tick(FGeometry(), 0, .001f);
	TestEqual(TEXT("Leaving puck removes label immediately"), Widget->Alpha, 0.0f);

	TArray<int32> Skins;
	Skins.Init(1, FlickPieceArchetypeRules::ArchetypeCount);
	Controller->ServerSetPuckSkins_Implementation(Skins);
	TestEqual(TEXT("Owner's choice updates own puck"), Own->GetPuckSkin(), 1);
	TestEqual(TEXT("Choice cannot change opponent cosmetics"), Other->GetPuckSkin(), 0);
	TestEqual(TEXT("Choice cannot change teammate cosmetics"), Teammate->GetPuckSkin(), 0);
	TArray<int32> Effects = {1, 2, 1};
	Controller->ServerSetPuckEffects_Implementation(Effects);
	TestEqual(TEXT("Owner's trail updates own puck"), Own->GetPuckEffect(0), 1);
	TestEqual(TEXT("Owner's arrival updates own puck"), Own->GetPuckEffect(1), 2);
	TestEqual(TEXT("Owner's knockout updates own puck"), Own->GetPuckEffect(2), 1);
	TestEqual(TEXT("Opponent keeps default effects"), Other->GetPuckEffect(0), 0);
	TestEqual(TEXT("Teammate keeps default effects"), Teammate->GetPuckEffect(0), 0);
	Effects[1] = 99;
	TestFalse(TEXT("Unknown effect IDs are rejected"), Player->SetPuckEffects(Effects));
	TestEqual(TEXT("Invalid update preserves accepted effects"), Player->GetPuckEffect(1), 2);
	Effects.Reset();
	TestFalse(TEXT("Incomplete effect selections are rejected"), Player->SetPuckEffects(Effects));
	Skins[0] = 99;
	TestFalse(TEXT("Unknown skin IDs rejected"), Player->SetPuckSkins(Skins));
	TestEqual(TEXT("Invalid update preserves accepted appearance"), Player->GetPuckSkin(EFlickPieceArchetype::Standard), 1);
	Skins.Reset();
	TestFalse(TEXT("Incomplete skin collections rejected"), Player->SetPuckSkins(Skins));
	Player->SetPrivateControlledSlots({EncodePrivatePlayerSlot(EFlickTeam::Player2, 0)});
	Skins.Init(1, FlickPieceArchetypeRules::ArchetypeCount);
	Controller->ServerSetPuckSkins_Implementation(Skins);
	TestEqual(TEXT("Private controlled seat receives owner's skin"), Other->GetPuckSkin(), 1);
	Effects = {2, 1, 2};
	Controller->ServerSetPuckEffects_Implementation(Effects);
	TestEqual(TEXT("Private controlled seat receives owner's trail"), Other->GetPuckEffect(0), 2);
	Own->SetPuckSkin(0);
	TestEqual(TEXT("Switching orange back to blue is supported"), Own->GetPuckSkin(), 0);
	TestTrue(TEXT("Changing cosmetics never changes ownership"), Own->GetTeam() == EFlickTeam::Player1);
	// Simulate a remote private-match client: it has a GameState but no GameMode.
	auto Layer = MakeShared<SFlickGameLayer>();
	Layer->PlayerController = Controller;
	GameState->bPrivateMatchActive = true;
	TestTrue(TEXT("Private owned seat is identified across teams"), Controller->OwnsPieceLocally(Other));
	TestFalse(TEXT("Private ownership does not fall back to team/slot"), Controller->OwnsPieceLocally(Own));
	GameState->MatchPhase = EFlickMatchPhase::KickoffPlanning;
	TestTrue(TEXT("Remote gameplay retains its HUD"), Layer->GetMatchHudVisibility() != EVisibility::Collapsed);
	GameState->bPrivateMatchAssignmentActive = true;
	TestTrue(TEXT("Private class selection suppresses gameplay HUD"), Layer->GetMatchHudVisibility() == EVisibility::Collapsed);
	TestFalse(TEXT("Private class selection cannot overlap control overview"), Layer->ShouldShowGameplayControls());
	GameState->bPrivateMatchAssignmentActive = false;
	GameState->bNetworkClassSelectionActive = true;
	TestFalse(TEXT("Network class selection suppresses controls"), Layer->ShouldShowGameplayControls());
	GameState->bNetworkClassSelectionActive = false;
	Controller->HandleCancelPressed();
	TestEqual(TEXT("Remote Escape opens the regular match menu"), Controller->GetLocalMatchMenuScreen(), EFlickFrontendScreen::Paused);
	TestEqual(TEXT("Remote match menu is visible"), Layer->GetScreenVisibility(EFlickFrontendScreen::Paused), EVisibility::Visible);
	TestFalse(TEXT("Escape does not open team selection"), Controller->ShouldShowPrivateTeamMenu());
	TestFalse(TEXT("Remote pause blocks local shot selection"), Controller->CanSelectPieceLocally(Other));
	TestFalse(TEXT("Pause suppresses gameplay controls"), Layer->ShouldShowGameplayControls());
	Controller->SetLocalMatchMenuScreen(EFlickFrontendScreen::Settings);
	TestEqual(TEXT("Remote settings panel is visible"), Layer->GetScreenVisibility(EFlickFrontendScreen::Settings), EVisibility::Visible);
	Controller->HandleCancelPressed();
	TestEqual(TEXT("Escape from settings returns to match menu"), Controller->GetLocalMatchMenuScreen(), EFlickFrontendScreen::Paused);
	Controller->HandleCancelPressed();
	TestEqual(TEXT("Escape resumes locally"), Controller->GetLocalMatchMenuScreen(), EFlickFrontendScreen::Playing);
	TestEqual(TEXT("Remote menus never change the match phase"), GameState->MatchPhase, EFlickMatchPhase::KickoffPlanning);
	GameState->MatchPhase = EFlickMatchPhase::WaitingToStart;
	GameState->bPrivateMatchAssignmentActive = true;
	Controller->HandleCancelPressed();
	TestEqual(TEXT("Guests can open the match menu while waiting for roles"), Layer->GetScreenVisibility(EFlickFrontendScreen::Paused), EVisibility::Visible);
	Controller->SetLocalMatchMenuScreen(EFlickFrontendScreen::Playing);
	GameState->bPrivateMatchAssignmentActive = false;
	GameState->MatchPhase = EFlickMatchPhase::KickoffPlanning;
	Layer->bSocialPanelOpen = true;
	TestFalse(TEXT("Social menu suppresses controls"), Layer->ShouldShowGameplayControls());
	Layer->bSocialPanelOpen = false;
	Layer->bChallengesOpen = true;
	TestFalse(TEXT("Challenges menu suppresses controls"), Layer->ShouldShowGameplayControls());
	Layer->bChallengesOpen = false;
	// Exercise the real training card callback, then cancel the class screen.
	auto* Mode = World->SpawnActor<AFlickGameMode>();
	Layer->GameMode = Mode;
	Layer->SelectedPlayPlaylist = EFlickPlayPlaylist::Training;
	// This fixture builds a single card directly, bypassing BuildModeSelect's setup.
	Layer->PlaylistPreview = MakeShared<FFlickPlaylistPreview>();
	const auto CardBox = Layer->BuildTrainingActivityCard(
		EFlickTrainingActivity::BotMatch, TEXT("1V1 VS BOT"), TEXT(""), TEXT(""), FLinearColor::White);
	const auto Card = StaticCastSharedRef<SButton>(CardBox->GetChildren()->GetChildAt(0));
	Card->SetClickMethod(EButtonClickMethod::MouseDown);
	const FPointerEvent Press(0, FVector2D::ZeroVector, FVector2D::ZeroVector,
		TSet<FKey>{EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0, FModifierKeysState());
	TestTrue(TEXT("Training card click is handled"), Card->OnMouseButtonDown(FGeometry(), Press).IsEventHandled());
	TestEqual(TEXT("Bot card opens class selection"), Mode->GetFrontendScreen(), EFlickFrontendScreen::ClassSelect);
	Mode->CancelClassSelection();
	TestEqual(TEXT("Cancel returns to mode selection"), Mode->GetFrontendScreen(), EFlickFrontendScreen::ModeSelect);
	TestEqual(TEXT("Training grid remains selected, not a nonexistent bot submenu"), Layer->SelectedTrainingActivity, EFlickTrainingActivity::None);
	// Striker differentiation must survive every skin without changing physics.
	for (int32 Skin = 0; Skin < 6; ++Skin)
	{
		auto* Striker = World->SpawnActor<AFlickPiece>();
		Striker->InitializePiece(EFlickTeam::Player1, 40, 24, 14, EFlickPieceArchetype::Standard, true);
		Striker->EnableTestArenaVisuals(); Striker->SetPuckSkin(Skin); Striker->Tick(.016f);
		TestEqual(TEXT("BOB striker keeps its original radius"), Striker->GetPieceRadius(), 24.0f);
		TestEqual(TEXT("BOB striker keeps its original thickness"), Striker->GetPieceThickness(), 14.0f);
		TestFalse(TEXT("No floating striker text or cross"), Striker->Label->IsVisible());
		// Authored slot prefixes vary; inspect material slots by role instead.
		bool bFoundGraphiteHousing = false, bFoundTargetFace = false;
		for (int32 Slot = 0; Slot < Striker->WorkshopMesh->GetNumMaterials(); ++Slot)
		{
			const FString Role = Striker->WorkshopMesh->GetStaticMesh()->GetStaticMaterials()[Slot].MaterialSlotName.ToString();
			FLinearColor Colour;
			Striker->WorkshopMesh->GetMaterial(Slot)->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Colour);
			if (Role.Contains(TEXT("Graphite")))
			{
				FLinearColor HousingColour;
				Striker->WorkshopMesh->GetMaterial(Slot)->GetVectorParameterValue(FMaterialParameterInfo(TEXT("HousingColor")), HousingColour);
				bFoundGraphiteHousing = HousingColour.R < .1f && HousingColour.G < .1f && HousingColour.B < .1f;
			}
			if (Role.Contains(TEXT("Recessed")))
			{
				bFoundTargetFace = Colour.R > .8f && Colour.G > .8f && Colour.B > .8f
					&& Striker->WorkshopMesh->GetMaterial(Slot)->GetMaterial()->GetName() == TEXT("M_BobStrikerFace");
			}
		}
		TestTrue(TEXT("Striker retains a graphite shell for every skin"), bFoundGraphiteHousing);
		TestTrue(TEXT("Striker target is integrated into its existing face material"), bFoundTargetFace);
		Striker->Destroy();
	}
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	for (int32 Index = 0; Index < 5; ++Index) FlickRingSettings::Styles()[Index] = SavedProfiles[Index];
	return true;
}
#endif
