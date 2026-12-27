#pragma once

#include "CoreMinimal.h"
#include "Core/FlickTypes.h"
#include "Audio/FlickSoundSynthesis.h"
#include "GameFramework/Actor.h"
#include "FlickAudioDirector.generated.h"

class USoundWaveProcedural;
class USoundAttenuation;
class UAudioComponent;
class AFlickPiece;

enum class EFlickMenuCue : uint8 { Select, Equip, Promotion, Challenge };

// Replicate the small sound description, never generated PCM or gameplay state.
USTRUCT()
struct FFlickAudioCue
{
	GENERATED_BODY()
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() float Duration = 0;
	UPROPERTY() float Frequency = 0;
	UPROPERTY() float Volume = 0;
	UPROPERTY() float Pitch = 1;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() bool bSpatial = false;
	UPROPERTY() float Timbre = 0.5f;
	UPROPERTY() float Intensity = 1;
	UPROPERTY() int32 Seed = 173;
};

// Procedural waves are streams: draining their PCM does not finish the voice.
USTRUCT()
struct FFlickActiveAudioVoice
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Component;
	double StopAt = 0;
	bool bPauseWithGame = false;
};

UCLASS(NotBlueprintable)
class FLICK_API AFlickAudioDirector : public AActor
{
	GENERATED_BODY()

public:
	AFlickAudioDirector();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void PlayUi(bool bConfirm);
	void PlayLaunch(EFlickPieceArchetype Archetype, float Power, const FVector& Location);
	static AFlickAudioDirector* Find(UWorld* World);
	static void Menu(UWorld* World, EFlickMenuCue Cue);
	void PlayContact(const AFlickPiece& A, const AFlickPiece* B, float Impulse, const FVector& Location, bool bBob, bool bDivider);
	void Trail(AFlickPiece* Piece, int32 Style, float Speed, float Lifetime);
	void Arrival(int32 Style, const FVector& Location, float SecondsRemaining);
	void Knockout(int32 Style, const FVector& Location, float Strength, bool bRelease);
	UAudioComponent* Divider(const FVector& Location, bool bRising, float TravelTime);
	void PlayRingOut(const FVector& Location);
	void PlayTurn(EFlickTeam Team);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void NotifyMatchFound();
	void PlayRoundResult(EFlickTeam Winner, bool bDraw, bool bSeriesComplete);
	void PlayReplayMusic(float Duration, EFlickTeam WinningTeam);
	void StopReplayMusic();
	void PlaySwitch(const FVector& Location);
	void PlayPocket(const FVector& Location);
	// Local-only: team ping audio must never leak to opponents or spectators.
	void PlayLocalNotification(bool bOwnTurn);

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FFlickAudioLifecycleTest;
	friend class FFlickSoundIntegrationTest;
#endif
	struct FWake
	{
		TWeakObjectPtr<AFlickPiece> Piece;
		TWeakObjectPtr<UAudioComponent> Voice;
		float Speed = 0, Release = 0, LastMotion = 0;
		int32 Sample = 0;
	};
	// Also carried by the initial actor snapshot of the last joining player.
	UPROPERTY(ReplicatedUsing=OnRep_MatchFound)
	float MatchFoundAt = -1.f;
	UFUNCTION()
	void OnRep_MatchFound();

	TArray<FWake> Wakes;
	void UpdateWakes();
	bool SuppressWorldAudio() const;
	TMap<int32, float> RecentEvents;
	bool Admit(int32 Id, float Interval);
	UAudioComponent* Sample(int32 Id, float Gain, float Pitch, const FVector* Position, bool bInterface = false);
	UAudioComponent* SpawnVoice(USoundWaveProcedural* Sound, float Gain, float Pitch, const FVector* Position);
	USoundWaveProcedural* PcmVoice(TConstArrayView<int16> Samples);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastContact(uint16 First, uint16 Second, float Strength, float Pitch, FVector_NetQuantize Location);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastVictory(EFlickTeam Winner);
	void TrackVoice(UAudioComponent* Component, float Duration, float Pitch, bool bPauseWithGame);
	void UpdateVoices(double Now, bool bPaused);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastImpactCue(const FFlickAudioCue& Cue);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastImportantCue(const FFlickAudioCue& Cue);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastReplayMusic(float Duration, EFlickTeam WinningTeam, bool bStop);
	void PlayLocalCue(const FFlickAudioCue& Cue);
	void PlayReplayMusicLocal(float Duration, EFlickTeam WinningTeam);
	USoundWaveProcedural* CreateSound(
		EFlickGeneratedSoundKind Kind,
		float Duration,
		float BaseFrequency,
		int32 Seed,
		float Timbre,
		float Intensity);
	void PlayGenerated(
		EFlickGeneratedSoundKind Kind,
		float Duration,
		float BaseFrequency,
		float Volume,
		float Pitch,
		const FVector* Location = nullptr,
		float Timbre = 0.5f,
		float Intensity = 1.0f);
	float GetArchetypeTimbre(EFlickPieceArchetype Archetype) const;
	float GetEffectsVolume() const;
	float GetInterfaceVolume() const;

	UPROPERTY(Transient)
	TArray<FFlickActiveAudioVoice> ActiveVoices;
	double LastVoiceUpdate = 0;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> SpatialAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ReplayMusicComponent;

	// Kept separately from the rolling one-shot cache so a long replay bed
	// cannot be collected while short launch/impact cues are being generated.
	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> ReplayMusicSound;

	float LastImpactStrength = 0, LastRimStrength = 0;
	float LastImpactTime = -100.0f;
	float LastRimImpactTime = -100.0f;
	int32 SoundSeed = 173;
	bool bReplayMusicActive = false;
};
