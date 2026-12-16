#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Arena/FlickTestArena.h"
#include "Player/FlickCameraPawn.h"
#include "Core/FlickModeRules.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickOneVsOneArenaTest, "FLICK.Visuals.KnockoutArenaTheme",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickOneVsOneCameraTest, "FLICK.Visuals.OneVsOneCameraIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlickOneVsOneArenaTest::RunTest(const FString& Parameters)
{
	const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AFlickTestArena* Arena = World->SpawnActor<AFlickTestArena>();
	if (!TestNotNull(TEXT("Test arena"), Arena))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	TInlineComponentArray<UStaticMeshComponent*> Components(Arena);
	Arena->InitializeTestArena(650.0f, 50.0f, 250.0f, 1);
	UStaticMeshComponent* Deck = nullptr;
	UStaticMeshComponent* FirstSwitch = nullptr;
	TArray<UStaticMeshComponent*> Surrounds;
	int32 LensComponents = 0;
	TArray<UStaticMeshComponent*> Colliders;
	TArray<FTransform> ColliderTransforms;
	for (UStaticMeshComponent* Component : Components)
	{
		if (Component->GetFName() == TEXT("WorkshopArenaMesh")) Deck = Component;
		if (Component->GetFName() == TEXT("ControlSwitchOuter_00")) FirstSwitch = Component;
		if (Component->GetName().StartsWith(TEXT("ControlSwitchOuter_"))
			|| Component->GetName().StartsWith(TEXT("DividerSocket_"))) Surrounds.Add(Component);
		if (Component->GetName().StartsWith(TEXT("OneVsOneRim")))
		{
			++LensComponents;
			TestFalse(TEXT("Material lenses keep coplanar fallback inserts hidden"), Component->IsVisible());
			TestEqual(TEXT("Rim dressing cannot collide with pucks"), Component->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			TestFalse(TEXT("Rim dressing cannot overlap or trigger switches"), Component->GetGenerateOverlapEvents());
		}
		if (Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			Colliders.Add(Component);
			ColliderTransforms.Add(Component->GetComponentTransform());
		}
	}
	TestEqual(TEXT("Four batched non-colliding rim components"), LensComponents, 4);
	const auto CheckBezels = [&]()
	{
		int32 Checked = 0;
		for (UStaticMeshComponent* Surround : Surrounds)
		{
			for (int32 Slot = 0; Slot < Surround->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Source = Surround->GetStaticMesh()->GetMaterial(Slot);
				if (!Source || (!Source->GetName().Contains(TEXT("Brushed_Titanium"))
					&& !Source->GetName().Contains(TEXT("Accent_Metal")))) continue;
				auto* Finish = Surround->GetMaterial(Slot);
				if (!TestNotNull(TEXT("Bezel finish"), Finish)) continue;
				const bool bSocket = Surround->GetName().StartsWith(TEXT("DividerSocket_"));
				float Offset = 0.f, OriginalOffset = 0.f;
				Source->GetScalarParameterValue(FMaterialParameterInfo(TEXT("RenderLayerOffset")), OriginalOffset);
				Finish->GetScalarParameterValue(FMaterialParameterInfo(TEXT("RenderLayerOffset")), Offset);
				TestEqual(TEXT("Socket art stays recessed and switch rims keep their depth"), Offset, bSocket ? -2.f : OriginalOffset);
				FLinearColor Color;
				Finish->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Color);
				const FLinearColor Expected = bSocket ? FLinearColor(.09f,.135f,.17f) : FLinearColor(.48f,.54f,.58f);
				TestTrue(TEXT("Socket channel is gunmetal and switch bezel is satin silver"), Color.Equals(Expected, .001f));
				++Checked;
			}
		}
		TestEqual(TEXT("Checked all switch and socket finishes"), Checked,
			AFlickTestArena::MaxMechanismCount + AFlickTestArena::MaxPossibleLocationCount);
	};
	CheckBezels();
	UMaterialInterface* StateAccent = FirstSwitch
		? FirstSwitch->GetMaterial(FirstSwitch->GetMaterialIndex(TEXT("09_Switch_Accent"))) : nullptr;
	TestNotNull(TEXT("Switch state material remains available"), StateAccent);
	TestEqual(TEXT("1v1 board radius is unchanged"), Arena->GetRadius(), 650.0f);
	TArray<FVector> DividerLocations;
	for (int32 Index = 0; Index < Arena->GetMechanismCount(); ++Index) DividerLocations.Add(Arena->GetDividerWorldCenter(Index));
	Arena->SetMenuPresentationEnabled(true);
	Arena->SetMenuPresentationEnabled(false);
	for (int32 Index = 0; Index < Colliders.Num(); ++Index)
		TestTrue(TEXT("Presentation does not move any collider"), Colliders[Index]->GetComponentTransform().Equals(ColliderTransforms[Index]));
	for (int32 Index = 0; Index < DividerLocations.Num(); ++Index)
		TestTrue(TEXT("Presentation does not move dividers"), Arena->GetDividerWorldCenter(Index).Equals(DividerLocations[Index]));
	if (TestNotNull(TEXT("Imported deck"), Deck))
	{
		// Collars are drawn on the existing mesh. Verify the live shader
		// parameters instead of looking for instances of the fallback art.
		const auto CheckRim = [&](float Radius)
		{
			int32 Collars = 0;
			for (int32 Slot = 0; Slot < Deck->GetNumMaterials(); ++Slot)
			{
				auto* Finish = Deck->GetMaterial(Slot);
				float Enabled = 0.f;
				if (!Finish || !Finish->GetScalarParameterValue(FMaterialParameterInfo(TEXT("RimCollarFinish")), Enabled)
					|| Enabled < .5f) continue;
				++Collars;
				TestTrue(TEXT("Collar uses architectural metal"), Finish->GetMaterial()
					&& Finish->GetMaterial()->GetFName() == TEXT("M_ArchitecturalMetal"));
				const auto CheckParameter = [&](const TCHAR* Name, float Expected)
				{
					float Value = 0.f;
					TestTrue(Name, Finish->GetScalarParameterValue(FMaterialParameterInfo(Name), Value));
					TestEqual(Name, Value, Expected);
				};
				CheckParameter(TEXT("ArenaRadius"), Radius);
				CheckParameter(TEXT("ArenaSurfaceZ"), Arena->GetSurfaceZ());
				CheckParameter(TEXT("RimLensCount"), static_cast<float>(Arena->RimLensCount));
				CheckParameter(TEXT("RimLensStrength"), Arena->RimLensEmission);
			}
			TestTrue(TEXT("Deck has illuminated collar materials"), Collars > 0);
		};
		CheckRim(650.f);
		Arena->SetMenuPresentationEnabled(true);
		for (const int32 TeamSize : {2, 3})
		{
			const float Radius = FlickModeRules::GetArenaRadius(EFlickMatchVariant::Classic, TeamSize);
			const float Scale = Radius / 650.0f;
			Arena->InitializeTestArena(Radius, 50.0f, 250.0f, TeamSize);
			Arena->SetMenuPresentationEnabled(false);
			for (int32 Slot = 0; Slot < Deck->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Material = Deck->GetMaterial(Slot);
				auto* Source = Deck->GetStaticMesh()->GetMaterial(Slot);
				if (!Material || !Source || !Source->GetName().Contains(TEXT("Arena_Surface"))) continue;
				FLinearColor Color;
				float Metallic = 0.0f, Roughness = 0.0f;
				Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Color);
				Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Metallic")), Metallic);
				Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Roughness")), Roughness);
				TestTrue(TEXT("Every format keeps the tuned deck"), Color.Equals(Arena->OneVsOneDeckTint, 0.001f));
				TestEqual(TEXT("Every format keeps the same metallic response"), Metallic, Arena->OneVsOneDeckMetallic);
				TestEqual(TEXT("Every format keeps the same satin roughness"), Roughness, Arena->OneVsOneDeckRoughness);
			}
			CheckBezels();
			CheckRim(Radius);
			for (UStaticMeshComponent* Component : Components)
			{
				if (Component->GetName().StartsWith(TEXT("Stadium")))
				{
					TestTrue(TEXT("Stadium follows arena size"), Component->GetRelativeScale3D().Equals(FVector(Scale), 0.001f));
					TestEqual(TEXT("Stadium remains visual only"), Component->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
					for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
					{
						UMaterialInterface* Source = Component->GetStaticMesh()->GetMaterial(Slot);
						float OriginalEmission = 0.0f, Emission = 0.0f;
						Source->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Emission")), OriginalEmission);
						Component->GetMaterial(Slot)->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Emission")), Emission);
						if (OriginalEmission > 0.1f)
							TestTrue(TEXT("All formats share the balanced warm/cyan stadium emitters"),
								FMath::IsNearlyEqual(Emission, OriginalEmission * (Source->GetName().Contains(TEXT("Warm")) ? 0.40f : 2.0f)));
					}
				}
				if (Component->GetName().StartsWith(TEXT("OneVsOneRim")))
				{
					TestFalse(TEXT("Shader lenses stay free of overlapping geometry"), Component->IsVisible());
					auto* Instances = Cast<UInstancedStaticMeshComponent>(Component);
					if (TestNotNull(TEXT("Batched fallback rim"), Instances))
						TestEqual(TEXT("Format changes do not accumulate rim instances"), Instances->GetInstanceCount(), 0);
				}
			}
			// Snapshot this format's gameplay geometry before switching presentation.
			TArray<FTransform> FormatColliders;
			for (UStaticMeshComponent* Collider : Colliders) FormatColliders.Add(Collider->GetComponentTransform());
			Arena->SetMenuPresentationEnabled(true);
			Arena->SetMenuPresentationEnabled(false);
			for (int32 Index = 0; Index < Colliders.Num(); ++Index)
				TestTrue(TEXT("Larger-format presentation never moves colliders"), Colliders[Index]->GetComponentTransform().Equals(FormatColliders[Index]));
			Arena->SetMenuPresentationEnabled(true);
		}
		Arena->InitializeTestArena(650.0f, 50.0f, 250.0f, 1);
		Arena->SetMenuPresentationEnabled(false);
		bool bFoundFloor = false;
		for (int32 Slot = 0; Slot < Deck->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Material = Deck->GetMaterial(Slot);
			auto* Source = Deck->GetStaticMesh()->GetMaterial(Slot);
			if (Material && Source && Source->GetName().Contains(TEXT("Arena_Surface")))
			{
				FLinearColor Color;
				Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Color);
				TestTrue(TEXT("Returning to 1v1 restores the tuned deck"), Color.Equals(Arena->OneVsOneDeckTint, .001f));
				float Metallic = 0.0f, Roughness = 0.0f, SurfaceLift = 0.0f;
				Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Metallic")), Metallic);
				Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Roughness")), Roughness);
				Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SurfaceLift")), SurfaceLift);
				TestEqual(TEXT("Gameplay floor uses the tuned metallic response"), Metallic, Arena->OneVsOneDeckMetallic);
				TestEqual(TEXT("Gameplay floor remains satin rather than mirror smooth"), Roughness, Arena->OneVsOneDeckRoughness);
				TestTrue(TEXT("Self illumination does not flatten the metal lighting"), SurfaceLift <= 0.03f);
				Arena->SetMenuPresentationEnabled(true);
				Deck->GetMaterial(Slot)->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Metallic")), Metallic);
				Deck->GetMaterial(Slot)->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Roughness")), Roughness);
				TestEqual(TEXT("Menu keeps the 1v1 metallic response instead of overwriting it"), Metallic, Arena->OneVsOneDeckMetallic);
				TestEqual(TEXT("Switchyard menu retains the live deck finish"), Roughness, Arena->OneVsOneDeckRoughness);
				CheckRim(650.f);
				Arena->SetMenuPresentationEnabled(false);
				bFoundFloor = true;
			}
		}
		TestTrue(TEXT("Verified actual deck material"), bFoundFloor);
	}
	if (FirstSwitch && StateAccent)
	{
		TestTrue(TEXT("Cosmetic/format changes never replace the state-owned switch material"),
			FirstSwitch->GetMaterial(FirstSwitch->GetMaterialIndex(TEXT("09_Switch_Accent"))) == StateAccent);
		Arena->BeginReplayPresentation();
		Arena->ApplyReplayDividerState(1);
		FLinearColor Color;
		StateAccent->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Color);
		FLinearColor RaisedColor = Arena->GetMechanismColor(0) * 0.92f;
		RaisedColor.A = 1.0f;
		TestTrue(TEXT("Raised switch still displays the authoritative mechanism colour"),
			Color.Equals(RaisedColor, 0.001f));
		Arena->EndReplayPresentation();
		StateAccent->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), Color);
		FLinearColor ClosedColor = Arena->GetMechanismColor(0) * 0.56f;
		ClosedColor.A = 1.0f;
		TestTrue(TEXT("Closed switch still displays the authoritative mechanism colour"), Color.Equals(ClosedColor, 0.001f));
	}
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

bool FFlickOneVsOneCameraTest::RunTest(const FString& Parameters)
{
	AFlickCameraPawn* Pawn = NewObject<AFlickCameraPawn>();
	UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	if (!TestNotNull(TEXT("Camera"), Camera)) return false;
	Pawn->SetTestArenaPresentation(true);
	const float GameplayBloom = Camera->PostProcessSettings.BloomIntensity;
	Pawn->SetMenuPresentation(true);
	Pawn->SetMenuOrbitEnabled(true);
	const float OtherMenuFstop = Camera->PostProcessSettings.DepthOfFieldFstop;
	Pawn->SetOneVsOneArenaPresentation(true);
	TestEqual(TEXT("1v1 menu has tuned localized glow"), Camera->PostProcessSettings.BloomIntensity, Pawn->OneVsOneMenuBloomIntensity);
	TestEqual(TEXT("1v1 menu has tuned background focus"), Camera->PostProcessSettings.DepthOfFieldFstop, Pawn->OneVsOneMenuFstop);
	Pawn->SetMenuPresentation(false);
	TestEqual(TEXT("Gameplay does not inherit cinematic bloom"), Camera->PostProcessSettings.BloomIntensity, GameplayBloom);
	TestFalse(TEXT("Gameplay does not inherit cinematic depth of field"), Camera->PostProcessSettings.bOverride_DepthOfFieldFstop);
	TestFalse(TEXT("Gameplay does not inherit the cinematic sensor"), Camera->PostProcessSettings.bOverride_DepthOfFieldSensorWidth);
	Pawn->SetMenuPresentation(true);
	Pawn->SetOneVsOneArenaPresentation(false);
	TestEqual(TEXT("Other formats keep their existing menu bloom"), Camera->PostProcessSettings.BloomIntensity, Pawn->MenuBloomIntensity);
	TestEqual(TEXT("Other formats keep their existing menu focus"), Camera->PostProcessSettings.DepthOfFieldFstop, OtherMenuFstop);
	return true;
}
#endif
