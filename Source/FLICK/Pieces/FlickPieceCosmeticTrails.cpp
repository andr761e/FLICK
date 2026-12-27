#include "Pieces/FlickPiece.h"
#include "Audio/FlickAudioDirector.h"
#include "Core/FlickTrailStyle.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	constexpr float SampleInterval = 1.0f / 60.0f;
	constexpr int32 MaxSamples = 48;
	constexpr float MaxTrailLength = 420.0f;
	constexpr float TeleportDistance = 450.0f;
	constexpr float MinimumSpeed = 12.0f;

	float Noise(float Seed)
	{
		const float Value = FMath::Sin(Seed * 127.1f + 31.7f) * 43758.5453f;
		return Value - FMath::FloorToFloat(Value);
	}
}


void FFlickTrailMeshBuffers::Reset(int32 VertexCapacity, int32 IndexCapacity)
{
	Vertices.Reset(VertexCapacity); Normals.Reset(VertexCapacity);
	UVs.Reset(VertexCapacity); Colors.Reset(VertexCapacity); Indices.Reset(IndexCapacity);
}

void FFlickTrailMeshBuffers::Pair(const FVector& Center, const FVector& Side, float Width, FLinearColor Color, float U)
{
	Vertices.Append({Center - Side * Width, Center + Side * Width});
	Normals.Append({FVector::UpVector, FVector::UpVector});
	UVs.Append({FVector2D(U, 0), FVector2D(U, 1)});
	const FColor PackedColor = Color.ToFColor(false);
	Colors.Append({PackedColor, PackedColor});
}
void FFlickTrailMeshBuffers::Quad(const FVector& Center, const FVector& Right, const FVector& Up, float Size, float Height, FLinearColor Color)
{
	const int32 A = Vertices.Num();
	Vertices.Append({Center - Right * Size - Up * Height, Center + Right * Size - Up * Height,
		Center - Right * Size + Up * Height, Center + Right * Size + Up * Height});
	const FVector Normal = FVector::CrossProduct(Right, Up).GetSafeNormal();
	Normals.Append({Normal, Normal, Normal, Normal});
	UVs.Append({{0,1}, {1,1}, {0,0}, {1,0}});
	const FColor PackedColor = Color.ToFColor(false);
	for (int32 I = 0; I < 4; ++I) Colors.Add(PackedColor);
	Indices.Append({A, A+1, A+2, A+1, A+3, A+2});
}
void FFlickTrailMeshBuffers::Upload(UProceduralMeshComponent* Mesh, int32 Section) const
{
	if (Vertices.IsEmpty()) { Mesh->ClearMeshSection(Section); return; }
	const FProcMeshSection* Existing = Mesh->GetProcMeshSection(Section);
	if (Existing && Existing->ProcVertexBuffer.Num() == Vertices.Num() && Existing->ProcIndexBuffer.Num() == Indices.Num())
		Mesh->UpdateMeshSection(Section, Vertices, Normals, UVs, Colors, TArray<FProcMeshTangent>());
	else Mesh->CreateMeshSection(Section, Vertices, Indices, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
}

void AFlickPiece::UpdateCollectionTrail(const float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const bool bRecordedReplay = ReplayCosmeticTime >= 0.0f;
	const float Dt = bRecordedReplay
		? FMath::Max(0.0f, ReplayCosmeticTime - LastReplayCosmeticTime)
		: FMath::Max(0.0f, DeltaSeconds);
	LastReplayCosmeticTime = ReplayCosmeticTime;
	TrailClock += Dt;
	const FlickTrailStyle::FStyle& Style = FlickTrailStyle::Get(PuckTrail);
	if (!CosmeticRibbon)
	{
		UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cosmetics/Trails/M_PuckTrail_SoftV1.M_PuckTrail_SoftV1"));
		if (!Source) return; // Never fall back to an opaque strip on a missing shader.
		CosmeticRibbon = NewObject<UProceduralMeshComponent>(this);
		CosmeticRibbon->SetupAttachment(PieceMesh);
		CosmeticRibbon->SetAbsolute(true, true, true);
		CosmeticRibbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CosmeticRibbon->SetGenerateOverlapEvents(false);
		CosmeticRibbon->SetCastShadow(false);
		CosmeticRibbon->SetCanEverAffectNavigation(false);
		CosmeticRibbon->SetReceivesDecals(false);
		CosmeticRibbon->RegisterComponent();
		for (int32 Section = 0; Section < 2; ++Section)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Source, this);
			CosmeticRibbon->SetMaterial(Section, Material);
			RibbonMaterials.Add(Material);
		}
	}
	CosmeticRibbon->SetWorldTransform(FTransform::Identity);
	RibbonMaterials[0]->SetScalarParameterValue(TEXT("MaskShape"),
		PuckTrail == 2 || PuckTrail == 4 || PuckTrail == 5 || PuckTrail == 9 || PuckTrail == 12 ? 6 : 0);
	RibbonMaterials[1]->SetScalarParameterValue(TEXT("MaskShape"), Style.ParticleShape);
	for (UMaterialInstanceDynamic* Material : RibbonMaterials)
		// Arena exposure is deliberately low; preserve visible HDR colour without
		// changing global lighting or introducing expensive per-particle lights.
	{
		Material->SetScalarParameterValue(TEXT("GlowStrength"), Style.Glow);
		Material->SetScalarParameterValue(TEXT("EffectAge"), TrailClock);
	}
	if (TrailPointAges.Num() != TrailPoints.Num()) { TrailPoints.Reset(); TrailPointAges.Reset(); }
	for (float& Age : TrailPointAges) Age += Dt;
	const FVector Position = GetActorLocation() - FVector(0, 0, PieceThickness * 0.38f);
	if (LastTrailPosition.IsZero()) LastTrailPosition = Position;
	const float Distance = FVector::Dist2D(Position, LastTrailPosition);
	const bool bTeleported = Distance > TeleportDistance || Dt > Style.Lifetime;
	if (bTeleported)
	{
		TrailPoints.Reset(); TrailPointAges.Reset(); TrailSampleElapsed = 0;
		LastTrailPosition = Position; // Never connect two previews or respawn positions.
	}
	const bool bArriving = VisualRoot && VisualRoot->GetRelativeLocation().Z > 1.0f;
	const bool bMoving = !bTeleported && (!bEliminated || bRecordedReplay) && !IsHidden()
		&& !bArriving && Dt > SMALL_NUMBER && Distance / Dt > MinimumSpeed;
	if (bMoving)
	{
		// Interpolate at fixed intervals even at 30 FPS; do not emit once per frame.
		float SampleTime = SampleInterval - TrailSampleElapsed;
		// A brief stall is still continuous motion. Bound work to twelve samples,
		// retaining the newest interval so the wake reaches the current puck.
		const int32 Due = FMath::Max(0,FMath::FloorToInt((Dt-SampleTime)/SampleInterval)+1);
		SampleTime += FMath::Max(0,Due-12)*SampleInterval;
		for (int32 Samples = 0; SampleTime <= Dt && Samples < 12; ++Samples, SampleTime += SampleInterval)
		{
			TrailPoints.Insert(FMath::Lerp(LastTrailPosition, Position, SampleTime / Dt), 0);
			TrailPointAges.Insert(Dt - SampleTime, 0);
		}
		TrailSampleElapsed = FMath::Fmod(TrailSampleElapsed + Dt, SampleInterval);
	}
	else TrailSampleElapsed = 0;
	LastTrailPosition = Position;
	while (!TrailPoints.IsEmpty() && (TrailPoints.Num() > MaxSamples || TrailPointAges.Last() >= Style.Lifetime
		|| FVector::DistSquared2D(Position, TrailPoints.Last()) > FMath::Square(MaxTrailLength)))
	{
		TrailPoints.Pop(EAllowShrinking::No); TrailPointAges.Pop(EAllowShrinking::No);
	}
	CosmeticRibbon->SetVisibility(TrailPoints.Num() >= 2);
	if (TrailPoints.Num() < 2) return;
	if (bMoving && (!bPregamePreview || bCosmeticPreview))
		if (auto* Audio = LocalAudio()) Audio->Trail(this, PuckTrail, Distance / Dt, Style.Lifetime);
	FVector CameraRight = FVector::ForwardVector, CameraUp = FVector::RightVector;
	if (const APlayerController* Viewer = GetWorld()->GetFirstPlayerController())
		if (Viewer->PlayerCameraManager)
		{
			const FRotationMatrix Basis(Viewer->PlayerCameraManager->GetCameraRotation());
			CameraRight = Basis.GetUnitAxis(EAxis::Y); CameraUp = Basis.GetUnitAxis(EAxis::Z);
		}
	const int32 Count = TrailPoints.Num();
	auto& Ribbons = TrailRibbons;
	auto& Particles = TrailParticles;
	Ribbons.Reset(Count * Style.Lanes * 2, (Count - 1) * Style.Lanes * 6);
	Particles.Reset((Count - 1) * 4, (Count - 1) * 6);
	// Every lane shares the sampled path and camera-facing basis.
	struct FPathPoint
	{
		FVector Tangent, Side, RibbonSide;
		float Age, Life, Cap, Birth, RootLife, Fade, Drive, Surge;
	};
	const FVector CameraNormal = FVector::CrossProduct(CameraRight, CameraUp);
	TArray<FPathPoint, TInlineAllocator<MaxSamples>> Path;
	Path.SetNumUninitialized(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		auto& Point = Path[I];
		// Measure speed where this part of the wake was laid down. A hit or
		// a stop should never change the width of the whole trail at once.
		const int32 Front = FMath::Max(0,I-1), Back = FMath::Min(Count-1,I+1);
		const FVector Step = TrailPoints[Front] - TrailPoints[Back];
		const float Speed = Step.Size2D() / FMath::Max(.001f,TrailPointAges[Back]-TrailPointAges[Front]);
		Point.Drive = FMath::SmoothStep(30.f,570.f,Speed);
		const FVector Tangent = Step.GetSafeNormal2D();
		Point.Tangent = Tangent;
		Point.Side = FVector(-Tangent.Y, Tangent.X, 0);
		FVector FacingSide = FVector::CrossProduct(Tangent, CameraNormal).GetSafeNormal();
		if (FVector::DotProduct(FacingSide, Point.Side) < 0) FacingSide *= -1;
		Point.RibbonSide = (Point.Side*.55f + FacingSide*.45f).GetSafeNormal();
		Point.Age = TrailPointAges[I];
		Point.Life = FMath::Clamp(1 - Point.Age / Style.Lifetime, 0.0f, 1.0f);
		Point.Cap = FMath::Clamp((Count - 1 - I) / 4.0f, 0.0f, 1.0f);
		Point.Birth = TrailClock - Point.Age;
		Point.RootLife = FMath::Sqrt(Point.Life);
		Point.Fade = FMath::Pow(Point.Life, 1.1f) * (.5f+.5f*FMath::SmoothStep(12.f,180.f,Speed));
		// A highlight moves from the puck towards the dissipating tip.
		Point.Surge = FMath::Square(FMath::Square(.5f+.5f*FMath::Cos(17.f*Point.Age-8.f*TrailClock)));
	}
	for (int32 Lane = 0; Lane < Style.Lanes; ++Lane)
	{
		const int32 Start = Ribbons.Vertices.Num();
		for (int32 I = 0; I < Count; ++I)
		{
			const auto& Point = Path[I];
			const float Age = Point.Age, Life = Point.Life, Cap = Point.Cap, Birth = Point.Birth;
			// Prism uses all lanes for colour. Other styles reserve lane zero for the soft core.
			const float Strand = Lane - (Style.Lanes - (PuckTrail == 7 ? 1 : 0)) * .5f;
			float Width = Lane == 0 ? Style.Width : 1.25f;
			float Offset = Lane == 0 ? 0 : Strand * 6;
			float Opacity = Lane == 0 ? .24f : .8f;
			FLinearColor Color = Lane == 0 ? Style.Primary : FMath::Lerp(Style.Primary, Style.Secondary, Lane / float(Style.Lanes - 1));
			const float Drift = 1-Life;
			const float Wave = FMath::Sin(Birth * 14 + Lane * 2.1f - Age * 4);
			float Lift = Lane == 0 ? 0 : Drift*(3+3*Wave);
			switch (PuckTrail)
			{
			case 1: Offset *= 0.65f; if (Lane == 1) { Offset = 0; Width = 1.8f; Color = Style.Secondary; } break;
			case 2: case 4:
				Offset = Lane == 0 ? 0 : Strand * (3+8*Drift) + Wave * 9 * Drift;
				Lift = Drift * (PuckTrail==2 ? 19.f : 11.f) * (.74f+.54f*Wave);
				Width = Lane == 0 ? Style.Width : (Lane == 1 ? 4.2f : 6.2f) * (.8f + .33f * Wave);
				Color = FMath::Lerp(Style.Primary, Style.Secondary, Life*(.4f+.5f*Point.Surge));
				Opacity = Lane == 0 ? .14f : .45f; break;
			case 3: Offset = Lane == 0 ? 0 : Strand * 6 + Wave * 1.8f; break;
			case 5: case 12:
				Offset = Lane == 0 ? 0 : Strand * 4 + Wave * (PuckTrail == 12 ? 10 : 8);
				Lift = (1-Wave*Wave)*7 + (PuckTrail==12 ? 22 : 5)*Drift;
				Width = Lane == 0 ? Style.Width : (PuckTrail == 12 ? 5.0f : 2.8f);
				Opacity = Lane == 0 ? .12f : .32f; break;
			case 6:
				{
					const float Phase = TrailClock*10;
					const float Key = FMath::RoundToFloat(Birth / SampleInterval) + Lane * 113 + FMath::FloorToFloat(Phase)*31;
					const float Arc = FMath::Lerp(Noise(Key),Noise(Key+31),FMath::SmoothStep(.4f,1.f,FMath::Frac(Phase)));
					Offset = Lane == 0 ? 0 : Strand * 5 + (Arc-.5f)*18;
				}
				Width = Lane == 0 ? Style.Width : (Lane == 1 ? .85f : .5f); Opacity = Lane == 0 ? .1f : .85f; break;
			case 7: Color = FlickTrailStyle::Rainbow(Lane / 7.0f); Offset = Strand * (4+1.6f*Drift) + 3*Wave*Drift; Width = 3.0f; Opacity = .52f; break;
			case 8: Width = Lane == 0 ? Style.Width : .85f; Offset += Wave * 1.3f; break;
			case 9:
				Offset = Strand * 8 + Wave * 7; Lift = Drift*(12+8*Wave); Width = Lane == 0 ? Style.Width : 9;
				Color = FMath::Lerp(Style.Primary, Style.Secondary, .5f + Wave * .5f); Opacity = .16f; break;
			case 10: Width = Lane == 0 ? Style.Width : .75f; Offset = 0; Opacity = Lane == 0 ? .08f : .35f; break;
			case 11: Offset = Strand * 4 + Wave * 3; Width = Lane == 0 ? Style.Width : 2; Opacity = .17f; break;
			default: break;
			}
			Color = FMath::Lerp(Color,FLinearColor::White,Point.Surge*(Lane == 0 ? .04f : .16f));
			Color.A = FMath::Min(.95f,Opacity*(1.f+.42f*Point.Surge)) * Point.Fade * Cap;
			const float Spread = .72f+.4f*Point.Drive;
			const FVector Center = TrailPoints[I] + Point.Side * Offset * Point.RootLife * Spread
				+ FVector(0,0,3.5f + Lane*.25f + Lift);
			Ribbons.Pair(Center, Point.RibbonSide, Width * Point.RootLife * Cap * Spread * (1+.3f*Point.Surge), Color, Age / Style.Lifetime);
			if (I < Count - 1)
			{
				const int32 A = Start + I * 2;
				Ribbons.Indices.Append({A, A+1, A+2, A+1, A+3, A+2});
			}
		}
	}
	for (int32 I = 1; I < Count; ++I)
	{
		const float Age = TrailPointAges[I], Life = FMath::Clamp(1 - Age / Style.Lifetime, 0.0f, 1.0f);
		// Birth IDs remain stable as history shifts; no flickering random particles.
		const float Seed = FMath::RoundToFloat((TrailClock - Age) / SampleInterval);
		if (FMath::RoundToInt(Seed) % Style.ParticleStride != 0) continue;
		const float N = Noise(Seed), N2 = Noise(Seed + 67);
		const FVector Tangent = Path[I].Tangent, Side = Path[I].Side;
		float Size = FMath::Lerp(1.3f, 3.8f, N), Spread = 26, Rise = 14, Opacity = .8f;
		if (PuckTrail == 2) { Size = FMath::Lerp(2.5f, 5.5f, N); Rise = 20; Spread = 26; }
		if (PuckTrail == 4) { Size *= .7f; Rise = 27; Spread = 35; }
		if (PuckTrail == 3) { Size *= 1.2f; Rise = 10; Spread = 33; }
		if (PuckTrail == 9) { Size *= .9f; Rise = 12; Spread = 50; }
		if (PuckTrail == 10) { Size = FMath::Lerp(2.5f, 5.5f, N); Rise = 8; Spread = 33; }
		if (PuckTrail == 11) { Size = FMath::Lerp(5.f, 8.f, N); Rise = 24; Spread = 36; Opacity = .6f; }
		if (PuckTrail == 12) { Size = FMath::Lerp(7.f, 14.f, N); Rise = 28; Spread = 38; Opacity = .16f; }
		FLinearColor Color = PuckTrail == 7 ? FlickTrailStyle::Rainbow(N) : FMath::Lerp(Style.Primary, Style.Secondary, N2);
		Color.A = FMath::Min(0.95f, Opacity * 1.3f) * FMath::Pow(Life, 1.2f) * FMath::Clamp(Age / .06f, 0.0f, 1.0f);
		const float U = 1-Life;
		const bool bStreak = PuckTrail == 2 || PuckTrail == 4 || PuckTrail == 6 || PuckTrail == 8;
		const float Drift = 1-FMath::Square(Life);
		const float Wobble = FMath::Sin(9*U+N2*2*PI);
		const float SideSpeed = (N-.5f)*Spread*(.9f+.65f*Path[I].Drive);
		const float Kick = bStreak ? 12+28*N2 : 5.f;
		float Height = 4+U*Rise*(.65f+.55f*N2);
		if (bStreak || PuckTrail==3) Height += 4*U*Life*(6+9*N)-U*U*Rise*.5f;
		FVector Center = TrailPoints[I] + Side * ((N-.5f)*6+SideSpeed*Drift+U*Wobble*6)
			- Tangent*(Kick*Drift) + FVector(0,0,Height);
		if (PuckTrail == 10) Center = Center.GridSnap(3.f);
		const float Rotation = PuckTrail == 10 ? 0 : (N2-.5f) * 1.1f + Age * (PuckTrail == 11 ? .5f : 2.5f);
		FVector Right = CameraRight * FMath::Cos(Rotation) + CameraUp * FMath::Sin(Rotation);
		FVector Up = CameraUp * FMath::Cos(Rotation) - CameraRight * FMath::Sin(Rotation);
		if (bStreak)
		{
			const FVector Flight = (-Tangent*Kick+Side*SideSpeed)*2*Life
				+ FVector(0,0,Rise*(.65f+.55f*N2-U)+4*(1-2*U)*(6+9*N));
			Right = (CameraRight*FVector::DotProduct(Flight,CameraRight)
				+CameraUp*FVector::DotProduct(Flight,CameraUp)).GetSafeNormal();
			Up = FVector::CrossProduct(FVector::CrossProduct(CameraRight,CameraUp),Right).GetSafeNormal();
		}
		Size *= FMath::Sqrt(Life);
		Particles.Quad(Center, Right, Up, Size*(bStreak ? 1.5f+2.f*Life : 1.f), Size*(bStreak ? .4f : 1.f), Color);
	}
	Ribbons.Upload(CosmeticRibbon, 0);
	Particles.Upload(CosmeticRibbon, 1);
}
