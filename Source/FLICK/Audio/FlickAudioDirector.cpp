#include "Audio/FlickAudioDirector.h"
#include "Audio/FlickSoundBank.h"
#include "Audio/FlickSoundMix.h"
#include "Player/FlickPlayerController.h"

#include "Components/AudioComponent.h"
#include "Game/FlickGameInstance.h"
#include "Game/FlickReplaySubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

AFlickAudioDirector::AFlickAudioDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	// Interval ticks depend on game time and can stall while paused, even with
	// bTickEvenWhenPaused. UI/replay voices still need real-time cleanup then.
	PrimaryActorTick.TickInterval = 0.0f;
	bReplicates = true;
	bAlwaysRelevant = true;
}

void AFlickAudioDirector::BeginPlay()
{
	Super::BeginPlay();
	// One cached read before the first shot, shared across world transitions.
	if (GetNetMode() != NM_DedicatedServer) FlickSoundBank::Get(FlickSoundBank::Select);
}

void AFlickAudioDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Expire the invitation so reconnects during gameplay stay quiet.
	if (MatchFoundAt >= 0 && HasAuthority() && GetWorld()->GetTimeSeconds() - MatchFoundAt > 5.f)
		MatchFoundAt = -1.f;
	UpdateVoices(FPlatformTime::Seconds(), UGameplayStatics::IsGamePaused(this));
	if (!Wakes.IsEmpty()) UpdateWakes();
	if (!bReplayMusicActive || !IsValid(ReplayMusicComponent)) return;
	const auto* Settings = GetGameInstance<UFlickGameInstance>();
	ReplayMusicComponent->SetVolumeMultiplier(Settings
		? (Settings->IsReplayMusicMutedForStreaming() ? 0.0f : 0.72f * Settings->GetMasterVolume() * Settings->GetMusicVolume()) : 0.72f);
}

void AFlickAudioDirector::TrackVoice(UAudioComponent* Component, float Duration, float Pitch, bool bPauseWithGame)
{
	if (!Component) return;
	const double Now = FPlatformTime::Seconds();
	if (ActiveVoices.IsEmpty()) LastVoiceUpdate = Now;
	FFlickActiveAudioVoice& Voice = ActiveVoices.AddDefaulted_GetRef();
	Voice.Component = Component;
	// Allow the queued mixer buffers to play their tail, including pitched cues.
	Voice.StopAt = Now + Duration / FMath::Max(Pitch, .01f) + .15f;
	Voice.bPauseWithGame = bPauseWithGame;
}

void AFlickAudioDirector::UpdateVoices(double Now, bool bPaused)
{
	const double Delta = FMath::Max(0.0, Now - LastVoiceUpdate);
	LastVoiceUpdate = Now;
	for (int32 Index = ActiveVoices.Num() - 1; Index >= 0; --Index)
	{
		FFlickActiveAudioVoice& Voice = ActiveVoices[Index];
		if (bPaused && Voice.bPauseWithGame) Voice.StopAt += Delta;
		if (!IsValid(Voice.Component) || !Voice.Component->IsPlaying() || Now >= Voice.StopAt)
		{
			if (Voice.Component == ReplayMusicComponent)
			{
				bReplayMusicActive = false;
				ReplayMusicComponent = nullptr;
				ReplayMusicSound = nullptr;
			}
			if (IsValid(Voice.Component))
			{
				Voice.Component->Stop();
				Voice.Component->DestroyComponent();
			}
			ActiveVoices.RemoveAtSwap(Index, 1, EAllowShrinking::No);
		}
	}
}

void AFlickAudioDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	for (const FFlickActiveAudioVoice& Voice : ActiveVoices)
		if (IsValid(Voice.Component))
		{
			Voice.Component->Stop();
			Voice.Component->DestroyComponent();
		}
	Wakes.Reset();
	ActiveVoices.Empty();
	ReplayMusicComponent = nullptr;
	ReplayMusicSound = nullptr;
	bReplayMusicActive = false;
	Super::EndPlay(Reason);
}

void AFlickAudioDirector::PlayUi(const bool bConfirm)
{
	if (!Admit(FlickSoundBank::Select, .025f))
	{
		return;
	}
	PlayGenerated(
		bConfirm ? EFlickGeneratedSoundKind::UiConfirm : EFlickGeneratedSoundKind::UiNavigate,
		bConfirm ? 0.18f : 0.055f,
		bConfirm ? 587.33f : 740.0f,
		bConfirm ? 0.46f : 0.27f,
		1.0f,
		nullptr,
		bConfirm ? 0.62f : 0.78f,
		bConfirm ? 0.9f : 0.68f);
}

float AFlickAudioDirector::GetArchetypeTimbre(const EFlickPieceArchetype Archetype) const
{
	switch (Archetype)
	{
	case EFlickPieceArchetype::Heavy: return 0.14f;
	case EFlickPieceArchetype::Blocker: return 0.24f;
	case EFlickPieceArchetype::Toppler: return 0.32f;
	case EFlickPieceArchetype::Grippy: return 0.42f;
	case EFlickPieceArchetype::Standard: return 0.5f;
	case EFlickPieceArchetype::Slider: return 0.64f;
	case EFlickPieceArchetype::Bouncer: return 0.74f;
	case EFlickPieceArchetype::Striker: return 0.84f;
	case EFlickPieceArchetype::Compact: return 0.92f;
	default: return 0.5f;
	}
}

void AFlickAudioDirector::PlayLaunch(
	const EFlickPieceArchetype Archetype,
	const float Power,
	const FVector& Location)
{
	const float SafePower = FMath::Clamp(Power, 0.0f, 1.0f);
	float Frequency = 170.0f;
	float Pitch = 1.0f;
	switch (Archetype)
	{
	case EFlickPieceArchetype::Heavy:
		Frequency = 105.0f;
		Pitch = 0.88f;
		break;
	case EFlickPieceArchetype::Striker:
		Frequency = 255.0f;
		Pitch = 1.12f;
		break;
	case EFlickPieceArchetype::Grippy:
		Frequency = 145.0f;
		Pitch = 0.95f;
		break;
	case EFlickPieceArchetype::Slider:
		Frequency = 205.0f;
		Pitch = 1.04f;
		break;
	case EFlickPieceArchetype::Blocker:
		Frequency = 125.0f;
		Pitch = 0.91f;
		break;
	case EFlickPieceArchetype::Compact:
		Frequency = 285.0f;
		Pitch = 1.16f;
		break;
	case EFlickPieceArchetype::Bouncer:
		Frequency = 235.0f;
		Pitch = 1.09f;
		break;
	case EFlickPieceArchetype::Toppler:
		Frequency = 132.0f;
		Pitch = 0.92f;
		break;
	case EFlickPieceArchetype::Standard:
	default:
		break;
	}
	PlayGenerated(
		EFlickGeneratedSoundKind::Launch,
		FMath::Lerp(0.16f, 0.30f, SafePower),
		Frequency,
		FMath::Lerp(0.46f, 0.95f, SafePower),
		Pitch,
		&Location,
		GetArchetypeTimbre(Archetype),
		SafePower);
}

void AFlickAudioDirector::PlayRingOut(const FVector& Location)
{
	PlayGenerated(EFlickGeneratedSoundKind::RingOut, 0.56f, 220.0f, 0.76f, 1.0f, &Location, 0.5f, 1.0f);
}

void AFlickAudioDirector::PlayTurn(const EFlickTeam Team)
{
	PlayGenerated(
		EFlickGeneratedSoundKind::Turn,
		0.3f,
		Team == EFlickTeam::Player2 ? 440.0f : 587.33f,
		0.40f,
		1.0f);
}

void AFlickAudioDirector::PlayRoundResult(
	const EFlickTeam Winner,
	const bool bDraw,
	const bool bSeriesComplete)
{
	if (bSeriesComplete && !bDraw && Winner != EFlickTeam::None)
	{
		MulticastVictory(Winner);
		return;
	}
	const float Root = bDraw ? 293.66f : (Winner == EFlickTeam::Player2 ? 440.0f : 587.33f);
	PlayGenerated(
		bSeriesComplete ? EFlickGeneratedSoundKind::MatchWin : EFlickGeneratedSoundKind::RoundWin,
		bSeriesComplete ? 1.4f : 0.78f,
		Root,
		bSeriesComplete ? 0.80f : 0.64f,
		1.0f);
}

void AFlickAudioDirector::MulticastVictory_Implementation(EFlickTeam Winner)
{
	if (SuppressWorldAudio()) return;
	const auto* PC = Cast<AFlickPlayerController>(GetWorld()->GetFirstPlayerController());
	const EFlickTeam Team = PC ? PC->GetLocalTeam() : EFlickTeam::None;
	if ((Team == Winner || (Team == EFlickTeam::None && GetNetMode() == NM_Standalone))
		&& Sample(FlickSoundBank::Victory, .76f, 1.f, nullptr)) return;

	// Keep the existing result sting for a loss or spectator viewpoint.
	FFlickAudioCue Cue;
	Cue.Kind = uint8(EFlickGeneratedSoundKind::MatchWin);
	Cue.Duration = 1.4f;
	Cue.Frequency = Winner == EFlickTeam::Player2 ? 440.f : 587.33f;
	Cue.Volume = .8f;
	PlayLocalCue(Cue);
}

void AFlickAudioDirector::PlaySwitch(const FVector& Location)
{
	PlayGenerated(EFlickGeneratedSoundKind::Switch, 0.28f, 660.0f, 0.55f, 1.0f, &Location);
}

void AFlickAudioDirector::PlayPocket(const FVector& Location)
{
	PlayGenerated(EFlickGeneratedSoundKind::Pocket, 0.55f, 392.0f, 0.7f, 1.0f, &Location);
}

void AFlickAudioDirector::PlayLocalNotification(const bool bOwnTurn)
{
	FFlickAudioCue Cue;
	Cue.Kind = static_cast<uint8>(bOwnTurn ? EFlickGeneratedSoundKind::OwnTurn : EFlickGeneratedSoundKind::TeamPing);
	Cue.Duration = bOwnTurn ? 0.48f : 0.22f;
	Cue.Frequency = bOwnTurn ? 523.25f : 880.0f;
	Cue.Volume = bOwnTurn ? 0.55f : 0.35f;
	Cue.Seed = SoundSeed++;
	PlayLocalCue(Cue);
}

void AFlickAudioDirector::PlayReplayMusic(const float Duration, const EFlickTeam WinningTeam)
{
	if (HasAuthority()) MulticastReplayMusic(Duration, WinningTeam, false);
}

void AFlickAudioDirector::MulticastReplayMusic_Implementation(float Duration, EFlickTeam WinningTeam, bool bStop)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bStop)
	{
		bReplayMusicActive = false;
		if (IsValid(ReplayMusicComponent)) ReplayMusicComponent->FadeOut(0.32f, 0.0f);
	}
	else PlayReplayMusicLocal(Duration, WinningTeam);
}

void AFlickAudioDirector::PlayReplayMusicLocal(const float Duration, const EFlickTeam WinningTeam)
{
	if(GetWorld()->IsPlayingReplay()) if(const auto* Replay=GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>();Replay&&Replay->IsLoadingTheatre()) return;
	bReplayMusicActive = false;
	if (IsValid(ReplayMusicComponent)) ReplayMusicComponent->FadeOut(0.32f, 0.0f);
	const UFlickGameInstance* Settings = Cast<UFlickGameInstance>(GetGameInstance());
	if (Settings && Settings->IsReplayMusicMutedForStreaming())
	{
		return;
	}
	const float MixedVolume = 0.72f * (Settings ? Settings->GetMasterVolume() * Settings->GetMusicVolume() : 1.0f);
	if (MixedVolume <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float Root = WinningTeam == EFlickTeam::Player2 ? 92.50f : 110.0f;
	USoundWaveProcedural* Sound = CreateSound(
		EFlickGeneratedSoundKind::ReplayMusic,
		// Leave a short musical tail for the replay-to-round transition. The
		// previous exact-duration buffer could run dry a frame before the round
		// result cue, producing an intermittent and very obvious audio hole.
		FMath::Clamp(Duration + 0.45f, 1.25f, 8.0f),
		Root,
		173,
		0.62f,
		1.0f);
	if (!Sound)
	{
		return;
	}
	Sound->SoundGroup = SOUNDGROUP_Music;
	ReplayMusicSound = Sound;
	ReplayMusicComponent = UGameplayStatics::SpawnSound2D(this, Sound, MixedVolume, 1.0f, 0.0f, nullptr, false, false);
	TrackVoice(ReplayMusicComponent, Sound->Duration, 1.0f, false);
	bReplayMusicActive = IsValid(ReplayMusicComponent);
}

void AFlickAudioDirector::StopReplayMusic()
{
	if (HasAuthority()) MulticastReplayMusic(0, EFlickTeam::None, true);
}

USoundWaveProcedural* AFlickAudioDirector::CreateSound(
	const EFlickGeneratedSoundKind Kind,
	const float Duration,
	const float BaseFrequency,
	const int32 Seed,
	const float Timbre,
	const float Intensity)
{
	return PcmVoice(FlickSoundSynthesis::Render(Kind, Duration, BaseFrequency, Seed, Timbre, Intensity));
}

USoundWaveProcedural* AFlickAudioDirector::PcmVoice(TConstArrayView<int16> Samples)
{
	if (Samples.IsEmpty()) return nullptr;

	USoundWaveProcedural* Sound = NewObject<USoundWaveProcedural>(this);
	Sound->SetSampleRate(FlickSoundSynthesis::SampleRate);
	Sound->NumChannels = 1;
	Sound->Duration = float(Samples.Num()) / FlickSoundSynthesis::SampleRate;
	Sound->SoundGroup = SOUNDGROUP_Effects;
	Sound->bLooping = false;
	Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
	return Sound;
}

void AFlickAudioDirector::PlayGenerated(
	const EFlickGeneratedSoundKind Kind,
	const float Duration,
	const float BaseFrequency,
	const float Volume,
	const float Pitch,
	const FVector* Location,
	const float Timbre,
	const float Intensity)
{
	FFlickAudioCue Cue;
	Cue.Kind = static_cast<uint8>(Kind);
	Cue.Duration = Duration;
	Cue.Frequency = BaseFrequency;
	Cue.Volume = Volume;
	Cue.Pitch = Pitch;
	Cue.bSpatial = Location != nullptr;
	Cue.Location = Location ? *Location : FVector::ZeroVector;
	Cue.Timbre = Timbre;
	Cue.Intensity = Intensity;
	Cue.Seed = SoundSeed++;
	if (Kind == EFlickGeneratedSoundKind::UiNavigate || Kind == EFlickGeneratedSoundKind::UiConfirm)
		PlayLocalCue(Cue);
	else if (HasAuthority())
	{
		if (Kind == EFlickGeneratedSoundKind::Impact || Kind == EFlickGeneratedSoundKind::RimImpact)
			MulticastImpactCue(Cue);
		else MulticastImportantCue(Cue);
	}
}

void AFlickAudioDirector::MulticastImpactCue_Implementation(const FFlickAudioCue& Cue) { PlayLocalCue(Cue); }
void AFlickAudioDirector::MulticastImportantCue_Implementation(const FFlickAudioCue& Cue) { PlayLocalCue(Cue); }

void AFlickAudioDirector::PlayLocalCue(const FFlickAudioCue& Cue)
{
	if(GetWorld()->IsPlayingReplay()) if(const auto* Replay=GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>();Replay&&Replay->IsLoadingTheatre()) return;
	if (GetNetMode() == NM_DedicatedServer) return;
	const EFlickGeneratedSoundKind Kind = static_cast<EFlickGeneratedSoundKind>(Cue.Kind);
	const bool bInterfaceSound = Kind == EFlickGeneratedSoundKind::UiNavigate
		|| Kind == EFlickGeneratedSoundKind::UiConfirm || Kind == EFlickGeneratedSoundKind::TeamPing
		|| Kind == EFlickGeneratedSoundKind::OwnTurn;
	if (!FlickSoundMix::Local().Enabled(FlickSoundMix::GeneratedGroup(Kind))) return;
	const float MixedVolume = Cue.Volume * (bInterfaceSound ? GetInterfaceVolume() : GetEffectsVolume());
	if (MixedVolume <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	if (!bInterfaceSound && SuppressWorldAudio()) return;
	int32 Id = 0;
	switch (Kind)
	{
	case EFlickGeneratedSoundKind::UiConfirm: Id = FlickSoundBank::Select; break;
	case EFlickGeneratedSoundKind::Switch: Id = FlickSoundBank::Switch; break;
	case EFlickGeneratedSoundKind::RingOut: Id = FlickSoundBank::RingOut; break;
	case EFlickGeneratedSoundKind::Pocket: Id = FlickSoundBank::Pocket; break;
	default: break;
	}
	if (Id && !FlickSoundBank::Get(Id).IsEmpty())
	{
		// Leave room for the cosmetic burst over the ring-out / pocket cue.
		const float Balance = Id == FlickSoundBank::RingOut ? .49f : Id == FlickSoundBank::Pocket ? .84f : 1.f;
		if (Id == FlickSoundBank::Select || Admit(Id, .035f))
			Sample(Id, Cue.Volume * Balance, Cue.Pitch, Cue.bSpatial ? &Cue.Location : nullptr, bInterfaceSound);
		return;
	}
	USoundWaveProcedural* Sound = CreateSound(Kind, Cue.Duration, Cue.Frequency, Cue.Seed, Cue.Timbre, Cue.Intensity);
	if (!Sound)
	{
		return;
	}

	SpawnVoice(Sound, MixedVolume, Cue.Pitch, Cue.bSpatial ? &Cue.Location : nullptr);
}

UAudioComponent* AFlickAudioDirector::SpawnVoice(USoundWaveProcedural* Sound, float MixedVolume, float Pitch, const FVector* Position)
{
	if (!Sound) return nullptr;
	if (Position)
	{
		if (!SpatialAttenuation)
		{
			SpatialAttenuation = NewObject<USoundAttenuation>(this, TEXT("RuntimeArenaAttenuation"));
			SpatialAttenuation->Attenuation.bAttenuate = true;
			SpatialAttenuation->Attenuation.bSpatialize = true;
			SpatialAttenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
			SpatialAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
			// The gameplay camera is roughly 2,200 units from board center and can
			// be farther from pucks on the opposite edge. Keep the entire arena in
			// the full-volume region; spatialization still supplies direction.
			SpatialAttenuation->Attenuation.AttenuationShapeExtents = FVector(3600.0f, 0.0f, 0.0f);
			SpatialAttenuation->Attenuation.FalloffDistance = 2400.0f;
		}
		UAudioComponent* Voice = UGameplayStatics::SpawnSoundAtLocation(
			this,
			Sound,
			*Position,
			FRotator::ZeroRotator,
			MixedVolume,
			Pitch,
			0.0f,
			SpatialAttenuation, nullptr, false);
		TrackVoice(Voice, Sound->Duration, Pitch, true);
		return Voice;
	}
	else
	{
		UAudioComponent* Voice = UGameplayStatics::SpawnSound2D(this, Sound, MixedVolume, Pitch, 0.0f, nullptr, false, false);
		TrackVoice(Voice, Sound->Duration, Pitch, false);
		return Voice;
	}
}

float AFlickAudioDirector::GetEffectsVolume() const
{
	const UFlickGameInstance* FlickGameInstance = GetGameInstance<UFlickGameInstance>();
	return FlickGameInstance
		? FlickGameInstance->GetMasterVolume() * FlickGameInstance->GetEffectsVolume()
		: 1.0f;
}

float AFlickAudioDirector::GetInterfaceVolume() const
{
	const UFlickGameInstance* FlickGameInstance = GetGameInstance<UFlickGameInstance>();
	return FlickGameInstance
		? FlickGameInstance->GetMasterVolume() * FlickGameInstance->GetInterfaceVolume()
		: 1.0f;
}
