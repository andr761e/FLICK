#include "Audio/FlickAudioDirector.h"
#include "Audio/FlickSoundBank.h"
#include "Audio/FlickSoundMix.h"
#include "Components/AudioComponent.h"
#include "Core/FlickKnockoutStyle.h"
#include "Core/FlickLog.h"
#include "Core/FlickSpawnStyle.h"
#include "Core/FlickTrailStyle.h"
#include "EngineUtils.h"
#include "Game/FlickReplaySubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Pieces/FlickPiece.h"
#include "Sound/SoundWaveProcedural.h"

AFlickAudioDirector* AFlickAudioDirector::Find(UWorld* World)
{
	if (World && World->GetNetMode() != NM_DedicatedServer && World->bAllowAudioPlayback)
		for (TActorIterator<AFlickAudioDirector> It(World); It; ++It)
			if (IsValid(*It)) return *It;
	return nullptr;
}

bool AFlickAudioDirector::SuppressWorldAudio() const
{
	if (GetNetMode() == NM_DedicatedServer || !GetWorld()->bAllowAudioPlayback) return true;
	if (GetWorld()->IsPlayingReplay() && GetGameInstance())
		if (const auto* Replay = GetGameInstance()->GetSubsystem<UFlickReplaySubsystem>())
			return Replay->IsLoadingTheatre() || Replay->IsSeeking() || Replay->IsPaused();
	return false;
}

bool AFlickAudioDirector::Admit(int32 Id, float Interval)
{
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (const float* Last = RecentEvents.Find(Id); Last && Now - *Last < Interval) return false;
	RecentEvents.Add(Id, Now);
	return true;
}

UAudioComponent* AFlickAudioDirector::Sample(int32 Id, float Gain, float Pitch, const FVector* Position, bool bInterface)
{
	if (!bInterface && SuppressWorldAudio()) return nullptr;
	const float Volume = Gain * FlickSoundMix::Local().Gain(FlickSoundMix::SampleGroup(Id))
		* (bInterface ? GetInterfaceVolume() : GetEffectsVolume());
	if (Volume <= KINDA_SMALL_NUMBER) return nullptr;
	UE_LOG(LogFlick, VeryVerbose, TEXT("Sound event %d gain %.3f pitch %.3f"), Id, Volume, Pitch);
	return SpawnVoice(PcmVoice(FlickSoundBank::Get(Id)), Volume, Pitch, Position);
}

void AFlickAudioDirector::Menu(UWorld* World, EFlickMenuCue Cue)
{
	auto* Director = Find(World);
	if (!Director) return;
	switch (Cue)
	{
	case EFlickMenuCue::Select: Director->PlayUi(true); break;
	case EFlickMenuCue::Equip: Director->Sample(FlickSoundBank::Equip, .54f, 1, nullptr, true); break;
	case EFlickMenuCue::Promotion: Director->Sample(FlickSoundBank::Promotion, .67f, 1, nullptr, true); break;
	case EFlickMenuCue::Challenge: Director->Sample(FlickSoundBank::Challenge, .48f, 1, nullptr, true); break;
	}
}

void AFlickAudioDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFlickAudioDirector, MatchFoundAt);
}

void AFlickAudioDirector::NotifyMatchFound()
{
	// An RPC during PostLogin can precede the guest's actor channel.
	if (!HasAuthority()) return;
	MatchFoundAt = GetWorld()->GetTimeSeconds();
	ForceNetUpdate();
	OnRep_MatchFound();
}

void AFlickAudioDirector::OnRep_MatchFound()
{
	if (MatchFoundAt >= 0 && GetNetMode() != NM_DedicatedServer && !GetWorld()->IsPlayingReplay()
		&& Admit(FlickSoundBank::MatchFound, 2.f))
		Sample(FlickSoundBank::MatchFound, .62f, 1, nullptr, true);
}

void AFlickAudioDirector::PlayContact(const AFlickPiece& A, const AFlickPiece* B, float Impulse,
	const FVector& Location, bool bBob, bool bDivider)
{
	if (!HasAuthority() || !FMath::IsFinite(Impulse)) return;
	const float Strength = FlickSoundBank::ContactStrength(Impulse, A.PieceMassKg, B ? B->PieceMassKg : 0.f);
	if (Strength <= 0.f) return;
	// Separate contact audio from the slower camera/HUD feedback throttle.
	// A light tap must not swallow a harder collision in the same physics step.
	float& Last = B ? LastImpactTime : LastRimImpactTime;
	float& Previous = B ? LastImpactStrength : LastRimStrength;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - Last < (B ? .034f : .049f) && Strength < Previous + .20f) return;
	Last = Now;
	Previous = Strength;
	const auto TypeA = bBob ? EFlickPieceArchetype::Standard : A.GetArchetype();
	const auto TypeB = B && !bBob ? B->GetArchetype() : EFlickPieceArchetype::Standard;
	if (!B && !bBob && !bDivider)
	{
		// The ordinary arena rim retains its existing procedural sound.
		PlayGenerated(EFlickGeneratedSoundKind::RimImpact, .16f + .26f*Strength,
			420.f - 175.f*Strength, .10f + .68f*Strength, 1.f, &Location, GetArchetypeTimbre(TypeA), Strength);
		return;
	}
	const int32 First = B ? FlickSoundBank::Puck(TypeA) : (bBob ? FlickSoundBank::Rail : FlickSoundBank::Barrier);
	const int32 Second = B ? FlickSoundBank::Puck(TypeB) : 0;
	// Pitch variation is cosmetic only. Never advance gameplay RNG.
	const float Variation = ((SoundSeed++ % 11) - 5) * .004f;
	MulticastContact(First, Second, Strength, 1.055f - .085f * Strength + Variation, Location);
}

void AFlickAudioDirector::MulticastContact_Implementation(uint16 First, uint16 Second, float Strength,
	float Pitch, FVector_NetQuantize Location)
{
	if (SuppressWorldAudio()) return;
	const float Gain = GetEffectsVolume() * FlickSoundMix::Local().Gain(FlickSoundMix::SampleGroup(First))
		* (.075f + .86f * FMath::Pow(Strength, .72f));
	if (Gain <= KINDA_SMALL_NUMBER) return;
	UE_LOG(LogFlick, VeryVerbose, TEXT("Sound contact %d/%d drive %.3f gain %.3f"), First, Second, Strength, Gain);
	const auto Samples = FlickSoundBank::ContactSamples(First, Second, Strength);
	auto* Sound = Samples.IsEmpty() ? CreateSound(Second ? EFlickGeneratedSoundKind::Impact :
		EFlickGeneratedSoundKind::RimImpact, .25f, 180.f, 173, .5f, Strength) : PcmVoice(Samples);
	SpawnVoice(Sound, Gain, Pitch, &Location);
}

UAudioComponent* AFlickAudioDirector::Divider(const FVector& Location, bool bRising, float TravelTime)
{
	const int32 Id = bRising ? FlickSoundBank::Raise : FlickSoundBank::Lower;
	if (TravelTime <= 0.f) return Sample(Id, .63f, 1.f, &Location);
	const int32 Motor = Id + FlickSoundBank::LeadIn;
	return Sample(Motor, .36f, FMath::Clamp(FlickSoundBank::Length(Motor) / TravelTime, .25f, 2.f), &Location);
}

void AFlickAudioDirector::Arrival(int32 Style, const FVector& Location, float SecondsRemaining)
{
	if (Style < 0 || Style >= FlickSpawnStyle::Count || SuppressWorldAudio()) return;
	const bool bGather = SecondsRemaining > 0;
	const int32 Id = FlickSoundBank::FirstSpawn + Style + (bGather ? FlickSoundBank::LeadIn : 0);
	// One shared layer per synchronized finish, even in a 24-puck opening.
	if (!Admit(Id, .24f)) return;
	const float Pitch = bGather ? FMath::Clamp(FlickSoundBank::Length(Id) / SecondsRemaining, .8f, 1.5f) : 1.f;
	Sample(Id, bGather ? .29f : Style ? .44f : .31f, Pitch, &Location);
}

void AFlickAudioDirector::Knockout(int32 Style, const FVector& Location, float Strength, bool bRelease)
{
	if (Style < 0 || Style >= FlickKnockoutStyle::Count || SuppressWorldAudio()) return;
	const auto& Look = FlickKnockoutStyle::Get(Style);
	const bool bPull = Look.Pattern == FlickKnockoutStyle::EPattern::Vortex && !bRelease;
	const int32 Id = FlickSoundBank::FirstKnockout + Style + (bPull ? FlickSoundBank::LeadIn : 0);
	if (!Admit(Id, .055f)) return;
	const float Gain = FMath::Lerp(.25f, .58f, FMath::Clamp(Strength, 0.f, 1.f));
	Sample(Id, bPull ? Gain * .74f : Gain, 1.f, &Location);
}

void AFlickAudioDirector::Trail(AFlickPiece* Piece, int32 Style, float Speed, float Lifetime)
{
	if (!IsValid(Piece) || Style <= 0 || Style >= FlickTrailStyle::Count || !FMath::IsFinite(Speed) || Speed <= 12.f) return;
	FWake* Wake = Wakes.FindByPredicate([Piece](const FWake& W){ return W.Piece.Get() == Piece; });
	if (!Wake)
	{
		if (SuppressWorldAudio() || GetEffectsVolume() <= 0 || FlickSoundMix::Local().Gain(FlickSoundMix::EGroup::Trails) <= 0) return;
		Wake = &Wakes.AddDefaulted_GetRef();
		Wake->Piece = Piece;
	}
	const int32 Id = FlickSoundBank::FirstTrail + Style - 1;
	if (Wake->Sample != Id && Wake->Voice.IsValid())
	{
		Wake->Voice->FadeOut(.025f, 0);
		Wake->Voice.Reset();
	}
	Wake->Sample = Id;
	Wake->Release = FMath::Clamp(Lifetime*.44f, .09f, .28f);
	Wake->LastMotion = GetWorld()->GetTimeSeconds();
	Wake->Speed = Speed;
}

void AFlickAudioDirector::UpdateWakes()
{
	const bool bSilent = SuppressWorldAudio();
	const float Now = GetWorld()->GetTimeSeconds();
	const float Mix = GetEffectsVolume() * FlickSoundMix::Local().Gain(FlickSoundMix::EGroup::Trails);
	// Limit the moving bed so it never consumes the whole mixer on kickoff.
	if (Wakes.IsEmpty()) return;
	// Small hysteresis keeps equally fast pieces from stealing a voice every tick.
	Wakes.Sort([](const FWake& A, const FWake& B)
	{
		return A.Speed * (A.Voice.IsValid() ? 1.08f : 1.f) > B.Speed * (B.Voice.IsValid() ? 1.08f : 1.f);
	});
	constexpr int32 MaxWakes = 6;
	const float Headroom = .32f / FMath::Sqrt(float(FMath::Min(MaxWakes, Wakes.Num())));
	for (int32 I = Wakes.Num()-1; I >= 0; --I)
	{
		FWake& W = Wakes[I];
		AFlickPiece* Piece = W.Piece.Get();
		UAudioComponent* Voice = W.Voice.Get();
		const float Age = Now - W.LastMotion;
		if (bSilent || Mix <= 0 || !Piece || Piece->IsHidden()
			|| Piece->GetPuckEffect(0) != W.Sample - FlickSoundBank::FirstTrail + 1
			|| Age >= W.Release || I >= MaxWakes)
		{
			if (Voice) Voice->FadeOut(.035f, 0.f);
			Wakes.RemoveAtSwap(I, 1, EAllowShrinking::No);
			continue;
		}
		const float Drive = FMath::SmoothStep(30.f, 570.f, W.Speed);
		const float Pitch = .81f + .35f*Drive;
		const float Gain = Mix * Headroom * (.12f + .88f*Drive) * (1.f - FMath::SmoothStep(.04f, W.Release, Age));
		const FVector Position = Piece->GetActorLocation();
		const auto Loop = FlickSoundBank::Get(W.Sample);
		if (!Voice)
		{
			Voice = SpawnVoice(PcmVoice(Loop), Gain * .2f, Pitch, &Position);
			if (!Voice) continue;
			UE_LOG(LogFlick, VeryVerbose, TEXT("Sound trail %d speed %.1f"), W.Sample, W.Speed);
			W.Voice = Voice;
			// A sustained voice ends by release/destruction rather than a fixed deadline.
			ActiveVoices.Last().StopAt = TNumericLimits<double>::Max();
		}
		Voice->SetWorldLocation(Position);
		Voice->SetPitchMultiplier(Pitch);
		// AdjustVolume is a second, multiplicative fader. Smooth the actual
		// source gain here so starts, release and live sliders share one scale.
		Voice->SetVolumeMultiplier(FMath::FInterpTo(Voice->VolumeMultiplier, Gain, GetWorld()->GetDeltaSeconds(), 34.f));
		if (auto* Wave = Cast<USoundWaveProcedural>(Voice->Sound);
			Wave && Wave->GetAvailableAudioByteCount() < FlickSoundSynthesis::SampleRate / 2)
			Wave->QueueAudio(reinterpret_cast<const uint8*>(Loop.GetData()), Loop.Num() * sizeof(int16));
	}
}
