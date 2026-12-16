#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Core/FlickSpectatorView.h"
#include "FlickCameraPawn.generated.h"

class UCameraComponent;
class USceneComponent;
enum class EFlickTeam : uint8;

UCLASS()
class FLICK_API AFlickCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AFlickCameraPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void ApplyCameraSettings();
	void AddCameraImpulse(float Strength);
	void SetMenuPresentation(bool bInMenuPresentation);
	void SetMenuOrbitEnabled(bool bEnabled);
	void SetHomePuckPresentation(bool bEnabled);
	void SetLockerPreviewMode(int32 InMode) {
		if (InMode != 1) LockerZoom = LockerZoomTarget = 1.f;
		LockerPreviewMode = InMode;
	}
	void ZoomLockerPreview(float Steps)
	{
		if (LockerPreviewMode == 1) LockerZoomTarget = FMath::Clamp(LockerZoomTarget - Steps * .055f, .8f, 1.18f);
	}
	void SetBobGameplayFraming(bool bInBobGameplayFraming);
	void SetTestArenaPresentation(bool bInTestArenaPresentation);
	void SetOneVsOneArenaPresentation(bool bEnabled);
	void SetAimPresentation(bool bEnabled, const FVector& FocusPoint = FVector::ZeroVector);
	void SetCompactGameplayFraming(bool bInCompactGameplayFraming);
	void SetArenaFramingScale(float InArenaFramingScale);
	void SetGameplayViewIndex(int32 InViewIndex, bool bSnap = false);
	void RotateGameplayOrbit(float Direction, float DeltaSeconds, float Sensitivity = 0.35f);
	void MoveGameplayElevation(float Direction, float DeltaSeconds, float Sensitivity = 0.35f);
	void AdjustGameplayZoom(int32 StepDirection);
	float GetGameplayZoomScale() const { return GameplayZoomScale; }
	void ResetGameplayView(int32 InViewIndex, bool bResetElevation = true);
	void ResetRoundView(int32 InViewIndex);
	void AdjustGameplayElevation(int32 StepDirection);
	void SetGameplayElevation(float InElevation, bool bSnap = false);
	void ToggleTopDownView();
	void SetGameplayElevationLocked(bool bLocked) { bGameplayElevationLocked = bLocked; }
	void BeginCinematicReplay(const FVector& InitialFocus, EFlickTeam ShootingTeam);
	void UpdateCinematicReplay(const FVector& Focus, float NormalizedProgress, float PullbackAlpha);
	void EndCinematicReplay();
	void SetPostMatchPresentation(bool bEnabled, float Pullback, int32 WinnerCount, float SurfaceZ);
	void SetFreeCameraEnabled(bool bEnabled);
	// The theatre controller owns the shared rig across every replay camera mode.
	void SetReplayLightingLocked(bool bLocked) { bReplayLightingLocked = bLocked; }
	void AddFreeCameraInput(float Forward, float Right, float Up, const FVector2D& LookDelta, bool bBoost, float DeltaSeconds);
	void SetFreeCameraSensitivity(float LookSensitivity, float MoveSensitivity);
	bool IsFreeCameraEnabled() const { return bFreeCameraEnabled; }
	FFlickSpectatorView CaptureSpectatorView() const;
	void SetSpectatorView(const FFlickSpectatorView& View);
	void SnapSpectatorView(const FFlickSpectatorView& View);
	void ClearSpectatorView() { bSpectatorView = false; }
	UPROPERTY(EditAnywhere, Category = "FLICK|Spectator", meta = (ClampMin = "1.0", ClampMax = "30.0"))
	float SpectatorViewBlendSpeed = 14.0f;
	float GetGameplayOrbitAngle() const { return GameplayOrbitAngle; }
	float GetGameplayElevationAngle() const { return GameplayElevationAngle; }
	bool IsGameplayViewTransitioning() const { return bGameplayViewTransitioning; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FVector CameraLocation = FVector(0.0f, -1840.0f, 1425.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FRotator CameraRotation = FRotator(-33.2f, 90.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	float FieldOfView = 49.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera", meta = (ClampMin = "0.75", ClampMax = "1.25"))
	float GameplayDistanceScale = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera", meta = (ClampMin = "0.85", ClampMax = "1.0"))
	float MultiplayerGameplayDistanceMultiplier = 0.95f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera", meta = (ClampMin = "0.75", ClampMax = "1.0"))
	float TestArenaDistanceMultiplier = 0.90f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Aim", meta = (ClampMin = "0.82", ClampMax = "1.0"))
	float AimDistanceMultiplier = 0.90f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Aim", meta = (ClampMin = "35.0", ClampMax = "55.0"))
	float AimFieldOfView = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Aim", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float AimFocusPanStrength = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Aim", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float AimPitchOffset = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FVector BobCameraLocation = FVector(0.0f, -1840.0f, 1425.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FRotator BobCameraRotation = FRotator(-34.0f, 90.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	float BobFieldOfView = 46.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	float CompactFieldOfView = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FVector MenuCameraLocation = FVector(170.0f, -1600.0f, 1140.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	FRotator MenuCameraRotation = FRotator(-28.5f, 90.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	float MenuFieldOfView = 47.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.0", ClampMax = "8.0"))
	float MenuOrbitDegreesPerSecond = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.6", ClampMax = "1.0"))
	float MenuOrbitRadiusScale = 0.95f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.6", ClampMax = "1.0"))
	float MenuOrbitHeightScale = 0.78f;

	// Dolly the rotating menu view toward its focus without changing its viewing angle.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.4", ClampMax = "1.0"))
	float MenuOrbitZoomScale = 0.47f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.0", ClampMax = "300.0"))
	float MenuOrbitFocusHeight = 175.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float MenuBloomIntensity = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Menu", meta = (ClampMin = "1.0", ClampMax = "1.5"))
	float MenuColorSaturation = 1.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float OneVsOneMenuBloomIntensity = 0.38f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float OneVsOneMenuFstop = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "24.0", ClampMax = "70.0"))
	float OneVsOneMenuSensorWidth = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "0.85", ClampMax = "1.0"))
	float OneVsOneMenuDistanceMultiplier = 0.94f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "1.0", ClampMax = "1.25"))
	float OneVsOneMenuHeightMultiplier = 1.18f;

	// Menu-only focus offset above the actual arena surface (not world-space Z).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|1v1", meta = (ClampMin = "0.0", ClampMax = "250.0"))
	float OneVsOneMenuFocusHeight = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ClassicBloomIntensity = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float ClassicBloomThreshold = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "-3.0", ClampMax = "3.0"))
	float ClassicExposureBias = -0.58f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float BobBloomIntensity = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float BobBloomThreshold = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "-3.0", ClampMax = "3.0"))
	float BobExposureBias = -0.65f;

	// The divider arena uses emissive surfaces throughout the frame. Fixing its
	// exposure prevents eye adaptation from dimming the attractive initial look.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "-10.0", ClampMax = "20.0"))
	float TestArenaFixedExposure = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float TestArenaBloomIntensity = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Image", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float TestArenaBloomThreshold = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera")
	float PresentationBlendSpeed = 3.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Orbit", meta = (ClampMin = "10.0", ClampMax = "180.0"))
	float GameplayOrbitDegreesPerSecond = 72.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Orbit", meta = (ClampMin = "5.0", ClampMax = "60.0"))
	float GameplayElevationDegreesPerSecond = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Orbit", meta = (ClampMin = "0.01", ClampMax = "0.2"))
	float GameplayZoomStep = .08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Orbit", meta = (ClampMin = "0.4", ClampMax = "1.0"))
	float GameplayMinimumZoomScale = .65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Orbit", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float GameplayMaximumZoomScale = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "-30.0", ClampMax = "0.0"))
	float LowGameplayElevation = -9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float TacticalGameplayElevation = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float OverviewGameplayElevation = 10.0f;

	// The Switchyard test arenas benefit from a lower inspection angle and do
	// not need the very tall overview used by the simpler classic arenas.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "-30.0", ClampMax = "0.0"))
	float TestArenaLowGameplayElevation = -14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
	float TestArenaTacticalGameplayElevation = -2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float TestArenaOverviewGameplayElevation = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "-30.0", ClampMax = "0.0"))
	float MinimumGameplayElevation = -18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float MaximumGameplayElevation = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Elevation", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float ElevationHeightPerDegree = 42.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera Feedback")
	float MaximumShakeLocation = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera Feedback")
	float MaximumShakeRotation = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera Feedback")
	float ShakeDecayPerSecond = 2.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera", meta = (ClampMin = "100.0", ClampMax = "3000.0"))
	float FreeCameraMoveSpeed = 720.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera", meta = (ClampMin = "1.0", ClampMax = "6.0"))
	float FreeCameraBoostMultiplier = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera", meta = (ClampMin = "0.02", ClampMax = "1.0"))
	float FreeCameraMouseSensitivity = 0.11f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera", meta = (ClampMin = "500.0", ClampMax = "4000.0"))
	float FreeCameraMaximumRadius = 1850.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera")
	float FreeCameraMinimumHeight = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FLICK|Camera|Free Camera")
	float FreeCameraMaximumHeight = 1650.0f;

private:
	void ApplyArenaPostProcess();
	void UpdatePuckStudioLighting();
	FVector GetGameplayTargetLocation() const;
	FRotator GetGameplayTargetRotation() const;

	UPROPERTY(VisibleAnywhere, Category = "FLICK|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "FLICK|Components")
	TObjectPtr<UCameraComponent> Camera;

	float ShakeTrauma = 0.0f;
	float ShakeTime = 0.0f;
	float CurrentFieldOfView = 46.0f;
	float GameplayElevationAngle = 0.0f;
	float GameplayOrbitAngle = 0.0f;
	float GameplayZoomScale = 1.f;
	int32 GameplayElevationPresetIndex = 1;
	float ArenaFramingScale = 1.0f;
	FVector ReplayFocus = FVector::ZeroVector;
	FVector AimFocusPoint = FVector::ZeroVector;
	float ReplayProgress = 0.0f;
	float ReplayPullbackAlpha = 0.0f;
	float ReplayOrbitAngle = 0.0f;
	bool bGameplayViewTransitioning = false;
	bool bGameplayOrbitManuallyControlled = false;
	bool bGameplayElevationLocked = false;
	bool bMenuPresentation = false;
	bool bMenuOrbitEnabled = false;
	bool bHomePuckPresentation = false;
	int32 LockerPreviewMode = 0;
	float LockerZoom = 1.f;
	float LockerZoomTarget = 1.f;
	TWeakObjectPtr<class ARectLight> MenuKeyLight;
	TWeakObjectPtr<class ARectLight> MenuRimLight;
	TWeakObjectPtr<class ARectLight> MenuDeckReflectionLight;
	TWeakObjectPtr<class ARectLight> PuckStudioKeyLight, PuckStudioFillLight;
	bool bMenuOrbitInitialized = false;
	float MenuOrbitAngle = 0.0f;
	bool bBobGameplayFraming = false;
	bool bTestArenaPresentation = false;
	bool bOneVsOneArenaPresentation = false;
	bool bAimPresentation = false;
	bool bCompactGameplayFraming = false;
	bool bCinematicReplay = false;
	bool bPostMatchPresentation = false;
	float PostMatchPullback = 0.0f;
	int32 PostMatchWinnerCount = 1;
	float PostMatchSurfaceZ = 250.0f;
	bool bFreeCameraEnabled = false;
	bool bReplayLightingLocked = false;
	float ReplayFreeMaximumRadius = 0.f, ReplayFreeMaximumHeight = 0.f;
	bool bSpectatorView = false;
	FFlickSpectatorView SpectatorView;
	bool bTopDownView = false;
	float TopDownOrbitAngle = 0.0f;
	float SavedGameplayOrbitAngle = 0.0f;
	float SavedGameplayElevationAngle = 0.0f;
};
