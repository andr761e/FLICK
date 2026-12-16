#include "Arena/FlickBobArena.h"
#include "Arena/FlickStadiumCrowd.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FlickTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 PocketRimSegmentCount = 32;

	void SetMaterialColor(UMaterialInstanceDynamic* Material, const FLinearColor& Color)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Material->SetVectorParameterValue(TEXT("BaseColor"), Color);
		}
	}
}

AFlickBobArena::AFlickBobArena()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	StadiumCrowd = CreateDefaultSubobject<UFlickStadiumCrowd>(TEXT("StadiumCrowd"));
	StadiumCrowd->SetupAttachment(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HighDetailArenaAsset(
		TEXT("/Game/BOB/Arena/SM_BobArena_HighDetail.SM_BobArena_HighDetail"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HighDetailStadiumStructureAsset(
		TEXT("/Game/BOB/Stadium/SM_BobStadium_Structure.SM_BobStadium_Structure"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HighDetailStadiumLightsAsset(
		TEXT("/Game/BOB/Stadium/SM_BobStadium_Lights.SM_BobStadium_Lights"));

	const auto CreateMesh = [this](const FName Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(SceneRoot);
		Component->SetStaticMesh(Mesh);
		if (BasicMaterial.Succeeded())
		{
			Component->SetMaterial(0, BasicMaterial.Object);
		}
		Component->SetCanEverAffectNavigation(false);
		return Component;
	};

	BoardBase = CreateMesh(TEXT("BoardBase"), CubeMesh.Object);
	FloorCollision = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FloorCollision"));
	FloorCollision->SetupAttachment(SceneRoot);
	FloorCollision->bUseComplexAsSimpleCollision = true;
	FloorCollision->bUseAsyncCooking = false;
	FloorCollision->SetVisibility(false);
	FloorCollision->SetHiddenInGame(true);
	FloorCollision->SetCastShadow(false);
	FloorCollision->SetCanEverAffectNavigation(false);
	FloorCollision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FloorCollision->SetCollisionObjectType(ECC_WorldStatic);
	FloorCollision->SetCollisionResponseToAllChannels(ECR_Block);
	HighDetailArenaMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HighDetailArenaMesh"));
	HighDetailArenaMesh->SetupAttachment(SceneRoot);
	HighDetailArenaMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HighDetailArenaMesh->SetGenerateOverlapEvents(false);
	HighDetailArenaMesh->SetCanEverAffectNavigation(false);
	HighDetailArenaMesh->SetCastShadow(true);
	if (HighDetailArenaAsset.Succeeded())
	{
		HighDetailArenaMesh->SetStaticMesh(HighDetailArenaAsset.Object);
		bUsingHighDetailArena = true;
	}
	HighDetailStadiumStructure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HighDetailStadiumStructure"));
	HighDetailStadiumStructure->SetupAttachment(SceneRoot);
	HighDetailStadiumStructure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HighDetailStadiumStructure->SetGenerateOverlapEvents(false);
	HighDetailStadiumStructure->SetCanEverAffectNavigation(false);
	// The distant gallery sits outside the board lights. Keep the table and
	// pieces as shadow casters without submitting the entire venue per light.
	HighDetailStadiumStructure->SetCastShadow(false);
	HighDetailStadiumLights = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HighDetailStadiumLights"));
	HighDetailStadiumLights->SetupAttachment(SceneRoot);
	HighDetailStadiumLights->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HighDetailStadiumLights->SetGenerateOverlapEvents(false);
	HighDetailStadiumLights->SetCanEverAffectNavigation(false);
	HighDetailStadiumLights->SetCastShadow(false);
	if (HighDetailStadiumStructureAsset.Succeeded() && HighDetailStadiumLightsAsset.Succeeded())
	{
		HighDetailStadiumStructure->SetStaticMesh(HighDetailStadiumStructureAsset.Object);
		HighDetailStadiumLights->SetStaticMesh(HighDetailStadiumLightsAsset.Object);
		bUsingHighDetailStadium = true;
	}
	PlayingSurface = CreateMesh(TEXT("PlayingSurface"), CubeMesh.Object);
	CenterRingOuter = CreateMesh(TEXT("CenterRingOuter"), CylinderMesh.Object);
	CenterRingInner = CreateMesh(TEXT("CenterRingInner"), CylinderMesh.Object);
	Pedestal = CreateMesh(TEXT("Pedestal"), CubeMesh.Object);
	Backdrop = CreateMesh(TEXT("Backdrop"), CubeMesh.Object);
	StageBase = CreateMesh(TEXT("StageBase"), CubeMesh.Object);
	VenueBackWall = CreateMesh(TEXT("VenueBackWall"), CubeMesh.Object);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		Rails.Add(CreateMesh(*FString::Printf(TEXT("Rail_%d"), Index), CubeMesh.Object));
		RailAccentStrips.Add(CreateMesh(*FString::Printf(TEXT("RailAccent_%d"), Index), CubeMesh.Object));
		PocketTrims.Add(CreateMesh(*FString::Printf(TEXT("PocketTrim_%d"), Index), CylinderMesh.Object));
		Pockets.Add(CreateMesh(*FString::Printf(TEXT("Pocket_%d"), Index), CylinderMesh.Object));
		PocketDepths.Add(CreateMesh(*FString::Printf(TEXT("PocketDepth_%d"), Index), CylinderMesh.Object));
		PocketBottoms.Add(CreateMesh(*FString::Printf(TEXT("PocketBottom_%d"), Index), CylinderMesh.Object));
		for (int32 SegmentIndex = 0; SegmentIndex < PocketRimSegmentCount; ++SegmentIndex)
		{
			PocketRimSegments.Add(CreateMesh(
				*FString::Printf(TEXT("PocketRim_%d_%02d"), Index, SegmentIndex),
				CubeMesh.Object));
		}
		CornerCaps.Add(CreateMesh(*FString::Printf(TEXT("CornerCap_%d"), Index), CylinderMesh.Object));
		GuideLines.Add(CreateMesh(*FString::Printf(TEXT("GuideLine_%d"), Index), CubeMesh.Object));
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		StartLines.Add(CreateMesh(*FString::Printf(TEXT("StartLine_%d"), Index), CubeMesh.Object));
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		SurfacePanelLines.Add(CreateMesh(*FString::Printf(TEXT("SurfacePanelLine_%02d"), Index), CubeMesh.Object));
	}
	for (int32 Index = 0; Index < 9; ++Index)
	{
		VenuePylons.Add(CreateMesh(*FString::Printf(TEXT("VenuePylon_%02d"), Index), CubeMesh.Object));
		VenueLightBars.Add(CreateMesh(*FString::Printf(TEXT("VenueLightBar_%02d"), Index), CubeMesh.Object));
	}
	for (int32 Index = 0; Index < 8; ++Index)
	{
		VenueBannerPanels.Add(CreateMesh(*FString::Printf(TEXT("VenueBanner_%02d"), Index), CubeMesh.Object));
	}
	for (int32 Index = 0; Index < 14; ++Index)
	{
		FloorGridSegments.Add(CreateMesh(*FString::Printf(TEXT("FloorGrid_%02d"), Index), CubeMesh.Object));
	}

	// Presentation never collides. Only the welded floor and rails support pucks.
	BoardBase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoardBase->SetCollisionObjectType(ECC_WorldStatic);
	BoardBase->SetCollisionResponseToAllChannels(ECR_Block);
	BoardBase->SetGenerateOverlapEvents(false);
	for (UStaticMeshComponent* Rail : Rails)
	{
		Rail->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Rail->SetCollisionObjectType(ECC_WorldStatic);
		Rail->SetCollisionResponseToAllChannels(ECR_Block);
	}

	TArray<UStaticMeshComponent*> VisualOnly = {
		PlayingSurface.Get(), CenterRingOuter.Get(), CenterRingInner.Get(), Pedestal.Get(), Backdrop.Get(),
		StageBase.Get(), VenueBackWall.Get()
	};
	for (UStaticMeshComponent* Component : PocketTrims) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : Pockets) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : PocketDepths) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : PocketBottoms) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : PocketRimSegments) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : RailAccentStrips) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : CornerCaps) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : GuideLines) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : StartLines) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : SurfacePanelLines) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : VenuePylons) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : VenueBannerPanels) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : VenueLightBars) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : FloorGridSegments) VisualOnly.Add(Component);
	for (UStaticMeshComponent* Component : VisualOnly)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
	}
	Backdrop->SetCastShadow(false);
	VenueBackWall->SetCastShadow(false);
	for (UStaticMeshComponent* Component : RailAccentStrips) Component->SetCastShadow(false);
	for (UStaticMeshComponent* Component : SurfacePanelLines) Component->SetCastShadow(false);
	for (UStaticMeshComponent* Component : VenueLightBars) Component->SetCastShadow(false);
	for (UStaticMeshComponent* Component : FloorGridSegments) Component->SetCastShadow(false);
	for (UStaticMeshComponent* Component : GuideLines) Component->SetCastShadow(false);
	for (UStaticMeshComponent* Component : StartLines) Component->SetCastShadow(false);
}

void AFlickBobArena::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFlickBobArena, BoardHalfExtent);
	DOREPLIFETIME(AFlickBobArena, BoardThickness);
	DOREPLIFETIME(AFlickBobArena, SurfaceZ);
	DOREPLIFETIME(AFlickBobArena, PocketRadius);
	DOREPLIFETIME(AFlickBobArena, PocketInset);
	DOREPLIFETIME(AFlickBobArena, PocketCaptureDepth);
	DOREPLIFETIME(AFlickBobArena, PocketCaptureRadiusScale);
	DOREPLIFETIME(AFlickBobArena, PocketVisualDepth);
	DOREPLIFETIME(AFlickBobArena, RailHeight);
	DOREPLIFETIME(AFlickBobArena, RailThickness);
	DOREPLIFETIME(AFlickBobArena, ConfigurationRevision);
}

void AFlickBobArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArenaShape();
}

void AFlickBobArena::BeginPlay()
{
	Super::BeginPlay();
	ApplyArenaShape();
	ApplyPhysicsMaterials();
}

void AFlickBobArena::InitializeArena(
	const float InHalfExtent,
	const float InThickness,
	const float InSurfaceZ)
{
	BoardHalfExtent = FMath::Max(300.0f, InHalfExtent);
	BoardThickness = FMath::Max(20.0f, InThickness);
	SurfaceZ = InSurfaceZ;
	++ConfigurationRevision;
	ApplyArenaShape();
	ApplyPhysicsMaterials();
	ForceNetUpdate();
}

void AFlickBobArena::OnRep_ArenaConfiguration()
{
	ApplyArenaShape();
	ApplyPhysicsMaterials();
}

bool AFlickBobArena::IsInsidePocket(const FVector& WorldLocation) const
{
	const FVector LocalLocation = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float PocketOffset = BoardHalfExtent - PocketInset;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector2D Center(
			(Index % 2 == 0 ? -1.0f : 1.0f) * PocketOffset,
			(Index < 2 ? -1.0f : 1.0f) * PocketOffset);
		if (FVector2D::Distance(FVector2D(LocalLocation.X, LocalLocation.Y), Center) <= PocketRadius)
		{
			return true;
		}
	}
	return false;
}

bool AFlickBobArena::IsCapturedByPocket(const FVector& WorldLocation, const float PieceRadius) const
{
	const FVector LocalLocation = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float SafePieceRadius = FMath::Max(0.0f, PieceRadius);
	// Let Chaos carry the puck below the real opening before hiding/scoring it.
	if (LocalLocation.Z > SurfaceZ - PocketCaptureDepth)
	{
		return false;
	}

	const float PocketOffset = BoardHalfExtent - PocketInset;
	const float CaptureRadius = FMath::Max(
		4.0f,
		PocketRadius + SafePieceRadius * PocketCaptureRadiusScale);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector2D Center(
			(Index % 2 == 0 ? -1.0f : 1.0f) * PocketOffset,
			(Index < 2 ? -1.0f : 1.0f) * PocketOffset);
		if (FVector2D::Distance(FVector2D(LocalLocation.X, LocalLocation.Y), Center) <= CaptureRadius)
		{
			return true;
		}
	}
	return false;
}

bool AFlickBobArena::IsCapturedByPocketOnPath(const FVector& Previous, const FVector& Current, const float PieceRadius) const
{
	if (IsCapturedByPocket(Current, PieceRadius)) return true;
	const FVector LocalPrevious = GetActorTransform().InverseTransformPosition(Previous);
	const FVector LocalCurrent = GetActorTransform().InverseTransformPosition(Current);
	const float Plane = SurfaceZ - PocketCaptureDepth;
	if (LocalPrevious.Z <= Plane || LocalCurrent.Z > Plane) return false;
	const float Fraction = (LocalPrevious.Z - Plane) / (LocalPrevious.Z - LocalCurrent.Z);
	FVector Crossing = FMath::Lerp(LocalPrevious, LocalCurrent, Fraction);
	Crossing.Z = Plane - .01f;
	return IsCapturedByPocket(GetActorTransform().TransformPosition(Crossing), PieceRadius);
}

bool AFlickBobArena::HasEnteredPocketOnPath(const FVector& Previous, const FVector& Current) const
{
	const FVector From = GetActorTransform().InverseTransformPosition(Previous);
	const FVector To = GetActorTransform().InverseTransformPosition(Current);
	// Centre must physically descend below the bed, inside the actual aperture.
	// Passing over the hole or brushing its rim is not an entry.
	const float LipPlane = SurfaceZ - FMath::Min(2.f, PocketCaptureDepth);
	if (From.Z <= LipPlane || To.Z > LipPlane) return false;
	const float Fraction = (From.Z - LipPlane) / (From.Z - To.Z);
	return IsInsidePocket(GetActorTransform().TransformPosition(FMath::Lerp(From, To, Fraction)));
}

bool AFlickBobArena::IsSafeForTabletopSelfRighting(
	const FVector& WorldLocation,
	const float PieceRadius) const
{
	const FVector LocalLocation = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float SafeRadius = FMath::Max(0.0f, PieceRadius);
	if (LocalLocation.Z < SurfaceZ - PocketCaptureDepth
		|| FMath::Abs(LocalLocation.X) > BoardHalfExtent - SafeRadius
		|| FMath::Abs(LocalLocation.Y) > BoardHalfExtent - SafeRadius)
	{
		return false;
	}

	const float PocketOffset = BoardHalfExtent - PocketInset;
	const float PocketInfluenceRadius = PocketRadius + SafeRadius + 6.0f;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector2D PocketCenter(
			(Index % 2 == 0 ? -1.0f : 1.0f) * PocketOffset,
			(Index < 2 ? -1.0f : 1.0f) * PocketOffset);
		if (FVector2D::Distance(FVector2D(LocalLocation.X, LocalLocation.Y), PocketCenter)
			<= PocketInfluenceRadius)
		{
			return false;
		}
	}
	return true;
}

FVector AFlickBobArena::GetPocketWorldLocation(const int32 PocketIndex) const
{
	const int32 SafeIndex = FMath::Clamp(PocketIndex, 0, 3);
	const float PocketOffset = BoardHalfExtent - PocketInset;
	return GetActorTransform().TransformPosition(FVector(
		(SafeIndex % 2 == 0 ? -1.0f : 1.0f) * PocketOffset,
		(SafeIndex < 2 ? -1.0f : 1.0f) * PocketOffset,
		SurfaceZ + 2.0f));
}

FVector AFlickBobArena::GetStrikerStart(const EFlickTeam Team, const float PieceThickness) const
{
	const float Side = Team == EFlickTeam::Player2 ? 1.0f : -1.0f;
	const float Baseline = BoardHalfExtent - 158.0f;
	return GetActorTransform().TransformPosition(FVector(
		0.0f,
		Side * Baseline,
		SurfaceZ + PieceThickness * 0.5f + 3.0f));
}

void AFlickBobArena::ApplyArenaShape()
{
	if (!BoardBase || Rails.Num() != 4 || Pockets.Num() != 4)
	{
		return;
	}

	const float BottomZ = SurfaceZ - BoardThickness;
	const float PedestalHeight = FMath::Max(80.0f, BottomZ);
	BoardBase->SetRelativeLocation(FVector(0.0f, 0.0f, SurfaceZ - BoardThickness * 0.5f));
	BoardBase->SetRelativeScale3D(FVector(BoardHalfExtent / 50.0f, BoardHalfExtent / 50.0f, BoardThickness / 100.0f));
	BuildFloorCollision();
	if (HighDetailArenaMesh)
	{
		HighDetailArenaMesh->SetRelativeLocation(FVector(0.0f, 0.0f, SurfaceZ - 250.0f));
		HighDetailArenaMesh->SetRelativeScale3D(FVector(
			BoardHalfExtent / 620.0f,
			BoardHalfExtent / 620.0f,
			1.0f));
		HighDetailArenaMesh->SetVisibility(bUsingHighDetailArena, true);
		HighDetailArenaMesh->SetHiddenInGame(!bUsingHighDetailArena, true);
	}
	SetLegacyArenaPresentationVisible(!bUsingHighDetailArena);
	const float StadiumScale = BoardHalfExtent / 620.0f;
	// Retain the spectator design, but leave stadium seating empty for now.
	StadiumCrowd->Configure(true, StadiumScale, SurfaceZ, false);
	for (UStaticMeshComponent* StadiumComponent : {
		HighDetailStadiumStructure.Get(), HighDetailStadiumLights.Get()})
	{
		if (!StadiumComponent) continue;
		StadiumComponent->SetRelativeLocation(FVector(0.0f, 0.0f, SurfaceZ));
		StadiumComponent->SetRelativeScale3D(FVector(StadiumScale));
		StadiumComponent->SetVisibility(bUsingHighDetailStadium, true);
		StadiumComponent->SetHiddenInGame(!bUsingHighDetailStadium, true);
	}
	SetLegacyVenuePresentationVisible(!bUsingHighDetailStadium);
	PlayingSurface->SetRelativeLocation(FVector(0.0f, 0.0f, SurfaceZ + 0.8f));
	PlayingSurface->SetRelativeScale3D(FVector((BoardHalfExtent - 18.0f) / 50.0f, (BoardHalfExtent - 18.0f) / 50.0f, 0.018f));
	const float VisibleSurfaceTop = SurfaceZ + 1.7f;
	Pedestal->SetRelativeLocation(FVector(0.0f, 0.0f, BottomZ - PedestalHeight * 0.5f));
	Pedestal->SetRelativeScale3D(FVector(BoardHalfExtent * 0.42f / 50.0f, BoardHalfExtent * 0.42f / 50.0f, PedestalHeight / 100.0f));
	StageBase->SetRelativeLocation(FVector(0.0f, 0.0f, BottomZ - 18.0f));
	StageBase->SetRelativeScale3D(FVector(BoardHalfExtent * 1.08f / 50.0f, BoardHalfExtent * 1.08f / 50.0f, 0.36f));
	Backdrop->SetRelativeLocation(FVector(0.0f, 0.0f, 10.0f));
	Backdrop->SetRelativeScale3D(FVector(120.0f, 120.0f, 0.2f));
	VenueBackWall->SetRelativeLocation(FVector(0.0f, 1280.0f, 290.0f));
	VenueBackWall->SetRelativeScale3D(FVector(28.0f, 0.36f, 4.3f));

	for (int32 Index = 0; Index < VenuePylons.Num(); ++Index)
	{
		const float Normalized = VenuePylons.Num() > 1
			? static_cast<float>(Index) / static_cast<float>(VenuePylons.Num() - 1)
			: 0.5f;
		const float X = FMath::Lerp(-1120.0f, 1120.0f, Normalized);
		const float Y = 1238.0f + FMath::Abs(X) * 0.035f;
		VenuePylons[Index]->SetRelativeLocation(FVector(X, Y, 335.0f));
		VenuePylons[Index]->SetRelativeScale3D(FVector(0.2f, 0.38f, 6.6f));
		if (VenueLightBars.IsValidIndex(Index) && VenueLightBars[Index])
		{
			VenueLightBars[Index]->SetRelativeLocation(FVector(X, Y - 28.0f, 650.0f));
			VenueLightBars[Index]->SetRelativeScale3D(FVector(1.38f, 0.12f, 0.07f));
		}
	}
	for (int32 Index = 0; Index < VenueBannerPanels.Num(); ++Index)
	{
		const float Normalized = VenueBannerPanels.Num() > 1
			? static_cast<float>(Index) / static_cast<float>(VenueBannerPanels.Num() - 1)
			: 0.5f;
		VenueBannerPanels[Index]->SetRelativeLocation(FVector(FMath::Lerp(-980.0f, 980.0f, Normalized), 1190.0f, 350.0f));
		VenueBannerPanels[Index]->SetRelativeScale3D(FVector(2.35f, 0.08f, 0.62f));
	}
	for (int32 Index = 0; Index < FloorGridSegments.Num(); ++Index)
	{
		const float Normalized = FloorGridSegments.Num() > 1
			? static_cast<float>(Index) / static_cast<float>(FloorGridSegments.Num() - 1)
			: 0.5f;
		FloorGridSegments[Index]->SetRelativeLocation(FVector(FMath::Lerp(-1450.0f, 1450.0f, Normalized), 120.0f, 21.0f));
		FloorGridSegments[Index]->SetRelativeScale3D(FVector(0.018f, 27.0f, 0.012f));
	}

	const float RailOffset = BoardHalfExtent + RailThickness * 0.5f - 5.0f;
	for (int32 Index = 0; Index < Rails.Num(); ++Index)
	{
		const bool bVertical = Index >= 2;
		const float Side = Index % 2 == 0 ? -1.0f : 1.0f;
		Rails[Index]->SetRelativeLocation(bVertical
			? FVector(Side * RailOffset, 0.0f, SurfaceZ + RailHeight * 0.5f)
			: FVector(0.0f, Side * RailOffset, SurfaceZ + RailHeight * 0.5f));
		Rails[Index]->SetRelativeScale3D(bVertical
			? FVector(RailThickness / 100.0f, (BoardHalfExtent * 2.0f + RailThickness * 2.0f) / 100.0f, RailHeight / 100.0f)
			: FVector((BoardHalfExtent * 2.0f + RailThickness * 2.0f) / 100.0f, RailThickness / 100.0f, RailHeight / 100.0f));
		if (RailAccentStrips.IsValidIndex(Index) && RailAccentStrips[Index])
		{
			RailAccentStrips[Index]->SetRelativeLocation(bVertical
				? FVector(Side * (RailOffset - RailThickness * 0.46f), 0.0f, SurfaceZ + RailHeight - 3.0f)
				: FVector(0.0f, Side * (RailOffset - RailThickness * 0.46f), SurfaceZ + RailHeight - 3.0f));
			RailAccentStrips[Index]->SetRelativeScale3D(bVertical
				? FVector(0.055f, BoardHalfExtent * 1.94f / 50.0f, 0.045f)
				: FVector(BoardHalfExtent * 1.94f / 50.0f, 0.055f, 0.045f));
		}
	}

	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector PocketLocation = GetActorTransform().InverseTransformPosition(GetPocketWorldLocation(Index));
		PocketTrims[Index]->SetRelativeLocation(PocketLocation + FVector(0.0f, 0.0f, 0.2f));
		PocketTrims[Index]->SetRelativeScale3D(FVector((PocketRadius + 12.0f) / 50.0f, (PocketRadius + 12.0f) / 50.0f, 0.018f));
		Pockets[Index]->SetRelativeLocation(PocketLocation + FVector(0.0f, 0.0f, 0.55f));
		Pockets[Index]->SetRelativeScale3D(FVector((PocketRadius + 6.0f) / 50.0f, (PocketRadius + 6.0f) / 50.0f, 0.028f));
		PocketDepths[Index]->SetRelativeLocation(PocketLocation + FVector(0.0f, 0.0f, 1.1f));
		PocketDepths[Index]->SetRelativeScale3D(FVector(
			(PocketRadius - 4.0f) / 50.0f,
			(PocketRadius - 4.0f) / 50.0f,
			0.024f));
		const float DepthAlpha = FMath::GetMappedRangeValueClamped(
			FVector2D(4.0f, 60.0f),
			FVector2D(0.0f, 1.0f),
			PocketVisualDepth);
		const float BottomScale = FMath::Lerp(0.68f, 0.5f, DepthAlpha);
		PocketBottoms[Index]->SetRelativeLocation(PocketLocation + FVector(0.0f, FMath::Lerp(-4.0f, -10.0f, DepthAlpha), 1.45f));
		PocketBottoms[Index]->SetRelativeScale3D(FVector(
			PocketRadius * BottomScale / 50.0f,
			PocketRadius * BottomScale * 0.78f / 50.0f,
			0.012f));

		const float RimRadius = PocketRadius + 8.5f;
		const float RimSegmentLength = 2.0f * PI * RimRadius / PocketRimSegmentCount * 0.96f;
		for (int32 SegmentIndex = 0; SegmentIndex < PocketRimSegmentCount; ++SegmentIndex)
		{
			const int32 FlatIndex = Index * PocketRimSegmentCount + SegmentIndex;
			if (!PocketRimSegments.IsValidIndex(FlatIndex) || !PocketRimSegments[FlatIndex])
			{
				continue;
			}
			const float Angle = 2.0f * PI * static_cast<float>(SegmentIndex) / PocketRimSegmentCount;
			const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			UStaticMeshComponent* RimSegment = PocketRimSegments[FlatIndex];
			RimSegment->SetRelativeLocation(
				PocketLocation + Radial * RimRadius + FVector(0.0f, 0.0f, 2.05f));
			RimSegment->SetRelativeRotation(FRotator(
				0.0f,
				FMath::RadiansToDegrees(Angle) + 90.0f,
				0.0f));
			RimSegment->SetRelativeScale3D(FVector(RimSegmentLength / 100.0f, 0.024f, 0.014f));
		}
		const float CapX = (Index % 2 == 0 ? -1.0f : 1.0f) * (BoardHalfExtent + RailThickness * 0.48f);
		const float CapY = (Index < 2 ? -1.0f : 1.0f) * (BoardHalfExtent + RailThickness * 0.48f);
		CornerCaps[Index]->SetRelativeLocation(FVector(CapX, CapY, SurfaceZ + RailHeight + 1.0f));
		CornerCaps[Index]->SetRelativeScale3D(FVector(0.56f, 0.56f, 0.08f));
	}

	for (int32 Index = 0; Index < SurfacePanelLines.Num(); ++Index)
	{
		const bool bVertical = Index < 5;
		const int32 LaneIndex = Index % 5;
		const float Offset = FMath::Lerp(-BoardHalfExtent * 0.68f, BoardHalfExtent * 0.68f, static_cast<float>(LaneIndex) / 4.0f);
		SurfacePanelLines[Index]->SetRelativeLocation(bVertical
			? FVector(Offset, 0.0f, VisibleSurfaceTop - 0.18f)
			: FVector(0.0f, Offset, VisibleSurfaceTop - 0.18f));
		SurfacePanelLines[Index]->SetRelativeScale3D(bVertical
			? FVector(0.009f, BoardHalfExtent * 1.76f / 50.0f, 0.004f)
			: FVector(BoardHalfExtent * 1.76f / 50.0f, 0.009f, 0.004f));
	}

	const float GuideOffset = BoardHalfExtent - 108.0f;
	const float GuideLength = (BoardHalfExtent - 126.0f) * 2.0f;
	for (int32 Index = 0; Index < GuideLines.Num(); ++Index)
	{
		const bool bVertical = Index >= 2;
		const float Side = Index % 2 == 0 ? -1.0f : 1.0f;
		GuideLines[Index]->SetRelativeLocation(bVertical
			? FVector(Side * GuideOffset, 0.0f, VisibleSurfaceTop - 0.58f)
			: FVector(0.0f, Side * GuideOffset, VisibleSurfaceTop - 0.58f));
		GuideLines[Index]->SetRelativeScale3D(bVertical
			? FVector(0.025f, GuideLength / 100.0f, 0.012f)
			: FVector(GuideLength / 100.0f, 0.025f, 0.012f));
	}

	const float StartY = BoardHalfExtent - 158.0f;
	for (int32 Index = 0; Index < StartLines.Num(); ++Index)
	{
		StartLines[Index]->SetRelativeLocation(FVector(
			0.0f,
			Index == 0 ? -StartY : StartY,
			VisibleSurfaceTop - 0.68f));
		StartLines[Index]->SetRelativeScale3D(FVector(3.5f, 0.045f, 0.014f));
	}

	CenterRingOuter->SetRelativeLocation(FVector(0.0f, 0.0f, VisibleSurfaceTop - 0.88f));
	CenterRingOuter->SetRelativeScale3D(FVector(3.9f, 3.9f, 0.018f));
	CenterRingInner->SetRelativeLocation(FVector(0.0f, 0.0f, VisibleSurfaceTop - 0.93f));
	CenterRingInner->SetRelativeScale3D(FVector(3.72f, 3.72f, 0.019f));

	RuntimeMaterials.Reset();
	const auto ColorComponent = [this](UStaticMeshComponent* Component, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = Component ? Component->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
		RuntimeMaterials.Add(Material);
		SetMaterialColor(Material, Color);
	};
	const FLinearColor RailMetal(0.055f, 0.07f, 0.088f, 1.0f);
	const FLinearColor BoardEdge(0.012f, 0.024f, 0.036f, 1.0f);
	const FLinearColor Surface(0.062f, 0.084f, 0.122f, 1.0f);
	const FLinearColor Marking(0.42f, 0.085f, 0.012f, 1.0f);
	ColorComponent(BoardBase, BoardEdge);
	ColorComponent(PlayingSurface, Surface);
	ColorComponent(Pedestal, FLinearColor(0.018f, 0.024f, 0.028f, 1.0f));
	ColorComponent(Backdrop, FLinearColor(0.002f, 0.004f, 0.008f, 1.0f));
	ColorComponent(StageBase, FLinearColor(0.006f, 0.014f, 0.023f, 1.0f));
	ColorComponent(VenueBackWall, FLinearColor(0.001f, 0.003f, 0.006f, 1.0f));
	for (UStaticMeshComponent* Rail : Rails) ColorComponent(Rail, RailMetal);
	for (int32 Index = 0; Index < RailAccentStrips.Num(); ++Index)
	{
		const FLinearColor Accent = Index == 0
			? GetTeamColor(EFlickTeam::Player1)
			: Index == 1 ? GetTeamColor(EFlickTeam::Player2) : FLinearColor(0.14f, 0.2f, 0.23f, 1.0f);
		ColorComponent(RailAccentStrips[Index], Accent);
	}
	for (int32 Index = 0; Index < PocketTrims.Num(); ++Index)
	{
		ColorComponent(PocketTrims[Index], Index < 2
			? GetTeamColor(EFlickTeam::Player1)
			: GetTeamColor(EFlickTeam::Player2));
	}
	for (UStaticMeshComponent* Pocket : Pockets) ColorComponent(Pocket, FLinearColor(0.075f, 0.09f, 0.11f, 1.0f));
	for (UStaticMeshComponent* PocketDepth : PocketDepths) ColorComponent(PocketDepth, FLinearColor(0.001f, 0.002f, 0.004f, 1.0f));
	for (UStaticMeshComponent* PocketBottom : PocketBottoms) ColorComponent(PocketBottom, FLinearColor(0.012f, 0.022f, 0.032f, 1.0f));
	for (int32 FlatIndex = 0; FlatIndex < PocketRimSegments.Num(); ++FlatIndex)
	{
		const int32 PocketIndex = FlatIndex / PocketRimSegmentCount;
		const FLinearColor TeamAccent = PocketIndex < 2
			? GetTeamColor(EFlickTeam::Player1)
			: GetTeamColor(EFlickTeam::Player2);
		ColorComponent(PocketRimSegments[FlatIndex], FMath::Lerp(
			FLinearColor(0.18f, 0.23f, 0.28f, 1.0f),
			TeamAccent,
			0.68f));
	}
	for (int32 Index = 0; Index < CornerCaps.Num(); ++Index)
	{
		ColorComponent(CornerCaps[Index], Index < 2
			? GetTeamColor(EFlickTeam::Player1)
			: GetTeamColor(EFlickTeam::Player2));
	}
	for (UStaticMeshComponent* Guide : GuideLines) ColorComponent(Guide, FLinearColor(0.4f, 0.47f, 0.54f, 1.0f));
	for (UStaticMeshComponent* PanelLine : SurfacePanelLines) ColorComponent(PanelLine, FLinearColor(0.035f, 0.055f, 0.078f, 1.0f));
	ColorComponent(StartLines[0], GetTeamColor(EFlickTeam::Player1));
	ColorComponent(StartLines[1], GetTeamColor(EFlickTeam::Player2));
	ColorComponent(CenterRingOuter, Marking);
	ColorComponent(CenterRingInner, Surface);
	for (UStaticMeshComponent* Pylon : VenuePylons) ColorComponent(Pylon, FLinearColor(0.008f, 0.018f, 0.028f, 1.0f));
	for (int32 Index = 0; Index < VenueBannerPanels.Num(); ++Index)
	{
		ColorComponent(VenueBannerPanels[Index], Index % 2 == 0
			? FLinearColor(0.0f, 0.075f, 0.14f, 1.0f)
			: FLinearColor(0.14f, 0.022f, 0.004f, 1.0f));
	}
	for (int32 Index = 0; Index < VenueLightBars.Num(); ++Index)
	{
		ColorComponent(VenueLightBars[Index], Index < VenueLightBars.Num() / 2
			? FLinearColor(0.0f, 0.62f, 0.96f, 1.0f)
			: Index == VenueLightBars.Num() / 2
				? FLinearColor(0.72f, 0.84f, 0.94f, 1.0f)
				: FLinearColor(1.0f, 0.2f, 0.025f, 1.0f));
	}
	for (UStaticMeshComponent* GridLine : FloorGridSegments) ColorComponent(GridLine, FLinearColor(0.004f, 0.026f, 0.042f, 1.0f));
}

void AFlickBobArena::SetLegacyArenaPresentationVisible(const bool bVisible)
{
	TArray<UStaticMeshComponent*> BoardPresentation = {
		BoardBase.Get(), PlayingSurface.Get(), CenterRingOuter.Get(), CenterRingInner.Get()
	};
	for (UStaticMeshComponent* Component : Rails) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : PocketTrims) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : Pockets) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : PocketDepths) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : PocketBottoms) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : PocketRimSegments) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : RailAccentStrips) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : CornerCaps) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : GuideLines) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : StartLines) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : SurfacePanelLines) BoardPresentation.Add(Component);
	for (UStaticMeshComponent* Component : BoardPresentation)
	{
		if (Component)
		{
			Component->SetVisibility(bVisible, true);
			Component->SetHiddenInGame(!bVisible, true);
		}
	}
}

void AFlickBobArena::SetLegacyVenuePresentationVisible(const bool bVisible)
{
	TArray<UStaticMeshComponent*> VenuePresentation = {
		Pedestal.Get(), Backdrop.Get(), StageBase.Get(), VenueBackWall.Get()
	};
	for (UStaticMeshComponent* Component : VenuePylons) VenuePresentation.Add(Component);
	for (UStaticMeshComponent* Component : VenueBannerPanels) VenuePresentation.Add(Component);
	for (UStaticMeshComponent* Component : VenueLightBars) VenuePresentation.Add(Component);
	for (UStaticMeshComponent* Component : FloorGridSegments) VenuePresentation.Add(Component);
	for (UStaticMeshComponent* Component : VenuePresentation)
	{
		if (!Component) continue;
		Component->SetVisibility(bVisible, true);
		Component->SetHiddenInGame(!bVisible, true);
	}
}

void AFlickBobArena::BuildFloorCollision()
{
	const FVector4 Shape(BoardHalfExtent, BoardThickness, PocketRadius, PocketInset);
	FloorCollision->SetRelativeLocation(FVector(0, 0, SurfaceZ));
	if (Shape == LastFloorShape) return;
	LastFloorShape = Shape;
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TMap<FIntVector, int32> WeldedVertices;
	const auto VertexIndex = [&](const FVector& Point)
	{
		const FIntVector Key(FMath::RoundToInt(Point.X * 1000),
			FMath::RoundToInt(Point.Y * 1000), FMath::RoundToInt(Point.Z * 1000));
		if (const int32* Existing = WeldedVertices.Find(Key)) return *Existing;
		const int32 Index = Vertices.Add(FVector(Key) / 1000.0);
		WeldedVertices.Add(Key, Index);
		return Index;
	};
	const auto Triangle = [&](const FVector& A, const FVector& B, const FVector& C)
	{
		const int32 IA = VertexIndex(A), IB = VertexIndex(B), IC = VertexIndex(C);
		if (IA == IB || IB == IC || IC == IA) return;
		if (FVector::CrossProduct(Vertices[IB] - Vertices[IA], Vertices[IC] - Vertices[IA]).SizeSquared() < 1.e-8) return;
		// Unreal procedural collision flips winding. Clockwise faces point up.
		Triangles.Append({IA, IC, IB});
	};
	const auto FloorPatch = [&](const TArray<FVector>& Polygon)
	{
		FVector Center = FVector::ZeroVector;
		for (const FVector& Point : Polygon) Center += Point;
		Center /= Polygon.Num();
		for (int32 I = 0; I < Polygon.Num(); ++I)
		{
			const FVector A = Polygon[I], B = Polygon[(I + 1) % Polygon.Num()];
			Triangle(Center, A, B);
		}
	};
	const float Center = BoardHalfExtent - PocketInset;
	const float Low = Center - PocketRadius, High = Center + PocketRadius;
	// Build the pocket rays once and derive ALL rectangle cuts from those exact
	// snapped endpoints. Separately recomputing sin/cos cuts left tiny T-junctions
	// that Chaos treated as exposed edges on an otherwise coplanar tabletop.
	TArray<FVector2D> InnerOffsets, OuterOffsets;
	TArray<float> Cuts;
	for (int32 I = 0; I < PocketRimSegmentCount; ++I)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * I / PocketRimSegmentCount;
		const double X = FMath::Cos(Angle), Y = FMath::Sin(Angle);
		const double Denominator = FMath::Max(FMath::Abs(X), FMath::Abs(Y));
		const auto Snap = [](double Value) { return FMath::RoundToDouble(Value * 1000.0) / 1000.0; };
		InnerOffsets.Add(FVector2D(Snap(PocketRadius * X), Snap(PocketRadius * Y)));
		const FVector2D Outer(Snap(PocketRadius * X / Denominator), Snap(PocketRadius * Y / Denominator));
		OuterOffsets.Add(Outer);
		for (float Sign : {-1.0f, 1.0f})
		{
			Cuts.AddUnique(Sign * Center + static_cast<float>(Outer.X));
			Cuts.AddUnique(Sign * Center + static_cast<float>(Outer.Y));
		}
	}
	Cuts.Sort();
	const auto Rectangle = [&](float X0, float X1, float Y0, float Y1)
	{
		TArray<FVector> Polygon;
		Polygon.Add(FVector(X0, Y0, 0));
		for (float Cut : Cuts) if (Cut > X0 + .001f && Cut < X1 - .001f) Polygon.Add(FVector(Cut, Y0, 0));
		Polygon.Add(FVector(X1, Y0, 0));
		for (float Cut : Cuts) if (Cut > Y0 + .001f && Cut < Y1 - .001f) Polygon.Add(FVector(X1, Cut, 0));
		Polygon.Add(FVector(X1, Y1, 0));
		for (int32 I = Cuts.Num() - 1; I >= 0; --I) if (Cuts[I] > X0 + .001f && Cuts[I] < X1 - .001f) Polygon.Add(FVector(Cuts[I], Y1, 0));
		Polygon.Add(FVector(X0, Y1, 0));
		for (int32 I = Cuts.Num() - 1; I >= 0; --I) if (Cuts[I] > Y0 + .001f && Cuts[I] < Y1 - .001f) Polygon.Add(FVector(X0, Cuts[I], 0));
		FloorPatch(Polygon);
	};
	Rectangle(-BoardHalfExtent, -High, -BoardHalfExtent, BoardHalfExtent);
	Rectangle(-Low, Low, -BoardHalfExtent, BoardHalfExtent);
	Rectangle(High, BoardHalfExtent, -BoardHalfExtent, BoardHalfExtent);
	for (float X0 : {-High, Low})
	{
		Rectangle(X0, X0 + 2 * PocketRadius, -BoardHalfExtent, -High);
		Rectangle(X0, X0 + 2 * PocketRadius, -Low, Low);
		Rectangle(X0, X0 + 2 * PocketRadius, High, BoardHalfExtent);
	}
	for (float CX : {-Center, Center})
	for (float CY : {-Center, Center})
	for (int32 I = 0; I < PocketRimSegmentCount; ++I)
	{
		FVector Inner[2], Outer[2];
		for (int32 J = 0; J < 2; ++J)
		{
			const int32 Ray = (I + J) % PocketRimSegmentCount;
			Inner[J] = FVector(CX + InnerOffsets[Ray].X, CY + InnerOffsets[Ray].Y, 0);
			Outer[J] = FVector(CX + OuterOffsets[Ray].X, CY + OuterOffsets[Ray].Y, 0);
		}
		FloorPatch({Inner[0], Outer[0], Outer[1], Inner[1]});
	}
	// Collision represents only the playable plane. The visual well supplies its
	// walls/depth; no vertical lip or underside can deflect a puck as it falls.
	FloorCollision->CreateMeshSection(0, Vertices, Triangles, {}, {}, {}, {}, true);
}

void AFlickBobArena::ApplyPhysicsMaterials()
{
	if (!BoardBase)
	{
		return;
	}
	if (!BoardPhysicalMaterial)
	{
		BoardPhysicalMaterial = NewObject<UPhysicalMaterial>(this, TEXT("BobBoardPhysicalMaterial"));
	}
	if (!RailPhysicalMaterial)
	{
		RailPhysicalMaterial = NewObject<UPhysicalMaterial>(this, TEXT("BobRailPhysicalMaterial"));
	}
	BoardPhysicalMaterial->Friction = 0.035f;
	BoardPhysicalMaterial->Restitution = 0.18f;
	BoardPhysicalMaterial->bOverrideFrictionCombineMode = true;
	BoardPhysicalMaterial->FrictionCombineMode = EFrictionCombineMode::Average;
	BoardPhysicalMaterial->bOverrideRestitutionCombineMode = true;
	BoardPhysicalMaterial->RestitutionCombineMode = EFrictionCombineMode::Average;
	RailPhysicalMaterial->Friction = 0.04f;
	RailPhysicalMaterial->Restitution = 0.48f;
	RailPhysicalMaterial->bOverrideFrictionCombineMode = true;
	RailPhysicalMaterial->FrictionCombineMode = EFrictionCombineMode::Average;
	RailPhysicalMaterial->bOverrideRestitutionCombineMode = true;
	RailPhysicalMaterial->RestitutionCombineMode = EFrictionCombineMode::Average;
	BoardBase->SetPhysMaterialOverride(BoardPhysicalMaterial);
	FloorCollision->SetPhysMaterialOverride(BoardPhysicalMaterial);
	for (UStaticMeshComponent* Rail : Rails)
	{
		Rail->SetPhysMaterialOverride(RailPhysicalMaterial);
	}
}
