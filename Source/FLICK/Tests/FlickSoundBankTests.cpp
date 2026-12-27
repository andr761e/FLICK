#if WITH_DEV_AUTOMATION_TESTS
#include "Arena/FlickTestArena.h"
#include "Audio/FlickAudioDirector.h"
#include "Audio/FlickSoundBank.h"
#include "Audio/FlickSoundMix.h"
#include "Misc/ConfigCacheIni.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Components/AudioComponent.h"
#include "Core/FlickKnockoutStyle.h"
#include "Core/FlickSpawnStyle.h"
#include "Core/FlickTrailStyle.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Feedback/FlickWorldFeedback.h"
#include "Game/FlickGameState.h"
#include "Misc/AutomationTest.h"
#include "Pieces/FlickPiece.h"
#include "Sound/SoundWaveProcedural.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickSoundBankTest, "FLICK.Audio.CueCoverage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlickSoundBankTest::RunTest(const FString& Parameters)
{
	using namespace FlickSoundBank;
	TSet<int32> Pucks;
	for (int32 I = 0; I <= int32(EFlickPieceArchetype::Toppler); ++I)
	{
		const int32 Id = Puck(EFlickPieceArchetype(I));
		Pucks.Add(Id);
		TestTrue(TEXT("Puck recording present"), Length(Id) > 0);
	}
	TestEqual(TEXT("Distinct recordings for each shell"), Pucks.Num(), 9);
	for (int32 Id : {Switch, Raise, Lower, Barrier, RingOut, Rail, Pocket, Select, Equip,
		MatchFound, Promotion, Challenge, Victory, Raise+LeadIn, Lower+LeadIn})
		TestTrue(FString::Printf(TEXT("Event %d present"), Id), Length(Id) > 0);
	TestTrue(TEXT("No glide asset"), Get(205).IsEmpty());
	for (int32 I = 0; I < FlickSpawnStyle::Count; ++I)
	{
		TestTrue(TEXT("Landing present"), Length(FirstSpawn+I) > 0);
		TestEqual(TEXT("Only Basic Drop has no gather"), Length(FirstSpawn+I+LeadIn) > 0, I != 0);
	}
	for (int32 I = 0; I < FlickKnockoutStyle::Count; ++I)
	{
		TestTrue(TEXT("Knockout present"), Length(FirstKnockout+I) > 0);
		if (FlickKnockoutStyle::Get(I).Pattern == FlickKnockoutStyle::EPattern::Vortex)
			TestTrue(TEXT("Phase release aligned"), FMath::IsNearlyEqual(Length(FirstKnockout+I+LeadIn), FlickKnockoutStyle::CollapseSeconds));
	}
	for (int32 I = 1; I < FlickTrailStyle::Count; ++I)
	{
		const auto Loop = Get(FirstTrail+I-1);
		TestTrue(TEXT("Continuous trail body"), Loop.Num() >= 24000 && FMath::Abs(Loop[0] - Loop.Last()) < 1200);
	}
	TestEqual(TEXT("Contact energy symmetric"), ContactStrength(1400,2,7), ContactStrength(1400,7,2));
	TestTrue(TEXT("Soft through full range"), ContactStrength(125,4,4) < ContactStrength(1200,4,4)
		&& ContactStrength(1200,4,4) < ContactStrength(3400,4,4) && ContactStrength(1e6f,4,4)==1);
	const auto Tap = ContactSamples(101,102,.05f);
	const auto Hit = ContactSamples(101,102,1.f);
	TestTrue(TEXT("Shorter damped tail"), Tap.Num() < Hit.Num() && Tap.Num() && Tap.Last()==0);
	TestTrue(TEXT("Both shells share one symmetric voice"), Hit == ContactSamples(102,101,1.f));
	TestTrue(TEXT("Identical shells never double up"), ContactSamples(101,101,1) == ContactSamples(101,0,1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickSoundIntegrationTest, "FLICK.Audio.Events",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlickSoundIntegrationTest::RunTest(const FString& Parameters)
{
	if (!GEngine->GetMainAudioDevice().IsValid())
	{
		AddWarning(TEXT("No audio device for live sound tests"));
		return true;
	}
	using namespace FlickSoundMix;
	const FString Ini = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/FlickMixTest.ini"));
	FConfigFile Empty;
	GConfig->SetFile(Ini, &Empty);
	TGuardValue<FMix> Guard(Local(), FMix(Ini));
	auto& Mix = Local();
	TestTrue(TEXT("Raised default trail level"), Mix.Gain(EGroup::Trails) > 2.f);
	TestTrue(TEXT("Raised default spawn level"), Mix.Gain(EGroup::Spawns) > 1.5f);
	TestTrue(TEXT("Raised default knockout level"), Mix.Gain(EGroup::Knockouts) > 1.5f);
	TestEqual(TEXT("Spawn gather shares mute"), SampleGroup(1504), SampleGroup(504));
	TestEqual(TEXT("Phase release shares mute"), SampleGroup(1606), SampleGroup(606));
	TestEqual(TEXT("Motor shares latch mute"), SampleGroup(1202), SampleGroup(202));
	const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(true)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Audio world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FAudioDeviceParams Device;
	Device.AssociatedWorld = World;
	Device.Scope = EAudioDeviceScope::Shared;
	World->SetAudioDevice(FAudioDeviceManager::Get()->RequestAudioDevice(Device));
	// Multicast ProcessEvent is disabled in an uninitialized test world.
	World->InitializeActorsForPlay(FURL());
	auto* State = World->SpawnActor<AFlickGameState>();
	World->SetGameState(State);
	auto* Director = World->SpawnActor<AFlickAudioDirector>();
	const FVector Pos(100,50,24);
	auto* Piece = World->SpawnActor<AFlickPiece>();
	Piece->SetPuckEffects({1,3,5});
	auto Last = [Director]() -> UAudioComponent*
	{
		return Director->ActiveVoices.IsEmpty() ? nullptr : Director->ActiveVoices.Last().Component.Get();
	};
	Director->PlayContact(*Piece, Piece, 240, Pos, false, false);
	if (TestNotNull(TEXT("Quiet tap voiced"), Last()))
	{
		const float TapGain = Last()->VolumeMultiplier;
		Director->PlayContact(*Piece, Piece, 3400, Pos, true, false);
		TestTrue(TEXT("Loud contact survives tap cooldown"), Last()->VolumeMultiplier > TapGain*3);
		const int32 Before = Director->ActiveVoices.Num();
		Director->PlayContact(*Piece, Piece, 3400, Pos, true, false);
		TestEqual(TEXT("Duplicate contact suppressed"), Director->ActiveVoices.Num(), Before);
	}
	const int32 BeforeRail = Director->ActiveVoices.Num();
	Director->PlayContact(*Piece, nullptr, 300, Pos, true, false);
	Director->PlayContact(*Piece, nullptr, 8500, Pos, false, true);
	TestEqual(TEXT("Hard barrier hit survives soft rail tap"), Director->ActiveVoices.Num(), BeforeRail+2);
	const int32 BeforeConfirm = Director->ActiveVoices.Num();
	Director->NotifyMatchFound();
	Director->NotifyMatchFound();
	TestEqual(TEXT("Only one match found pulse"), Director->ActiveVoices.Num(), BeforeConfirm+1);
	Director->Arrival(3, Pos, .35f);
	const int32 BeforeLanding = Director->ActiveVoices.Num();
	for (int32 I=0; I<24; ++I) Director->Arrival(3, Pos, 0);
	TestEqual(TEXT("One synchronized landing per style"), Director->ActiveVoices.Num(), BeforeLanding+1);
	auto* Burst = World->SpawnActor<AFlickWorldFeedback>();
	Burst->InitializeFeedback(EFlickFeedbackKind::Elimination, FLinearColor::Blue, 1, FVector::ZeroVector, 5);
	const int32 BeforeBurst = Director->ActiveVoices.Num();
	Burst->SetReplayAge(.01f);
	Burst->SetReplayAge(.45f);
	TestEqual(TEXT("Vortex has only suction before release"), Director->ActiveVoices.Num(), BeforeBurst+1);
	Burst->SetReplayAge(.47f);
	Burst->SetReplayAge(.5f);
	TestEqual(TEXT("One release on crossing"), Director->ActiveVoices.Num(), BeforeBurst+2);
	Director->Trail(Piece, 0, 1300, .35f);
	TestTrue(TEXT("None is silent at speed"), Director->Wakes.IsEmpty());
	Director->Trail(Piece, 1, 200, .35f);
	Director->UpdateWakes();
	auto* Wake = Last();
	Director->Trail(Piece, 1, 950, .35f);
	Director->UpdateWakes();
	TestTrue(TEXT("Reuse moving voice and pitch up"), Wake && Last()==Wake && Wake->PitchMultiplier > 1);
	Mix.SetLevel(EGroup::Trails, .32f);
	Mix.SetEnabled(EGroup::Trails, false);
	Director->UpdateWakes();
	TestTrue(TEXT("Mute stops active trails"), Director->Wakes.IsEmpty());
	Director->Trail(Piece, 1, 950, .35f);
	TestTrue(TEXT("Muted trail cannot restart"), Director->Wakes.IsEmpty());
	GConfig->UnloadFile(Ini);
	GConfig->LoadFile(Ini);
	TestTrue(TEXT("Mute persists and remembers level"), !FMix(Ini).Enabled(EGroup::Trails)
		&& FMath::IsNearlyEqual(FMix(Ini).Level(EGroup::Trails), .32f));
	TestTrue(TEXT("Independent cosmetic groups"), Mix.Gain(EGroup::Knockouts) > 1.f);
	Mix.SetEnabled(EGroup::Trails, true);
	Mix.SetLevel(EGroup::Trails, .8f);
	GConfig->UnloadFile(Ini);
	Director->Trail(Piece, 1, 950, .35f);
	Director->UpdateWakes();
	Piece->SetPuckEffects({0,0,0});
	Director->UpdateWakes();
	TestTrue(TEXT("Stop on unequip"), Director->Wakes.IsEmpty());
	const int32 BeforePack = Director->ActiveVoices.Num();
	for (int32 I=0; I<24; ++I)
	{
		auto* Moving = World->SpawnActor<AFlickPiece>();
		if (!TestNotNull(TEXT("Moving puck"), Moving)) break;
		Moving->SetPuckEffects({1,0,0});
		Director->Trail(Moving, 1, 150 + 20*I, .35f);
	}
	Director->UpdateWakes();
	TestEqual(TEXT("Full 3v3 kickoff has six trail voices at most"), Director->ActiveVoices.Num(), BeforePack+6);
	Director->UpdateWakes();
	TestEqual(TEXT("Sustained trails reuse the same voices"), Director->ActiveVoices.Num(), BeforePack+6);
	auto* Arena = World->SpawnActor<AFlickTestArena>();
	Arena->InitializeTestArena(650,50,250);
	if (!Arena->HasActorBegunPlay()) Arena->DispatchBeginPlay();
	Arena->BeginReplayPresentation();
	TArray<float> Lifts;
	Lifts.Init(0.f, AFlickTestArena::MaxMechanismCount);
	Arena->ApplyReplayDividerState(0, Lifts);
	const int32 Start = Director->ActiveVoices.Num();
	auto Lift = [Arena,&Lifts](bool bUp, float Fraction)
	{
		Lifts[0] = Fraction;
		Arena->ApplyReplayDividerState(bUp ? 1 : 0, Lifts);
	};
	// Lower keyframe says down until the first raised frame is reached.
	Lift(false, .2f);
	Lift(true, .99f);
	TestEqual(TEXT("Travel only until visibly up"), Director->ActiveVoices.Num(), Start+1);
	Lift(true, 1.f);
	Lift(true, 1.f);
	TestEqual(TEXT("Exactly one raised lock"), Director->ActiveVoices.Num(), Start+2);
	Lift(false, .7f);
	Lift(false, .01f);
	TestEqual(TEXT("No early lower lock"), Director->ActiveVoices.Num(), Start+3);
	Lift(false, 0.f);
	Lift(false, 0.f);
	TestEqual(TEXT("Exactly one retracted lock"), Director->ActiveVoices.Num(), Start+4);
	Arena->EndReplayPresentation();
	TestEqual(TEXT("Restore silently"), Director->ActiveVoices.Num(), Start+4);
	Arena->BeginReplayPresentation();
	Lift(true, 1.f);
	Lift(true, 1.f);
	TestEqual(TEXT("Seeking to a raised starting board is silent"), Director->ActiveVoices.Num(), Start+4);
	Arena->EndReplayPresentation();
	Director->EndPlay(EEndPlayReason::LevelTransition);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
