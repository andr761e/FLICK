#pragma once

#include "CoreMinimal.h"
#include "Core/FlickTypes.h"
#include "Game/FlickGameState.h"
#include "GameFramework/GameModeBase.h"
#include "Ranking/FlickRankedBackendTypes.h"
#include "FlickGameMode.generated.h"

class AFlickArena;
class AFlickAudioDirector;
class AFlickBobArena;
class AFlickCameraPawn;
class AFlickGameState;
class AFlickPiece;
class AFlickPlayerState;
class AFlickTestArena;
class UFlickPracticeComponent;
class UFlickAchievementTracker;
class UPrimitiveComponent;
class AFlickWorldFeedback;
class ADirectionalLight;
class APointLight;
class ARectLight;
class ASkyLight;
class UFlickGameInstance;
class UFlickMatchmakingCoordinatorSubsystem;
class UFlickRankedBackendSubsystem;
class UFlickRankingSubsystem;
class UFlickSessionSubsystem;
enum class EFlickFeedbackKind : uint8;
struct FFlickCoordinatorAllocation;

struct FFlickTrainingPieceSnapshot
{
	EFlickTeam Team = EFlickTeam::None;
	EFlickPieceArchetype Archetype = EFlickPieceArchetype::Standard;
	FVector Location = FVector::ZeroVector;
	int32 PieceId = 0;
	int32 OwningPlayerSlot = 0;
	bool bBobStriker = false;
	int32 PuckSkin = 0;
};

struct FFlickTrainingUndoPiece : FFlickTrainingPieceSnapshot
{
	FTransform Transform = FTransform::Identity;
	FVector LinearVelocity = FVector::ZeroVector;
	FVector AngularVelocity = FVector::ZeroVector;
	TArray<int32> Effects;
	bool bAwake = false;
};

struct FFlickTrainingUndoSnapshot
{
	TArray<FFlickTrainingUndoPiece> Pieces;
	TArray<FFlickPlayerMatchStats> PlayerStats;
	uint16 DividerMask = 0;
	int32 TurnNumber = 1;
	int32 Player1Shots = 0;
	int32 Player2Shots = 0;
	int32 Player1NextSlot = 0;
	int32 Player2NextSlot = 0;
	int32 CurrentSlot = 0;
};

struct FFlickLockedKickoffShot
{
	TWeakObjectPtr<AFlickPiece> Piece;
	FVector Direction = FVector::ZeroVector;
	float Power = 0.0f;
	EFlickTeam Team = EFlickTeam::None;
	int32 PlayerSlot = INDEX_NONE;
};

struct FFlickReplayPieceState
{
	TWeakObjectPtr<AFlickPiece> Piece;
	FTransform Transform = FTransform::Identity;
	bool bVisible = true;
};

struct FFlickRoundReplayFrame
{
	float Time = 0.0f;
	uint16 RaisedDividerMask = 0;
	TArray<float> DividerLiftFractions;
	TArray<FFlickReplayPieceState> Pieces;
};

struct FFlickReplayShotSetup
{
	float SpeedCmPerSecond = 0.f;
	TWeakObjectPtr<AFlickPiece> Piece;
	FVector Direction = FVector::ZeroVector;
	float Power = 0.0f;
};

// Only events that actually happened in the recorded shot are replayed.
struct FFlickReplayEffectEvent
{
	float Time = 0.0f;
	FVector Location = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	EFlickFeedbackKind Kind = static_cast<EFlickFeedbackKind>(0);
	float Strength = 0.0f;
	int32 Style = 0;
	TWeakObjectPtr<AFlickWorldFeedback> Playback;
	TWeakObjectPtr<AFlickWorldFeedback> LiveFeedback;
};

struct FFlickBotLoadout
{
	int32 Skin = 0;
	TArray<int32> Effects;
	EFlickLineupPreset Lineup = EFlickLineupPreset::Balanced;
};

USTRUCT(BlueprintType)
struct FFlickBotDifficultySettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float ThinkDelay = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MinimumPower = 0.48f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MaximumPower = 0.89f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "15.0"))
	float AimErrorDegrees = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "0.25"))
	float PowerVariation = 0.055f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float DecisionNoise = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DividerAwareness = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BankShotSkill = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockerAwareness = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SelfPreservation = 0.5f;
};

UCLASS()
class FLICK_API AFlickGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFlickGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual FString InitNewPlayer(
		APlayerController* NewPlayerController,
		const FUniqueNetIdRepl& UniqueId,
		const FString& Options,
		const FString& Portal = TEXT("")) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	void RefreshLightingSettings();
	void SetLockerPreview(int32 Category, int32 TemporaryEffect = INDEX_NONE);
	void RotateLockerPreview(float DeltaDegrees);
	void ZoomLockerPreview(float Steps);
	void UpdateLockerPreview(float DeltaSeconds);

	bool CanSelectPiece(const AFlickPiece* Piece) const;
	bool CanSelectPieceForController(const APlayerController* RequestingPlayer, const AFlickPiece* Piece) const;
	bool TryLaunchPiece(AFlickPiece* Piece, const FVector& Direction, float NormalizedPower);
	bool TryLaunchPieceForController(
		APlayerController* RequestingPlayer,
		AFlickPiece* Piece,
		const FVector& Direction,
		float NormalizedPower);
	bool TryLaunchPieceByIdForController(
		APlayerController* RequestingPlayer,
		int32 PieceId,
		const FVector& Direction,
		float NormalizedPower);
	void NotifyPieceSelected(const AFlickPiece* Piece) const;
	AFlickAudioDirector* GetAudioDirector() const { return AudioDirector; }
	void NotifyPieceImpact(
		AFlickPiece* Piece,
		AFlickPiece* OtherPiece,
		const FVector& ImpactLocation,
		float ImpactVelocityChange);
	void NotifyArenaImpact(AFlickPiece* Piece, UPrimitiveComponent* OtherComponent, const FVector& ImpactLocation,
		float ImpactVelocityChange, bool bRecordContact);

	EFlickFrontendScreen GetFrontendScreen() const { return FrontendScreen; }
	EFlickFrontendScreen GetSettingsReturnScreen() const { return SettingsReturnScreen; }
	EFlickMatchVariant GetSelectedMatchVariant() const { return SelectedMatchVariant; }
	bool IsNetworkLobby() const { return bNetworkMatchRequested && !bNetworkMatchStarted; }
	bool IsNetworkSession() const { return bNetworkMatchRequested; }
	bool IsPartySession() const { return bPartyRequested; }
	bool HostPrivateMatchForPersistentParty(const FString& PartyId, int32 PartySize);
	bool IsMatchmakingSession() const { return bMatchmakingRequested; }
	bool IsRankedMatch() const { return bRankedRequested; }
	bool IsTrainingMode() const { return bTrainingMode; }
	bool IsTrainingBotMatch() const { return bTrainingMode && bTrainingBotMatch; }
	bool IsTutorialMode() const { return bTrainingMode && bTutorialMode; }
	bool IsPracticeMode() const;
	UFlickPracticeComponent* GetPractice() const { return Practice; }
	UFlickAchievementTracker* GetAchievementTracker() const { return AchievementTracker; }
	bool IsFreePlayTraining() const { return bTrainingMode && !bTrainingBotMatch && !bTutorialMode; }
	bool CanUndoTrainingShot() const;
	bool CanReplayTrainingShot() const;
	bool IsTrainingShotReplayActive() const { return bTrainingShotReplay && bCinematicReplayActive; }
	bool ReplayTrainingShot();
	bool UndoTrainingShot();
	bool IsTrainingEditMode() const { return bTrainingMode && bTrainingEditMode; }
	int32 GetTutorialStageNumber() const { return TutorialStageIndex + 1; }
	int32 GetTutorialStageCount() const { return bGuideBob ? 3 : TutorialStageTotal; }
	FString GetTutorialTitle() const;
	FString GetTutorialObjective() const;
	FString GetTutorialHint() const;
	bool IsTutorialComplete() const { return bTutorialCompleted; }
	bool IsTutorialTransitioning() const { return TutorialTransitionRemaining > 0.0f; }
	bool IsCinematicReplayActive() const { return bCinematicReplayActive; }
	void RequestReplaySkip(APlayerController* Player, int32 ReplaySerial);
	bool IsCinematicReplayPullbackActive() const;
	float GetCinematicReplayProgress() const;
	float GetCinematicReplayPullbackAlpha() const;
	int32 GetCinematicReplayShotCount() const { return ReplayShotSetups.Num(); }
	const AFlickPiece* GetCinematicReplayShotPiece(int32 ShotIndex) const;
	FVector GetCinematicReplayShotDirection(int32 ShotIndex) const;
	float GetCinematicReplayShotPower(int32 ShotIndex) const;
	const AFlickTestArena* GetTestArena() const { return TestArenaActor; }
	float GetShotClockFraction(EFlickTeam Team) const;
	float GetInitialClassSelectionTimeRemaining() const { return FMath::Max(0.0f, InitialClassSelectionTimeRemaining); }
	float GetRoundAdvanceTimeRemaining() const;
	EFlickTeam GetTrainingPlacementTeam() const { return TrainingPlacementTeam; }
	EFlickPieceArchetype GetTrainingPlacementArchetype() const { return TrainingPlacementArchetype; }
	bool IsRankedQueueSelected() const { return bRankedQueueSelected; }
	bool IsPrivateMatch() const { return bPrivateMatchActive; }
	const FFlickPrivateMatchSettings& GetPrivateMatchSettings() const { return PrivateMatchSettings; }
	int32 GetPlayersPerTeam() const { return CurrentPlayersPerTeam; }
	/** Returns the next eligible team/player in the actual alternating turn order. */
	bool GetNextScheduledTurn(EFlickTeam& OutTeam, int32& OutPlayerSlot) const;
	int32 GetMatchmakingPlayersPerTeam() const { return MatchmakingPlayersPerTeam; }
	int32 GetPartyMemberCount() const;
	AFlickPlayerState* GetPartyMember(int32 PartySlot) const;
	bool CanQueuePartyForMatchmaking(int32 PlayersPerTeam) const;
	void QueuePartyForMatchmaking(int32 PlayersPerTeam);
	void PreparePartyMigrationToMatch(const FString& TargetSessionId);
	bool CanStartNetworkMatch() const;
	bool AreRankedPlayersAuthenticated() const;
	AFlickPlayerState* GetLobbyPlayer(EFlickTeam Team) const;
	AFlickPlayerState* GetLobbyPlayer(EFlickTeam Team, int32 TeamPlayerSlot) const;
	int32 GetLobbyPlayerCount(EFlickTeam Team) const;
	AFlickPlayerState* GetPrivateSlotOwner(EFlickTeam Team, int32 PlayerSlot) const;
	bool CanStartPrivateMatch() const;
	EFlickPieceArchetype GetLoadoutPiece(EFlickTeam Team, int32 SlotIndex) const;
	EFlickLineupPreset GetLoadoutPreset(EFlickTeam Team) const;
	EFlickPieceArchetype GetClassLoadoutPiece(EFlickLineupPreset Preset, int32 SlotIndex) const;
	EFlickLineupPreset GetPlayerClass(EFlickTeam Team, int32 PlayerSlot, bool bUseDraft = false) const;
	bool IsChangingClassForNextRound() const { return bClassSelectionForNextRound; }
	bool IsPreparingTrainingBotMatch() const { return bClassSelectionStartsTrainingBotMatch; }
	bool HasPendingClassChanges() const { return bHasPendingClassChanges; }
	bool CanOpenClassChange() const;
	EFlickLineupPreset GetLoadoutEditingPreset() const { return LoadoutEditingPreset; }
	int32 GetLoadoutEditingPieceCount() const;
	bool IsBobMode() const { return ActiveMatchVariant == EFlickMatchVariant::Bob; }
	bool DoesSelectedModeSupportLoadouts() const;
	bool CanChangeCameraView() const;
	bool IsAimGuideEnabled() const;
	bool AreImpactEffectsEnabled() const;
	bool IsControlOverviewEnabled() const;
	EFlickBotDifficulty GetBotDifficulty() const;
	FString GetBotDifficultyLabel() const { return GetBotDifficultyName(GetBotDifficulty()); }
	float GetCameraShakeIntensity() const;
	float GetMasterVolume() const;
	float GetEffectsVolume() const;
	float GetInterfaceVolume() const;
	float GetFreeCameraLookSensitivity() const;
	float GetFreeCameraMoveSensitivity() const;
	float GetShotMouseSensitivity() const;
	float GetGameplayCameraSensitivity() const;
	FString GetClassName(EFlickLineupPreset Preset) const;

	void SelectMatchVariant(EFlickMatchVariant Variant);
	void OpenModeSelect();
	void CloseModeSelect();
	void OpenOnlineBrowser();
	void CloseOnlineBrowser();
	void OpenLoadout();
	void CloseLoadout();
	void SelectLoadoutEditingPreset(EFlickLineupPreset Preset);
	void OpenItemShop();
	void CloseItemShop();
	void OpenProfile();
	void CloseProfile();
	void CycleLoadoutPiece(EFlickTeam Team, int32 SlotIndex, int32 Direction);
	void SetLoadoutPiece(EFlickTeam Team, int32 SlotIndex, EFlickPieceArchetype Archetype);
	void ApplyLoadoutPreset(EFlickTeam Team, EFlickLineupPreset Preset);
	void StartSelectedMatch();
	void OpenPrivateMatchSetup();
	void ClosePrivateMatchSetup();
	bool CanEditPrivateRules() const;
	bool ApplyPrivateRules(FFlickPrivateMatchSettings Rules);
	void CyclePrivateMatchSetting(EFlickPrivateMatchSetting Setting, int32 Direction);
	void TogglePrivateMatchSlot(APlayerController* RequestingPlayer, EFlickTeam Team, int32 PlayerSlot);
	void SetPrivateMatchSpectating(APlayerController* RequestingPlayer);
	void StartPrivateMatch(APlayerController* RequestingPlayer);
	void SelectPlayerClass(EFlickTeam Team, int32 PlayerSlot, EFlickLineupPreset Preset);
	void ConfirmClassSelection();
	void SetNetworkPlayerClass(APlayerController* RequestingPlayer, EFlickLineupPreset Preset, const TArray<EFlickPieceArchetype>& Lineup);
	void ConfirmNetworkPlayerClass(APlayerController* RequestingPlayer);
	void CancelClassSelection();
	void OpenClassChange();
	void StartTrainingMode();
	void StartTrainingBotMatch();
	void StartTutorialMode();
	void BeginGuide(int32 Chapter, bool bBob = false, bool bShowFilm = true);
	void GuideAction(int32 Action);
	bool IsGuide() const { return IsTutorialMode() && !IsPracticeMode(); }
	bool IsGuideRequired() const { return bGuideWelcome && !bWalkGuide; }
	bool IsGuideWelcome() const { return bGuideWelcome && FrontendScreen == EFlickFrontendScreen::MainMenu; }
	bool IsGuideFilm() const { return GuideFilm.IsValid(); }
	UTexture2D* GuidePicture() const;
	bool GuideCamera(FVector& Eye, FRotator& Rotation, float& Fov) const;
	bool IsShowingExample() const { return bExample; }
	bool UsesGuidePad() const {return bGuidePad;}
	void GuidePadUsed() {bGuidePad=true;}
	bool GuideReward() const { return bGuideAward; }
	bool OfferBobGuide();
	int32 GuideCheckpoint() const;
	bool IsGuideReduced() const { return bGuideReduced; }
	void ToggleGuideMotion();
	FString GuideStatus() const;
	static const TCHAR* GuideTitle(int32 Index);
	int32 GuidePart() const { return LessonPart; }
	bool IsGuideBob() const { return bGuideBob; }
	float GuideAge() const { return GuideElapsed; }
	bool GuideLocked() const;
	bool GuideAim(FVector& From, FVector& To, float& Power) const;
	void StartPractice(int32 Category, int32 Difficulty);
	void ToggleTrainingEditMode();
	bool CanEditTrainingBoard() const;
	void SetTrainingPlacementTeam(EFlickTeam Team);
	void CycleTrainingPlacementArchetype(int32 Direction);
	bool PlaceTrainingPuck(const FVector& WorldLocation);
	bool ToggleTrainingDivider(const FVector& WorldLocation);
	bool BeginTrainingPuckMove(AFlickPiece* Piece);
	bool MoveTrainingPuck(AFlickPiece* Piece, const FVector& WorldLocation);
	void FinishTrainingPuckMove(AFlickPiece* Piece);
	bool RemoveTrainingPuck(AFlickPiece* Piece);
	void ClearTrainingPucks();
	void HostOnlineNetworkMatch();
	void CycleMatchmakingPlayersPerTeam(int32 Direction);
	void SetMatchmakingPlayersPerTeam(int32 PlayersPerTeam);
	void ToggleRankedQueue();
	void SetRankedQueueSelected(bool bRanked);
	void StartSelectedMatchmaking();
	void CancelUnrankedMatchmaking();
	void HostLocalNetworkMatch();
	void JoinLocalNetworkMatch(const FString& Address = TEXT("127.0.0.1"));
	void SetLobbyReady(APlayerController* RequestingPlayer, bool bReady);
	void StartNetworkMatch(APlayerController* RequestingPlayer);
	void SubmitRankedAuthentication(APlayerController* RequestingPlayer, const FString& SteamAuthTicket);
	void SubmitCoordinatorAuthentication(APlayerController* RequestingPlayer, const FString& SteamAuthTicket);
	void CancelNetworkLobby();
	void ReturnToNetworkLobby();
	void StartNextRound();
	void ReturnToLoadout();
	void TogglePauseMenu();
	bool CanPauseCurrentMatch() const;
	void OpenSettings();
	void CloseSettings();
	void ReturnToMainMenu();
	void QuitGame();
	void SetAimGuideEnabled(bool bEnabled);
	void SetImpactEffectsEnabled(bool bEnabled);
	void SetControlOverviewEnabled(bool bEnabled);
	void CycleBotDifficulty(int32 Direction);
	void SetCameraShakeIntensity(float Intensity);
	void SetMasterVolume(float Volume);
	void SetEffectsVolume(float Volume);
	void SetInterfaceVolume(float Volume);
	void SetFreeCameraLookSensitivity(float Sensitivity);
	void SetFreeCameraMoveSensitivity(float Sensitivity);
	void SetShotMouseSensitivity(float Sensitivity);
	void SetGameplayCameraSensitivity(float Sensitivity);
	void SetClassName(EFlickLineupPreset Preset, const FString& Name);
	void PlayMenuSound(bool bConfirm) const;
	UFlickSessionSubsystem* GetFlickSessionSubsystem() const;
	UFlickMatchmakingCoordinatorSubsystem* GetFlickMatchmakingCoordinatorSubsystem() const;
	UFlickRankingSubsystem* GetFlickRankingSubsystem() const;

	UFUNCTION(BlueprintCallable, Category = "FLICK|Match")
	void RestartMatch();
	void RequestRematch(APlayerController* Player, bool bChangeLineup);
	void TryStartRematch();
	void StartRematchWithId(const FString& MatchId, bool bChangeLineup);
	UPROPERTY(EditDefaultsOnly, Category = "FLICK|Match", meta = (ClampMin = "5.0", ClampMax = "80.0"))
	float PublicRematchTimeLimit = 75.0f;
	FString PendingRematchId;
	bool bRematchRegistrationPending = false;
	bool bRankedSettlementPending = false;
	bool bLocalRematchClassSelection = false;

	AFlickGameState* GetFlickGameState() const;
	float GetArenaSurfaceZ() const { return ArenaSurfaceZ; }
	float GetMaxDragDistance() const { return MaxDragDistance; }
	float GetMaxLaunchSpeed() const { return MaxLaunchSpeed; }
	float GetMinDragDistance() const { return MinDragDistance; }
	float GetPowerExponent() const { return PowerExponent; }
	bool IsResolvingKickoff() const { return bResolvingKickoff; }
	int32 CountActivePieces(EFlickTeam Team) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena")
	float ArenaRadius = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena")
	float ArenaThickness = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena")
	float ArenaSurfaceZ = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena")
	float KillZ = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float KnockoutBoundsTolerance = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Arena", meta = (ClampMin = "0.2", ClampMax = "0.7"))
	float FormationRadiusFraction = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float PieceRadius = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float PieceThickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float PieceMassKg = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float PieceFriction = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float PieceRestitution = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float LinearDamping = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Piece")
	float AngularDamping = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Launch")
	float MaxLaunchSpeed = 1450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Launch")
	float MaxDragDistance = 280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Launch")
	float MinDragDistance = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Launch")
	float PowerExponent = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Match")
	bool bUseSimultaneousKickoff = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Resolution")
	float SleepLinearVelocityThreshold = 7.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Resolution")
	float SleepAngularVelocityThreshold = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Resolution")
	float SettledDuration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Resolution")
	float MaximumResolutionDuration = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Feedback")
	float MinimumImpactFeedback = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Feedback")
	float StrongImpactFeedback = 820.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Feedback", meta = (ClampMin = "2", ClampMax = "12"))
	int32 DramaticChainImpactThreshold = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Accolades", meta = (ClampMin = "100.0", ClampMax = "1300.0"))
	float LongRangeKnockoutDistance = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Accolades", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float BuzzerBeaterTimeThreshold = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Accolades", meta = (ClampMin = "0.5", ClampMax = "0.98"))
	float PrecisionStopMinimumRadiusFraction = 0.78f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Accolades", meta = (ClampMin = "0.6", ClampMax = "1.0"))
	float PrecisionStopMaximumRadiusFraction = 0.93f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Feedback", meta = (ClampMin = "0.5", ClampMax = "5.0"))
	float DramaticEventDuration = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Scoreboard", meta = (ClampMin = "0"))
	int32 TradeBonusPoints = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Scoreboard", meta = (ClampMin = "0"))
	int32 DoubleKnockoutBonusPoints = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Scoreboard", meta = (ClampMin = "0"))
	int32 MultiKnockoutBonusPerPuck = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Scoreboard", meta = (ClampMin = "0"))
	int32 LastPuckStandingBonusPoints = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Scoreboard", meta = (ClampMin = "0"))
	int32 ChainReactionBonusPoints = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics")
	bool bAllowEdgeTipping = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics")
	bool bUseContinuousCollisionDetection = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics", meta = (ClampMin = "1", ClampMax = "255"))
	int32 PositionSolverIterations = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics", meta = (ClampMin = "1", ClampMax = "255"))
	int32 VelocitySolverIterations = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float BobSelfRightingTorque = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0", ClampMax = "20.0"))
	float BobSelfRightingDamping = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float BobSelfRightingMinimumTilt = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0", Units = "cm"))
	float BobSelfRightingNeighbourClearance = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0"))
	float BobSelfRightingMaxLinearSpeed = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|BOB", meta = (ClampMin = "0.0"))
	float BobSelfRightingMaxAngularSpeed = 360.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|Tabletop", meta = (ClampMin = "0.0", ClampMax = "500.0"))
	float TabletopMaximumUpwardSpeed = 110.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|Tabletop", meta = (ClampMin = "0.0", ClampMax = "2000.0"))
	float TabletopDownwardAcceleration = 620.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|Tabletop", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float TabletopSelfRightingTorque = 42.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|Tabletop", meta = (ClampMin = "0.0", ClampMax = "20.0"))
	float TabletopSelfRightingDamping = 7.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Physics|Tabletop", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float TabletopSelfRightingMinimumTilt = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training", meta = (ClampMin = "2", ClampMax = "96"))
	int32 MaxTrainingPieces = 48;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training", meta = (ClampMin = "0.0", ClampMax = "40.0"))
	float TrainingPlacementGap = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float TrainingArenaInset = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training", meta = (ClampMin = "-30.0", ClampMax = "30.0"))
	float TrainingEditCameraElevation = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot")
	FFlickBotDifficultySettings TrainingBotEasySettings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot")
	FFlickBotDifficultySettings TrainingBotNormalSettings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot")
	FFlickBotDifficultySettings TrainingBotHardSettings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Training|Bot")
	FFlickBotDifficultySettings TrainingBotExpertSettings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Match|Timers", meta = (ClampMin = "3.0", ClampMax = "60.0"))
	float ShotTimeLimit = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Match|Timers", meta = (ClampMin = "3.0", ClampMax = "60.0"))
	float InitialClassSelectionTimeLimit = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Private Match", meta = (ClampMin = "3.0", ClampMax = "30.0"))
	float PrivateMatchAssignmentTimeLimit = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation", meta = (ClampMin = "0.4", ClampMax = "3.0"))
	float PuckArrivalDuration = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Match|Timers", meta = (ClampMin = "3.0", ClampMax = "60.0"))
	float RoundAdvanceTimeLimit = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Debug")
	bool bLogPhysicsResolution = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Replay", meta = (ClampMin = "12.0", ClampMax = "60.0"))
	float ReplayCaptureRate = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Replay", meta = (ClampMin = "0.25", ClampMax = "1.0"))
	float ReplaySlowMotionRate = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Replay", meta = (ClampMin = "2.0", ClampMax = "10.0"))
	float ReplayMaximumPlaybackDuration = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Replay", meta = (ClampMin = "0.5", ClampMax = "4.0"))
	float ReplayPullbackDuration = 1.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Test Arena", meta = (ClampMin = "0.0", ClampMax = "1000.0"))
	float TestPuckKeyLightIntensity = 190.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Test Arena", meta = (ClampMin = "0.0", ClampMax = "1000.0"))
	float TestPuckRimLightIntensity = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Frontend", meta = (ClampMin = "0.0", ClampMax = "10000.0"))
	float MenuAccentLightIntensity = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Frontend", meta = (ClampMin = "0.0", ClampMax = "150.0"))
	float MenuSoftboxLightMultiplier = 80.0f;

	// Retain serialized property names; the same base rig now serves all Knockout formats.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Knockout", meta = (DisplayName = "Menu Softbox Multiplier", ClampMin = "0.0", ClampMax = "1000.0"))
	float OneVsOneMenuSoftboxMultiplier = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Knockout", meta = (DisplayName = "Gameplay Softbox Multiplier", ClampMin = "0.0", ClampMax = "1000.0"))
	float OneVsOneGameplaySoftboxMultiplier = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Knockout", meta = (DisplayName = "Sky Light Multiplier", ClampMin = "0.0", ClampMax = "4.0"))
	float OneVsOneSkyLightMultiplier = .75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Knockout", meta = (DisplayName = "Fill Light Intensity (650 cm Base)", ClampMin = "0.0", ClampMax = "300000.0"))
	float OneVsOneFillLightIntensity = 195000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Frontend", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float FrontendArenaDirectionalLightMultiplier = 1.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Frontend", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float FrontendArenaSkyLightMultiplier = 1.28f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Presentation|Frontend", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float FrontendArenaFillLightMultiplier = 1.18f;

private:
	bool bTrainingShotReplay = false;
	friend class FFlickPrivateTeamCameraTest;
	friend class FFlickReplayCosmeticsTest;
	friend class FFlickReplayCosmeticReviewTest;
	friend class FFlickBotLoadoutsTest;
	friend class FFlickOneVsOneLightingTest;
	friend class FFlickBobGameplayTest;
	friend class FFlickBobResolutionReliabilityTest;
	friend class FFlickRematchFlowTest;
	friend class FFlickPostMatchQueueTest;
	friend class FFlickTrainingFeedbackTest;
	friend class FFlickTrainingUndoTest;
	friend class UFlickPracticeComponent;
	friend class UFlickAchievementTracker;
	friend class FFlickAchievementGameplayTest;
	friend class FFlickPracticeTest;
	friend class FFlickFrontendRecoveryTest;
	friend class FFlickPackagedStartupTest;

	void SpawnCameraIfNeeded();
	void SpawnAudioIfNeeded();
	void SpawnLightingIfNeeded();
	void SpawnArenaIfNeeded();
	void SpawnPieces();
	void SpawnPiecesForPlayer(EFlickTeam Team, int32 PlayerSlot);
	void PreparePregameArena();
	void RemovePregamePiecesForPlayer(EFlickTeam Team, int32 PlayerSlot);
	void SpawnBobPieces();
	void BeginSelectedMatch();
	void BeginTrainingActivity(bool bAgainstBot);
	void SetupTutorialStage(int32 StageIndex);
	void ResolveTutorialShot();
	void UpdateTutorial(float DeltaSeconds);
	void UpdateTrainingBot(float DeltaSeconds);
	void UpdateShotClock();
	void UpdateInitialClassSelectionTimer(float DeltaSeconds);
	void UpdateNetworkClassSelectionTimer();
	void BeginPrivateMatchAssignment();
	void UpdatePrivateMatchAssignment();
	void UpdatePuckArrival();
	void EvaluatePrivateMatchAssignment();
	void FinalizePrivateMatchAssignment();
	void PreparePrivatePlayerClass(AFlickPlayerState* PlayerState);
	void UpdateRoundAdvanceTimer();
	bool TryExecuteTrainingBotShot(EFlickTeam BotTeam, int32 BotPlayerSlot);
	void ResetTrainingBotThinking();
	const FFlickBotDifficultySettings& GetTrainingBotDifficultySettings() const;
	void ResetShotClock();
	void ExpireCurrentShot();
	void PrepareClassSelection(bool bForNextRound);
	void BeginNetworkClassSelection();
	void FinalizeNetworkClassSelection();
	bool AreNetworkClassesConfirmed() const;
	void EnsureActivePlayerClasses(int32 PlayersPerTeam);
	void RandomizeOtherLocalPlayerClasses(int32 PlayersPerTeam);
	EFlickLineupPreset PickRandomPlayerClass() const;
	void ResetBotLoadouts();
	bool IsBotLoadoutSeat(EFlickTeam Team, int32 Slot) const;
	const FFlickBotLoadout& GetBotLoadout(EFlickTeam Team, int32 Slot) const;
	void ApplyPendingPlayerClasses();
	TArray<AFlickPlayerState*> GetPrivateMatchParticipants() const;
	void AutoAssignPrivateMatchSlots();
	void RefreshPrivatePrimaryAssignments();
	void SynchronizePartyState();
	void PushPrivateMatchState();
	EFlickPieceArchetype GetPlayerClassPiece(EFlickTeam Team, int32 PlayerSlot, int32 PieceSlot) const;
	void DestroyPieces();
	void StartMatch(bool bPreservePregamePieces = false);
	void TryStartNetworkMatch();
	void ResetLobbyReadiness();
	void RestorePremadePartyAfterMatch();
	void FinalizeDisconnectedPlayerForfeit(const AFlickPlayerState* ExitingState);
	void FinalizeDisconnectedTeamForfeit(EFlickTeam ExitingTeam);
	void BeginRankedMatchForPlayers();
	void DispatchRankedMatchResults();
	void RegisterRankedMatchThenStart();
	bool BeginCoordinatorQueue(int32 PlayersPerTeam);
	void TrySubmitCoordinatorQueue();
	void HandleCoordinatorAllocation(const FFlickCoordinatorAllocation& Allocation);
	void VerifyCoordinatorReservation(
		APlayerController* Player,
		const FString& AccountId,
		const FString& ReservationToken);
	bool AreCoordinatorReservationsVerified() const;
	void CompleteNetworkMatchStart(const FString& MatchId);
	FFlickRankedMatchRequest BuildRankedMatchRequest(const FString& MatchId) const;
	int32 GetAverageRankedRating(EFlickTeam Team) const;
	void UpdateReplicatedMatchmakingState(bool bTimedOut = false) const;
	int32 GetPartyMemberCountForId(const FString& PartyId) const;
	bool FindPremadeTeamAndSlot(
		const FString& PartyId,
		int32 PartySlot,
		int32 PartySize,
		EFlickTeam& OutTeam,
		int32& OutPlayerSlot);
	bool FindAvailableTeamAndSlot(
		const APlayerController* PlayerToIgnore,
		EFlickTeam& OutTeam,
		int32& OutPlayerSlot) const;
	void AdvanceCompletedPlayerTurn(EFlickTeam Team, int32 CompletedPlayerSlot);
	void ActivateNextPlayerForTeam(EFlickTeam Team);
	int32 FindEligiblePlayerSlot(EFlickTeam Team, int32 StartingSlot) const;
	bool HasActivePieceForPlayer(EFlickTeam Team, int32 TeamPlayerSlot) const;
	int32& GetNextPlayerSlot(EFlickTeam Team);
	int32 GetNextPlayerSlot(EFlickTeam Team) const;
	void RebuildMatch();
	void BeginOpeningPhase();
	bool ExecuteValidatedLaunch(AFlickPiece* Piece, const FVector& Direction, float NormalizedPower);
	bool LockKickoffShot(AFlickPiece* Piece, const FVector& Direction, float NormalizedPower, bool bAnnounce = true);
	void ReleaseKickoffShots();
	void ResetKickoffState();
	void BeginResolutionTracking(EFlickTeam ShootingTeam, bool bSimultaneousShot, AFlickPiece* ShotPiece = nullptr);
	void CaptureTestArenaControlZones();
	void TrackTestArenaControlZones(float DeltaSeconds);
	void ResolveTestArenaControlZones();
	void CaptureRoundReplayFrame(bool bForce = false);
	void BeginCinematicRoundReplay(EFlickMatchOutcome Outcome);
	void UpdateCinematicRoundReplay(float DeltaSeconds);
	void FinishCinematicRoundReplay(bool bCompleteRound);
	void ApplyCinematicReplayTime(float SourceTime);
	void PresentDramaticResolutionEvent();
	void PresentShotAccolades();
	void AwardFlawlessRound(EFlickMatchOutcome Outcome);
	void ApplySelectedMatchConfiguration();
	void ApplyMatchConfiguration(EFlickMatchVariant Variant, int32 PlayersPerTeam);
	void UpdateMainMenuPresentation();
	void ShowModePreview(EFlickMatchVariant Variant, int32 PlayersPerTeam);
	void SetCameraForFrontend();
	void SetCameraViewForTeam(EFlickTeam Team, bool bSnap = false);
	void ClearControllerAiming() const;
	void AddCameraFeedback(float Strength) const;
	void AddControllerFeedback(float Strength, float Duration) const;
	void UpdateEliminations();
	void UpdateBobPockets();
	void UpdateBobPieceStability();
	void UpdateClassicPieceStability();
	bool IsPieceSafeOnClassicTabletop(const AFlickPiece* Piece) const;
	void SettleClassicPiecesOnTabletop();
	void UpdateGameStateCounts() const;
	void AwardRoundSurvivalPoints() const;
	bool AreActivePiecesSettled() const;
	bool HasRestingSupport(const AFlickPiece* Piece) const;
	bool ApplyResolutionTimeoutCleanup();
	void FinishPhysicsResolution(bool bUsedTimeout);
	void CheckWinOrAdvanceTurn();
	void ResolveTrainingTurn();
	void ResetTrainingBoard();
	void CaptureTrainingResetSnapshot();
	void CaptureTrainingUndoSnapshot();
	void RestoreTrainingResetSnapshot();
	bool ResolveTrainingPlacement(
		const FVector& RequestedWorldLocation,
		float Radius,
		const AFlickPiece* IgnoredPiece,
		FVector& OutWorldLocation) const;
	int32 AllocateTrainingPieceId() const;
	void ResolveBobTurn();
	void CompleteRoundForOutcome(EFlickMatchOutcome Outcome);
	AFlickPiece* GetBobStriker(EFlickTeam Team) const;
	void ResetBobStrikerForTeam(EFlickTeam Team);
	bool RestoreBobPenaltyPiece(EFlickTeam Team);
	FVector FindBobRespawnLocation() const;
	void ResetBobPieceAt(AFlickPiece* Piece, EFlickTeam Team, const FVector& Location, bool bIsStriker) const;
	void SpawnWorldFeedback(
		const FVector& Location,
		const FLinearColor& Color,
		EFlickFeedbackKind FeedbackKind,
		float Strength,
		const FVector& BiasDirection = FVector::ZeroVector,
		int32 Style = 0) const;
	void PushHudEvent(const FString& Message, const FLinearColor& Color, float Duration = 1.8f) const;
	AFlickPiece* SpawnPiece(
		EFlickTeam Team,
		int32 PieceId,
		const FVector& Location,
		EFlickPieceArchetype Archetype,
		bool bIsBobStriker = false,
		int32 OwningPlayerSlot = 0);
	UFlickGameInstance* GetFlickGameInstance() const;
	UFlickRankedBackendSubsystem* GetFlickRankedBackendSubsystem() const;

	UPROPERTY()
	TObjectPtr<AFlickArena> ArenaActor;

	UPROPERTY()
	TObjectPtr<AFlickBobArena> BobArenaActor;

	UPROPERTY()
	TObjectPtr<AFlickTestArena> TestArenaActor;

	UPROPERTY()
	TObjectPtr<AFlickAudioDirector> AudioDirector;

	UPROPERTY()
	TObjectPtr<AFlickCameraPawn> CameraPawn;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> DirectionalLightActor;

	UPROPERTY()
	TObjectPtr<ASkyLight> SkyLightActor;

	UPROPERTY()
	TObjectPtr<APointLight> Player1AccentLight;

	UPROPERTY()
	TObjectPtr<APointLight> Player2AccentLight;

	UPROPERTY()
	TObjectPtr<APointLight> ArenaFillLight;

	UPROPERTY()
	TObjectPtr<ARectLight> TestPuckKeyLight;

	UPROPERTY()
	TObjectPtr<ARectLight> TestPuckRimLight;

	UPROPERTY()
	TArray<TObjectPtr<AFlickPiece>> Pieces;
	int32 LockerPreviewCategory = INDEX_NONE;
	float LockerPreviewElapsed = 0.0f;
	float LockerPreviewYaw = 0.0f;
	int32 LockerPreviewCycle = INDEX_NONE;
	mutable TWeakObjectPtr<AFlickWorldFeedback> LockerSpawnFeedback;
	mutable TWeakObjectPtr<AFlickWorldFeedback> LockerKnockoutFeedback;

	UPROPERTY()
	TObjectPtr<AFlickPiece> Player1BobStriker;

	UPROPERTY()
	TObjectPtr<AFlickPiece> Player2BobStriker;

	TArray<FFlickLockedKickoffShot> LockedKickoffShots;
	bool bResolvingKickoff = false;
	int32 ResolutionPlayer1Eliminated = 0;
	int32 ResolutionPlayer2Eliminated = 0;
	int32 ResolutionImpactCount = 0;
	EFlickTeam ResolutionShootingTeam = EFlickTeam::None;
	bool bResolutionWasSimultaneous = false;
	int32 ResolutionShotPieceId = INDEX_NONE;
	FVector2D ResolutionShotStart = FVector2D::ZeroVector;
	bool bResolutionBuzzerRelease = false;
	uint16 ResolutionActivatedSwitchMask = 0;
	uint16 ResolutionNewlyRaisedDividerMask = 0;
	TMap<int32, FVector2D> ResolutionInitialPieceLocations;
	TMap<int32, int32> ResolutionContactDepths;
	TSet<int32> ResolutionDirectContactPieceIds;
	TSet<int32> ResolutionEliminatedPieceIds;
	TSet<int32> ResolutionDividerContactPieceIds;
	TSet<int32> ResolutionNewDividerContactPieceIds;
	TMap<int32, float> ResolutionFirstImpactTimes;
	TMap<int32, float> ResolutionFirstOpponentImpactTimes;
	TMap<int32, float> ResolutionEliminationTimes;
	TArray<FFlickRoundReplayFrame> RoundReplayFrames;
	TArray<FFlickReplayShotSetup> ReplayShotSetups;
	mutable TArray<FFlickReplayEffectEvent> ReplayEffectEvents;
	mutable TMap<int32, FFlickBotLoadout> BotLoadouts;
	int32 BotThemeOffset = 0;
	float LastReplayCaptureTime = -100.0f;
	float CinematicReplayElapsed = 0.0f;
	float CinematicReplaySourceStart = 0.0f;
	float CinematicReplaySourceDuration = 0.0f;
	float CinematicReplayMotionDuration = 0.0f;
	float CinematicReplayPlaybackDuration = 0.0f;
	float ReplayFocusSwitchSourceTime = TNumericLimits<float>::Max();
	int32 ReplayPrimaryFocusPieceId = INDEX_NONE;
	int32 ReplayKnockoutFocusPieceId = INDEX_NONE;
	EFlickMatchOutcome PendingReplayOutcome = EFlickMatchOutcome::Continue;
	bool bCinematicReplayActive = false;
	bool bReplayPlayedForResolution = false;
	bool bReplayLaunchCuePlayed = false;

	EFlickFrontendScreen FrontendScreen = EFlickFrontendScreen::MainMenu;
	EFlickFrontendScreen SettingsReturnScreen = EFlickFrontendScreen::MainMenu;
	EFlickFrontendScreen LoadoutReturnScreen = EFlickFrontendScreen::MainMenu;
	EFlickFrontendScreen ClassSelectionReturnScreen = EFlickFrontendScreen::ModeSelect;
	EFlickMatchVariant SelectedMatchVariant = EFlickMatchVariant::Classic;
	EFlickMatchVariant ActiveMatchVariant = EFlickMatchVariant::Classic;
	EFlickMatchVariant LoadoutEditingVariant = EFlickMatchVariant::Classic;
	EFlickLineupPreset LoadoutEditingPreset = EFlickLineupPreset::Balanced;
	FString MenuPartyRosterKey;
	bool bMenuPartyDisplayInitialized = false;
	int32 CurrentStartingPiecesPerTeam = 4;
	int32 CurrentRoundsToWin = 3;
	int32 CurrentPlayersPerTeam = 1;
	int32 MatchmakingPlayersPerTeam = 1;
	int32 Player1NextPlayerSlot = 0;
	int32 Player2NextPlayerSlot = 0;
	bool bCurrentModeSupportsLoadouts = true;
	bool bPlayer1BobStrikerPocketed = false;
	bool bPlayer2BobStrikerPocketed = false;
	bool bTrainingMode = false;
	bool bTrainingEditMode = false;
	bool bTrainingBotMatch = false;
	bool bTutorialMode = false;
	UPROPERTY(VisibleAnywhere, Category="FLICK|Practice")
	TObjectPtr<UFlickPracticeComponent> Practice;
	UPROPERTY() TObjectPtr<UFlickAchievementTracker> AchievementTracker;
	bool bTutorialCompleted = false;
	bool bTutorialAdvancePending = false;
	static constexpr int32 TutorialStageTotal = 8;
	void PrepareGuide();
	void LeaveGuide();
	void FinishGuide();
	bool bGuidePad = false;
	void AdvanceGuide();
	void StartExample();
	void GuideShot(bool bOpponent);
	void SetGuidePart(int32 Part);
	TSharedPtr<class FFlickGuideFilm> GuideFilm;
	bool bGuideWelcome = false, bGuideBob = false, bGuideReduced = false, bExample = false;
	bool bGuideAward = false, bGuideBot = false, bWalkGuide = false, bWalkBob = false;
	int32 LessonPart = 0, Attempts = 0, GuideSwitch = 0, GuideWins = 0;
	float GuideElapsed = 0, WelcomeTime = 0, GuideOrbit = 0, GuideZoom = 1;
	FVector GuideTarget = FVector::ZeroVector;
	int32 TutorialStageIndex = 0;
	int32 TutorialShotPieceId = INDEX_NONE;
	int32 TutorialTargetPieceId = INDEX_NONE;
	float TutorialTransitionRemaining = 0.0f;
	FString TutorialFeedback;
	bool bClassSelectionStartsTrainingBotMatch = false;
	bool bTestArenaMode = false;
	bool bPrivateMatchSetupActive = false;
	bool bPrivateMatchActive = false;
	bool bPregamePreviewActive = false;
	FFlickPrivateMatchSettings PrivateMatchSettings;
	EFlickMatchVariant PrivateMatchReturnVariant = EFlickMatchVariant::Classic;
	int32 PrivateMatchReturnPlayersPerTeam = 1;
	EFlickTeam TrainingPlacementTeam = EFlickTeam::Player1;
	EFlickPieceArchetype TrainingPlacementArchetype = EFlickPieceArchetype::Standard;
	float TrainingPreviousCameraElevation = 0.0f;
	float TrainingBotThinkElapsed = 0.0f;
	bool bTrainingBotThinkingAnnounced = false;
	bool bShotClockTrackingActive = false;
	EFlickTeam ShotClockTrackedTeam = EFlickTeam::None;
	int32 ShotClockTrackedPlayerSlot = INDEX_NONE;
	EFlickMatchPhase ShotClockTrackedPhase = EFlickMatchPhase::WaitingToStart;
	float InitialClassSelectionTimeRemaining = 10.0f;
	bool bInitialClassSelectionTimerActive = false;
	FRandomStream TrainingBotRandom;
	bool bHasTrainingResetSnapshot = false;
	TArray<FFlickTrainingPieceSnapshot> TrainingResetSnapshot;
	bool bHasTrainingUndoSnapshot = false;
	FFlickTrainingUndoSnapshot TrainingUndoSnapshot;
	bool bPlayerClassesActiveForMatch = false;
	bool bClassSelectionForNextRound = false;
	bool bHasPendingClassChanges = false;
	TArray<EFlickLineupPreset> Player1ActiveClasses;
	TArray<EFlickLineupPreset> Player2ActiveClasses;
	TArray<EFlickLineupPreset> Player1PendingClasses;
	TArray<EFlickLineupPreset> Player2PendingClasses;
	TArray<EFlickLineupPreset> Player1ClassDraft;
	TArray<EFlickLineupPreset> Player2ClassDraft;

	float ResolutionElapsed = 0.0f;
	float SettledElapsed = 0.0f;
	// Sweep the pocket capture plane between rendered frames, not just endpoints.
	TMap<int32, FVector> BobPocketPreviousLocations;
	TSet<int32> BobPocketEnteredPieces;
	float LastImpactFeedbackTime = -100.0f;
	float LastStrongImpactEventTime = -100.0f;
	bool bNetworkMatchRequested = false;
	bool bNetworkMatchStarted = false;
	bool bPartyRequested = false;
	bool bMatchmakingRequested = false;
	bool bRankedRequested = false;
	bool bRankedQueueSelected = false;
	bool bRankedResultsDispatched = false;
	bool bRankedMatchRegistrationPending = false;
	bool bHasActiveRankedMatchRequest = false;
	FFlickRankedMatchRequest ActiveRankedMatchRequest;
	int32 RankedQueueRating = 1000;
	bool bVariantProvidedByTravel = false;
	bool bCoordinatorQueuePending = false;
	int32 PendingCoordinatorTeamSize = 1;
	FString CoordinatorMatchId;
	FString ActivePartyId;
	FDelegateHandle CoordinatorAllocatedHandle;
	bool bMatchmakingLobbyLocked = false;
	float MatchmakingQueueElapsed = 0.0f;
	float MatchmakingTimeoutSeconds = 90.0f;
	float MatchFoundConfirmationElapsed = 0.0f;
	float MatchFoundConfirmationTimeoutSeconds = 30.0f;
	TMap<FString, EFlickTeam> DisconnectedPlayerTeams;
	TMap<FString, int32> DisconnectedPlayerSlots;
	TMap<FString, TArray<int32>> DisconnectedPrivateControlledSlots;

	UPROPERTY(EditDefaultsOnly, Category = "FLICK|Online", meta = (ClampMin = "5.0", ClampMax = "180.0"))
	float PrivateMatchReconnectGraceSeconds = 45.0f;
	TMap<APlayerController*, FString> IncomingPartyIds;
	TMap<APlayerController*, int32> IncomingPartySlots;
	TMap<APlayerController*, int32> IncomingPartySizes;
	TMap<APlayerController*, bool> IncomingPartyLeaders;
	TMap<APlayerController*, int32> IncomingRankedRatings;
	TMap<APlayerController*, FString> IncomingCoordinatorAccountIds;
	TMap<APlayerController*, FString> IncomingCoordinatorReservations;
	TMap<APlayerController*, EFlickTeam> IncomingCoordinatorTeams;
	TMap<APlayerController*, int32> IncomingCoordinatorSlots;
	TMap<APlayerController*, FString> CoordinatorAuthenticationTickets;
	TMap<APlayerController*, FString> CoordinatorQueueAccountIds;
	TSet<APlayerController*> VerifiedCoordinatorPlayers;
	TMap<APlayerController*, int32> PlayerRankedRatings;
	TMap<FString, EFlickTeam> PremadePartyTeams;
	TMap<FString, TArray<int32>> PremadePartySlots;
};
