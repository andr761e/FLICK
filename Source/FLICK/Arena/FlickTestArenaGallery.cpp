#include "Arena/FlickTestArena.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/FlickGameState.h"
#include "Materials/MaterialInstanceDynamic.h"


void AFlickTestArena::CreateGallery(UStaticMesh* Box)
{
	auto* Surface = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/TestArena/Arena/M_ArchitecturalMetal.M_ArchitecturalMetal"));
	if (!Box || !Surface) return;

	// Children inherit the authored stadium scale and surface origin in every format.
	auto Batch = [&](const TCHAR* Name, FLinearColor Color, float Emission)
	{
		auto* Mesh = NewObject<UInstancedStaticMeshComponent>(this, Name);
		Mesh->SetupAttachment(StadiumStructureMesh);
		Mesh->SetStaticMesh(Box);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibleInRayTracing(false);
		auto* Finish = Mesh->CreateDynamicMaterialInstance(0, Surface);
		Finish->SetScalarParameterValue(TEXT("SurfaceLift"), 0.f);
		Finish->SetVectorParameterValue(TEXT("BaseColor"), Color);
		Finish->SetScalarParameterValue(TEXT("Metallic"), .64f);
		Finish->SetScalarParameterValue(TEXT("Roughness"), .36f);
		Finish->SetScalarParameterValue(TEXT("Emission"), Emission);
		if (Emission > 0.f) GallerySignal = Finish;
		return Mesh;
	};
	auto* Frame = Batch(TEXT("GalleryFrame"), FLinearColor(.018f,.033f,.052f), 0.f);
	auto* Trim = Batch(TEXT("GalleryTrim"), FLinearColor(.095f,.13f,.16f), 0.f);
	auto* Rail = Batch(TEXT("GalleryRail"), FLinearColor(1.f,.39f,.08f), 2.f);
	for (int32 Bay = 0; Bay < 24; ++Bay)
	{
		const FRotator Rotation(0., Bay * 15., 0.);
		auto Place = [&](UInstancedStaticMeshComponent* Mesh, double Radius, double Z,
			double Depth, double Width, double Height, double Offset = 0.)
		{
			Mesh->AddInstance(FTransform(Rotation, Rotation.RotateVector(FVector(Radius, Offset, Z)),
				FVector(Depth, Width, Height) / 100.));
		};
		// Cantilevered upper gallery with a clear central camera aperture.
		Place(Frame, 1440, 405, 166, 376, 40);
		Place(Trim, 1356, 389, 6, 349, 6);
		Place(Rail, 1365, 382, 5, 282, 5);
		if (Bay % 2 == 0 && Bay % 6 != 0)
		{
			Place(Frame, 1510, 216, 39, 82, 337);
			Place(Trim, 1489, 216, 5, 8, 320, -32);
			Place(Rail, 1489, 206, 4, 6, 246, 21);
		}
		if (Bay % 6 != 3) continue;
		// Four double-line boards above the seating, between the original team lights.
		Place(Trim, 1484, 184, 20, 522, 133);
		Place(Frame, 1471, 184, 11, 516, 127);
		Place(Rail, 1464, 125, 2, 404, 2);
		for (double Side : {-1.,1.})
		{
			Place(Trim, 1463, 184, 4, 21, 129, Side * 249);
			Place(Rail, 1460, 184, 2, 4, 72, Side * 249);
		}
		// Inset cue strips on the front of the first seating riser, below the step.
		for (int32 Section = -3; Section <= 3; ++Section)
		{
			const FRotator Riser(0., Rotation.Yaw + Section * 7., 0.);
			Rail->AddInstance(FTransform(Riser, Riser.RotateVector(FVector(1171,0,-38)), FVector(.02,1.26,.035)));
		}
		auto* Board = NewObject<UTextRenderComponent>(this, *FString::Printf(TEXT("GalleryBoard%d"), Bay));
		Board->SetupAttachment(StadiumStructureMesh);
		Board->SetRelativeLocation(Rotation.RotateVector(FVector(1462,0,184)));
		Board->SetRelativeRotation(FRotator(0.,Rotation.Yaw+180.,0.));
		Board->SetHorizontalAlignment(EHTA_Center);
		Board->SetVerticalAlignment(EVRTA_TextCenter);
		Board->SetWorldSize(32.f);
		Board->SetTextRenderColor(FColor(148,220,246));
		Board->SetText(FText::FromString(TEXT("FLICK\nKNOCKOUT")));
		Board->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Board->SetCastShadow(false);
		Board->SetVisibleInRayTracing(false);
		GalleryBoards.Add(Board);
		Board->RegisterComponent();
	}
	Frame->RegisterComponent();
	Trim->RegisterComponent();
	Rail->RegisterComponent();
}

void AFlickTestArena::UpdateGallery(float DeltaSeconds)
{
	if (!GallerySignal || IsHidden() || GetNetMode() == NM_DedicatedServer) return;
	GalleryRefresh += DeltaSeconds;
	if (GalleryRefresh < .08f) return;
	const float Step = GalleryRefresh;
	GalleryRefresh = 0.f;
	const auto* State = GetWorld()->GetGameState<AFlickGameState>();
	const bool Live = State && State->IsGameplayActive() && !bMenuMaterialsEnabled
		&& !bLockerMaterialsEnabled && !bReplayPresentationActive && !GetWorld()->IsPlayingReplay();
	const FIntPoint Score = Live ? FIntPoint(State->Player1RoundsWon, State->Player2RoundsWon) : FIntPoint(-1,-1);
	const int32 Round = Live ? State->RoundNumber : 0;
	const bool NewRound = Round != GalleryRound || Score.X < GalleryScore.X || Score.Y < GalleryScore.Y;
	FIntPoint KOs(0,0);
	if (Live)
		for (const auto& Stats : State->PlayerMatchStats)
			(Stats.Team == EFlickTeam::Player1 ? KOs.X : KOs.Y) += Stats.Knockouts;
	const bool MatchPoint = Live && !State->bSeriesComplete && FMath::Max(Score.X,Score.Y) == State->RoundsToWin-1;
	const bool Winning = Live && State->WinnerTeam != EFlickTeam::None;
	const bool PulseEnded = GalleryPulse > 0.f && GalleryPulse <= Step;
	GalleryPulse = FMath::Max(0.f, GalleryPulse-Step);
	if (NewRound)
	{
		GalleryPulse = 0.f;
		if (Round <= 1) GalleryIntro = 0.f;
	}
	else if ((Winning && Score != GalleryScore) || KOs.X > GalleryKnockouts.X || KOs.Y > GalleryKnockouts.Y)
	{
		const bool Blue = Winning ? State->WinnerTeam == EFlickTeam::Player1 : KOs.X > GalleryKnockouts.X;
		GalleryPulseColor = Blue ? FLinearColor(.01f,.70f,1.f) : FLinearColor(1.f,.18f,.015f);
		GalleryPulse = Winning ? (State->bSeriesComplete ? 2.4f : 1.4f) : .72f;
		GalleryEvent = Blue ? TEXT("BLUE KNOCKOUT") : TEXT("ORANGE KNOCKOUT");
	}
	const FLinearColor Amber(1.f,.39f,.08f);
	const float Blend = FMath::SmoothStep(0.f,.55f,GalleryPulse);
	const bool Starting = GalleryIntro < 1.f;
	GalleryIntro = FMath::Min(1.f,GalleryIntro+Step);
	if (GalleryPulse > 0.f || PulseEnded || NewRound || Starting || Score != GalleryScore || GalleryCaption.IsEmpty())
	{
		GallerySignal->SetVectorParameterValue(TEXT("BaseColor"), FMath::Lerp(Amber,GalleryPulseColor,Blend));
		GallerySignal->SetScalarParameterValue(TEXT("Emission"), (.45f+1.55f*GalleryIntro)*(MatchPoint ? 1.12f : 1.f)+Blend);
	}
	if (NewRound || Score != GalleryScore || KOs != GalleryKnockouts || PulseEnded || GalleryCaption.IsEmpty())
	{
		FString Caption = TEXT("FLICK\nKNOCKOUT");
		if (Live)
		{
			FString Status = FString::Printf(TEXT("ROUND %02d"), Round);
			if (Winning)
				Status = FString(State->WinnerTeam == EFlickTeam::Player1 ? TEXT("BLUE") : TEXT("ORANGE"))
					+ (State->bSeriesComplete ? TEXT(" WINS") : TEXT(" TAKES ROUND"));
			else if (GalleryPulse > 0.f) Status = GalleryEvent;
			else if (MatchPoint) Status += TEXT("   MATCH POINT");
			Caption = FString::Printf(TEXT("BLUE   %d  -  %d   ORANGE\n%s"),Score.X,Score.Y,*Status);
		}
		if (Caption != GalleryCaption)
		{
			GalleryCaption = Caption;
			const FText Text = FText::FromString(Caption);
			for (UTextRenderComponent* Board : GalleryBoards) Board->SetText(Text);
		}
	}
	GalleryScore = Score;
	GalleryRound = Round;
	GalleryKnockouts = KOs;
}
