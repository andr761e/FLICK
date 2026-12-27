#pragma once

#include "CoreMinimal.h"
#include "Core/FlickTypes.h"
#include "Engine/GameInstance.h"
#include "FlickGameInstance.generated.h"

USTRUCT(BlueprintType)
struct FFlickProfileMatchRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int64 CompletedUnixTime = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	EFlickMatchVariant Variant = EFlickMatchVariant::Classic;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 PlayersPerTeam = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	bool bRanked = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	bool bWon = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	bool bDraw = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Points = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Knockouts = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 DoubleKnockouts = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Shots = 0;

	// Historical appearance, independent of subsequent locker changes.
	EFlickPieceArchetype PortraitType = EFlickPieceArchetype::Standard;
	int32 PortraitSkin = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct FFlickProfileStats
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 MatchesPlayed = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Wins = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Points = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Knockouts = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 DoubleKnockouts = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	int32 Shots = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FLICK|Profile")
	TArray<int32> AccoladeCounts;

	void RecordMatch(int32 MatchPoints, int32 MatchKnockouts, int32 MatchDoubleKnockouts, int32 MatchShots, bool bWon);
	void RecordAccolades(const TArray<int32>& MatchAccoladeCounts);
	int32 GetTotalAccolades() const;
	int32 GetAccoladeCount(EFlickAccolade Accolade) const;
};

enum class EFlickProfileStatsView : uint8
{
	Total,
	Casual,
	Competitive
};

UCLASS()
class FLICK_API UFlickGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void HandleDemoPlaybackFailure(const UE::Net::TNetResult<EReplayResult>& Result) override;
	void NotifyFrontendReady();
	void PrepareTravelPresentation(const FString& StatusText);
	// A one-shot intent, consumed by the frontend after leaving the completed server.
	bool bPostMatchQueuePending = false;
	bool bBrowseMatchmakingFromResults = false;
	EFlickMatchVariant PostMatchQueueVariant = EFlickMatchVariant::Classic;
	int32 PostMatchQueueTeamSize = 1;
	bool bPostMatchQueueRanked = false;
	bool ShouldShowStartupPresentation() const { return !bStartupPresentationComplete; }
	void CompleteStartupPresentation() { bStartupPresentationComplete = true; }

	EFlickMatchVariant GetSelectedMatchVariant() const { return SelectedMatchVariant; }
	EFlickPieceArchetype GetLoadoutPiece(EFlickTeam Team, int32 SlotIndex) const;
	EFlickLineupPreset GetLoadoutPreset(EFlickTeam Team) const;
	EFlickPieceArchetype GetClassLoadoutPiece(EFlickLineupPreset Preset, int32 SlotIndex) const;
	bool IsAimGuideEnabled() const { return bAimGuideEnabled; }
	bool AreImpactEffectsEnabled() const { return bImpactEffectsEnabled; }
	bool IsControlOverviewEnabled() const { return bControlOverviewEnabled; }
	EFlickBotDifficulty GetBotDifficulty() const { return BotDifficulty; }
	float GetCameraShakeIntensity() const { return CameraShakeIntensity; }
	bool IsReplayMusicMutedForStreaming() const { return bReplayMusicMutedForStreaming; }
	float GetMasterVolume() const { return MasterVolume; }
	float GetEffectsVolume() const { return EffectsVolume; }
	float GetInterfaceVolume() const { return InterfaceVolume; }
	float GetMusicVolume() const { return MusicVolume; }
	bool IsMenuRadioEnabled() const { return bMenuRadioEnabled; }
	void SetMusicVolume(float Volume);
	void SetMenuRadioEnabled(bool bEnabled);
	float GetFreeCameraLookSensitivity() const { return FreeCameraLookSensitivity; }
	float GetFreeCameraMoveSensitivity() const { return FreeCameraMoveSensitivity; }
	float GetShotMouseSensitivity() const { return ShotMouseSensitivity; }
	float GetGameplayCameraSensitivity() const { return GameplayCameraSensitivity; }
	float GetGameplayCameraDistance() const { return GameplayCameraDistance; }
	float GetGameplayCameraFieldOfView() const { return GameplayCameraFieldOfView; }
	FString GetClassName(EFlickLineupPreset Preset) const;
	const FFlickProfileStats& GetProfileStats() const { return ProfileStats; }
	const FFlickProfileStats& GetProfileStatsForView(EFlickProfileStatsView View) const;
	const TArray<FFlickProfileMatchRecord>& GetRecentMatches() const { return RecentMatches; }

	void SetSelectedMatchVariant(EFlickMatchVariant Variant);
	void CycleLoadoutPiece(EFlickTeam Team, int32 SlotIndex, int32 Direction);
	void SetLoadoutPiece(EFlickTeam Team, int32 SlotIndex, EFlickPieceArchetype Archetype);
	void ApplyLoadoutPreset(EFlickTeam Team, EFlickLineupPreset Preset);
	void SetClassLoadoutPiece(EFlickLineupPreset Preset, int32 SlotIndex, EFlickPieceArchetype Archetype);
	void SetAimGuideEnabled(bool bEnabled);
	void SetImpactEffectsEnabled(bool bEnabled);
	void SetControlOverviewEnabled(bool bEnabled);
	void SetBotDifficulty(EFlickBotDifficulty Difficulty);
	void SetCameraShakeIntensity(float Intensity);
	void SetReplayMusicMutedForStreaming(bool bMuted);
	void SetMasterVolume(float Volume);
	void SetEffectsVolume(float Volume);
	void SetInterfaceVolume(float Volume);
	void SetFreeCameraLookSensitivity(float Sensitivity);
	void SetFreeCameraMoveSensitivity(float Sensitivity);
	void SetShotMouseSensitivity(float Sensitivity);
	void SetGameplayCameraSensitivity(float Sensitivity);
	void SetGameplayCameraDistance(float Distance);
	void SetGameplayCameraFieldOfView(float FieldOfView);
	void SetClassName(EFlickLineupPreset Preset, const FString& Name);
	void RecordCompletedMatch(
		int32 Points,
		int32 Knockouts,
		int32 DoubleKnockouts,
		int32 Shots,
		const TArray<int32>& AccoladeCounts,
		bool bWon,
		bool bDraw,
		EFlickMatchVariant Variant,
		int32 PlayersPerTeam,
		bool bRanked,
		bool bMatchmade,
		EFlickPieceArchetype PortraitType,
		int32 PortraitSkin);
	void SaveFrontendSettings() const;

private:
	void SaveProfileStats() const;

	EFlickMatchVariant SelectedMatchVariant = EFlickMatchVariant::Classic;
	TArray<EFlickPieceArchetype> Player1Loadout;
	TArray<EFlickPieceArchetype> Player2Loadout;
	TArray<EFlickPieceArchetype> Class1Loadout;
	TArray<EFlickPieceArchetype> Class2Loadout;
	TArray<EFlickPieceArchetype> Class3Loadout;
	TArray<EFlickPieceArchetype> Class4Loadout;
	bool bAimGuideEnabled = true;
	bool bImpactEffectsEnabled = true;
	bool bControlOverviewEnabled = true;
	EFlickBotDifficulty BotDifficulty = EFlickBotDifficulty::Normal;
	float CameraShakeIntensity = 0.75f;
	bool bReplayMusicMutedForStreaming = false;
	float MasterVolume = 0.85f;
	float EffectsVolume = 0.85f;
	float InterfaceVolume = 0.7f;
	float MusicVolume = 0.45f;
	bool bMenuRadioEnabled = true;
	float FreeCameraLookSensitivity = 0.33f;
	float FreeCameraMoveSensitivity = 0.38f;
	float ShotMouseSensitivity = 0.5f;
	float GameplayCameraSensitivity = 0.35f;
	float GameplayCameraDistance = 0.9f;
	float GameplayCameraFieldOfView = 49.2f;
	TArray<FString> ClassNames;
	FFlickProfileStats ProfileStats;
	FFlickProfileStats CasualProfileStats;
	FFlickProfileStats CompetitiveProfileStats;
	TArray<FFlickProfileMatchRecord> RecentMatches;
	bool bStartupLoadingScreenConfigured = false;
	bool bStartupPresentationComplete = false;
};
