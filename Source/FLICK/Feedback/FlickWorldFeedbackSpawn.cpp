#include "Feedback/FlickWorldFeedback.h"
#include "Feedback/FlickCosmeticGeometry.h"
#include "Core/FlickSpawnStyle.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Feedback/FlickWave.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	using ESpawnPattern = FlickSpawnStyle::EPattern;
	// Four batched layers: feathered rings, ribbons, shaped motes, crystal facets.
	// Positions are analytic functions of age, not frame-rate-dependent particles.
	struct FSpawnBatch
	{
		TArray<FVector> Vertices, Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		TArray<int32> Indices;
		void Vertex(const FVector& P, FVector2D UV, const FLinearColor& C)
		{
			Vertices.Add(P); Normals.Add(FVector::UpVector); UVs.Add(UV); Colors.Add(C.ToFColor(false));
		}
		void Pair(const FVector& P, const FVector& Side, float Width, const FLinearColor& C, float U)
		{
			Vertex(P - Side * Width, {U,0}, C); Vertex(P + Side * Width, {U,1}, C);
		}
		void Join(int32 Start, int32 Pairs)
		{
			for (int32 I = 0; I < Pairs - 1; ++I)
			{
				const int32 A = Start + I * 2;
				Indices.Append({A,A+1,A+2, A+1,A+3,A+2});
			}
		}
		void Quad(const FVector& P, const FVector& Right, const FVector& Up, float W, float H, const FLinearColor& C)
		{
			const int32 A = Vertices.Num();
			Vertex(P-Right*W-Up*H,{0,1},C); Vertex(P+Right*W-Up*H,{1,1},C);
			Vertex(P-Right*W+Up*H,{0,0},C); Vertex(P+Right*W+Up*H,{1,0},C);
			Indices.Append({A,A+1,A+2,A+1,A+3,A+2});
		}
		void Beam(const FVector& P, const FVector& Side, float W, float H, const FLinearColor& C)
		{
			const int32 Start = Vertices.Num();
			Pair(P-FVector(0,0,H),Side,W,C.CopyWithNewOpacity(0),0);
			Pair(P-FVector(0,0,H*.85f),Side,W,C,.075f);
			Pair(P+FVector(0,0,H*.65f),Side,W,C,.825f);
			Pair(P+FVector(0,0,H),Side,W,C.CopyWithNewOpacity(0),1);
			Join(Start,4);
		}
		void Ring(float R, float W, float Z, float Phase, const FLinearColor& C, float Span = 2*PI,
			const FVector& X = FVector::ForwardVector, const FVector& Y = FVector::RightVector)
		{
			const int32 A = Vertices.Num();
			for (int32 I = 0; I <= 64; ++I)
			{
				const float T = I/64.f, Angle = Phase + T*Span;
				const FVector D = X*FMath::Cos(Angle) + Y*FMath::Sin(Angle);
				Pair(D*R + FVector(0,0,Z), D, W, C, T);
			}
			Join(A,65);
		}
		void Crystal(const FVector& Base, float Angle, float Width, float Height, const FLinearColor& C)
		{
			const FVector Tip = Base + FVector(FMath::Cos(Angle)*Height*.18f,FMath::Sin(Angle)*Height*.18f,Height);
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 A = Vertices.Num();
				const float T = Angle + Side*PI/2;
				const FLinearColor Facet = (C * (Side % 2 ? .3f : 1.f)).CopyWithNewOpacity(C.A);
				Vertex(Base + FVector(FMath::Cos(T)*Width,FMath::Sin(T)*Width,Height*.25f),{.5f,.5f},Facet);
				Vertex(Base + FVector(FMath::Cos(T+PI/2)*Width,FMath::Sin(T+PI/2)*Width,Height*.25f),{.5f,.5f},Facet);
				Vertex(Tip,{.5f,.5f},Facet); Vertex(Base,{.5f,.5f},Facet);
				Indices.Append({A,A+1,A+2,A+1,A,A+3});
			}
		}
		void Upload(UProceduralMeshComponent& Mesh, int32 Section) const
		{
			if (Vertices.IsEmpty()) { Mesh.ClearMeshSection(Section); return; }
			const FProcMeshSection* Old = Mesh.GetProcMeshSection(Section);
			if (Old && Old->ProcVertexBuffer.Num() == Vertices.Num() && Old->ProcIndexBuffer.Num() == Indices.Num())
				Mesh.UpdateMeshSection(Section, Vertices, Normals, UVs, Colors, TArray<FProcMeshTangent>());
			else Mesh.CreateMeshSection(Section, Vertices, Indices, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		}
	};
	float SpawnSeed(float I)
	{
		return FMath::Frac(FMath::Abs(FMath::Sin(I*127.1f + 17.7f)*43758.5453f));
	}
	float Smooth(float A, float B, float T) { return FMath::SmoothStep(A,B,T); }
}

void AFlickWorldFeedback::InitializeSpawnEffect()
{
	// The old static cubes/sphere must never render underneath the new arrival.
	CoreFlash->SetVisibility(false);
	for (UStaticMeshComponent* Shard : Shards) Shard->SetVisibility(false);
	for (UProceduralMeshComponent* Ring : HaloRings) Ring->SetVisibility(false);
	const auto& Look = FlickSpawnStyle::Get(Style);
	Duration = Appearance.ArrivalDuration + Look.Afterglow;
	SetLifeSpan(Duration + .1f);
	if (SpawnGeometry) SpawnGeometry->SetVisibility(false);
	if (Style == 0 || GetNetMode() == NM_DedicatedServer) return;
	if (!SpawnGeometry)
	{
		UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Cosmetics/Spawns/M_PuckSpawn_SoftV1.M_PuckSpawn_SoftV1"));
		if (!Source) return; // An opaque fallback would obscure the puck.
		SpawnGeometry = NewObject<UProceduralMeshComponent>(this, TEXT("SpawnPresentation"));
		SpawnGeometry->SetupAttachment(SceneRoot);
		SpawnGeometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SpawnGeometry->SetGenerateOverlapEvents(false);
		SpawnGeometry->SetCastShadow(false);
		SpawnGeometry->SetCanEverAffectNavigation(false);
		SpawnGeometry->SetReceivesDecals(false);
		SpawnGeometry->RegisterComponent();
		for (int32 Section = 0; Section < 4; ++Section)
		{
			UMaterialInterface* Layer = Source;
			if (Section == 3 && Look.Pattern == ESpawnPattern::Ice)
				if (auto* Facet = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Cosmetics/Knockouts/M_PuckFacet.M_PuckFacet"))) Layer = Facet;
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Layer, this);
			SpawnMaterials.Add(Material); SpawnGeometry->SetMaterial(Section, Material);
		}
	}
	for (int32 Section = 0; Section < SpawnMaterials.Num(); ++Section)
	{
		// The spawn shader compensates exposure, so use restrained scene-linear energy.
		SpawnMaterials[Section]->SetScalarParameterValue(TEXT("GlowStrength"),Section == 3 && Look.Pattern == ESpawnPattern::Ice ? 1.35f
			: Look.Glow*.28f*(Section == 0 ? .72f : Section == 2 ? 1.15f : 1.f));
		SpawnMaterials[Section]->SetScalarParameterValue(TEXT("MaskShape"), Section == 2 ? Look.ParticleShape
			: Section == 3 ? (Look.Pattern == ESpawnPattern::Fire || Look.Pattern == ESpawnPattern::Spirit ? 7
				: Look.Pattern == ESpawnPattern::Galaxy ? 8
				: Look.Pattern == ESpawnPattern::Beam || Look.Pattern == ESpawnPattern::Pulse
					|| Look.Pattern == ESpawnPattern::Prism || Look.Pattern == ESpawnPattern::Gold ? 10 : 3)
			: Section == 1 && (Look.Pattern == ESpawnPattern::Fire || Look.Pattern == ESpawnPattern::Spirit) ? 6 : 0);
	}
	UpdateSpawnEffect();
}

void AFlickWorldFeedback::UpdateSpawnEffect()
{
	if (!SpawnGeometry || Style == 0 || GetNetMode() == NM_DedicatedServer) return;
	if (Age >= Duration) { SpawnGeometry->SetVisibility(false); SpawnGeometry->ClearAllMeshSections(); return; }
	const auto& Look = FlickSpawnStyle::Get(Style);
	const ESpawnPattern Pattern = Look.Pattern;
	const float Landing = FMath::Max(.1f, Appearance.ArrivalDuration);
	const float Progress = FMath::Clamp(Age/Landing,0.f,1.f);
	const float Fade = 1-Smooth(Landing,Duration,Age);
	const float Envelope = Smooth(0,.12f,Age)*Fade;
	const float Pulse = FMath::Exp(-FMath::Square((Age-Landing)/.13f));
	const float Strength = FMath::Lerp(.7f,1.f,FMath::Clamp(Appearance.Strength,0.f,1.f));
	const float R = Look.Radius, H = Look.Height;
	for (UMaterialInstanceDynamic* Material : SpawnMaterials)
		Material->SetScalarParameterValue(TEXT("EffectAge"),Age);
	const auto Color = [&](float T, float Opacity)
	{
		const FLinearColor C = Pattern == ESpawnPattern::Prism ? FlickSpawnStyle::Spectrum(T)
			: FMath::Lerp(Look.Primary,Look.Secondary,FMath::Clamp(T,0.f,1.f));
		return C.CopyWithNewOpacity(FMath::Clamp(Opacity*Envelope*Strength,0.f,1.f));
	};
	FVector Right = FVector::RightVector, Up = FVector::UpVector;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation());
			Right = GetActorTransform().InverseTransformVectorNoScale(View.GetUnitAxis(EAxis::Y));
			Up = GetActorTransform().InverseTransformVectorNoScale(View.GetUnitAxis(EAxis::Z));
		}
	}
	FSpawnBatch Rings, Ribbons, Motes, Facets;
	// Gather into the landing, then send a thin wave back out across the floor.
	using FlickWave::EField;
	const float Gather = Smooth(.04f,1.f,Progress);
	const float Release = FMath::Clamp((Age-Landing)/Look.Afterglow,0.f,1.f);
	const float Recoil = 1-FMath::Square(1-Release);
	const float Travel = Age < Landing ? 1.f - Gather : Recoil;
	const bool bSpiral = Pattern == ESpawnPattern::Portal || Pattern == ESpawnPattern::Galaxy ||
		Pattern == ESpawnPattern::Spirit;
	SpawnMaterials[0]->SetScalarParameterValue(TEXT("MaskShape"), -Travel);
	FlickWave::Append(Rings, Pattern == ESpawnPattern::Fire ? EField::Plasma :
		bSpiral ? EField::Spiral : EField::Pressure, R*1.52f, Color(.24f+.5f*Pulse,.44f+.25f*Pulse));
	// Ground seals stay outside the puck footprint. No oversized white core flash.
	const float Seal = R*(1.22f-.29f*Gather+.12f*Recoil);
	Rings.Ring(Seal,9.f,1.2f,0,Color(.2f,.12f));
	Rings.Ring(Seal,2.5f,1,Age*.65f,Color(.15f,.6f));
	Rings.Ring(Seal+12,1.8f,1.5f,-3*Gather-Recoil,Color(.8f,.42f),PI*1.65f);
	Rings.Ring(Seal+Recoil*46,5.5f-3*Recoil,2,0,Color(.5f,.85f*(Pulse+Recoil*(1-Release))));
	for (int32 I = 0; I < 12; ++I)
	{
		const float A = I*PI/6 + Gather*1.55f+Recoil*.3f;
		const FVector D(FMath::Cos(A),FMath::Sin(A),0);
		Rings.Quad(D*(Seal+8+Recoil*26)+FVector(0,0,2),D,FVector(-D.Y,D.X,0),3.5f+6*Pulse,1.f,Color(I/12.f,.35f+.5f*Pulse));
	}
	// Short, staggered arcs make a machined assembly seal rather than three
	// identical neon hoops. Their landing release follows the real arrival time.
	for (int32 I = 0; I < 16; ++I)
	{
		const float A = I*PI/8 - Gather*1.4f-Recoil*.7f;
		const float Radius = Seal*.86f + Pulse*5;
		const FVector D(FMath::Cos(A),FMath::Sin(A),0), Tangent(-D.Y,D.X,0);
		Rings.Quad(D*Radius+FVector(0,0,2),Tangent,D,3.4f,.6f,Color(I/16.f,.28f+.4f*Pulse));
	}
	const bool bBeam = Pattern == ESpawnPattern::Pulse || Pattern == ESpawnPattern::Beam || Pattern == ESpawnPattern::Prism || Pattern == ESpawnPattern::Gold;
	if (bBeam)
	{
		const float Curtain = (1-Smooth(.72f,1.f,Progress))*.16f;
		if (Pattern == ESpawnPattern::Prism)
		{
			for (int32 Band = 0; Band < 7; ++Band)
				Facets.Quad(Right*((Band-3)*R*.22f)+FVector(0,0,H*.5f+3),Right,FVector::UpVector,
					R*.19f,H*.48f,Color(Band/7.f,Curtain));
		}
		else Facets.Quad(FVector(0,0,H*.5f+3),Right,FVector::UpVector,
			R*.95f,H*.48f,Color(.2f,Curtain));
		const int32 Shafts = Pattern == ESpawnPattern::Prism ? 7 : Pattern == ESpawnPattern::Beam ? 10 : 6;
		for (int32 I = 0; I < Shafts; ++I)
		{
			const float A = I*2*PI/Shafts + Gather*(Pattern==ESpawnPattern::Gold ? 2.8f : .65f);
			const float Span = H*(1-.82f*Smooth(.28f+.24f*SpawnSeed(I),1.f,Progress));
			const float Width = R*(.95f-.33f*Gather);
			const FVector P(FMath::Cos(A)*Width,FMath::Sin(A)*Width,Span*.5f+2);
			Ribbons.Beam(P,Right,Pattern == ESpawnPattern::Prism ? 7 : 3,Span*.5f,
				Color(I/float(Shafts),(.18f+.10f*FMath::Sin(Age*4+I))*(1-Smooth(.7f,1.f,Progress))));
			Ribbons.Beam(P,Right,.6f,Span*.5f,Color(I/float(Shafts),.48f*(1-Smooth(.85f,1.f,Progress))));
		}
		for (int32 I = 0; I < 3; ++I)
			Rings.Ring(R*(.8f+I*.07f),1.6f,(1-Progress)*H*(.35f+I*.25f)+4,Age*.5f,
				Color(I/3.f,.65f*(1-Smooth(.85f,1.f,Progress))));
	}
	if (Pattern == ESpawnPattern::Portal)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			// Paired arcs close in sequence, flatten at contact and unwind along the floor.
			const float Fold = Smooth(.11f*I, .78f+.11f*I,Progress);
			const float Z = (1-Fold)*(46+I*32)+4+I*2;
			const float A = I*PI/3 + (I%2 ? -1.f : 1.f)*(4*Gather+2*Recoil);
			const float Radius = R*(.68f+.16f*I+.24f*FMath::Sin(Fold*PI)+.37f*Recoil);
			const FVector Y(0,1,.28f*(1-Fold));
			for (int32 Half=0; Half<2; ++Half)
				Rings.Ring(Radius,3.8f-I*.45f,Z,A+Half*PI,Color(I/2.f,.86f),PI*(.73f+.22f*Fold),FVector::ForwardVector,Y);
		}
	}
	if (Pattern == ESpawnPattern::Fire || Pattern == ESpawnPattern::Spirit || Pattern == ESpawnPattern::Sparks)
	{
		const int32 Strands = Pattern == ESpawnPattern::Sparks ? 2 : 4;
		for (int32 Strand = 0; Strand < Strands; ++Strand)
		{
			const int32 Start = Ribbons.Vertices.Num();
			for (int32 I = 0; I <= 40; ++I)
			{
				const float T = I/40.f, A = Strand*2*PI/Strands + T*7 - Gather*5.f-Recoil*2;
				const float Radius = R*(.75f-.5f*T)*(1+.1f*FMath::Sin(T*21+Age*4));
				const FVector D(FMath::Cos(A),FMath::Sin(A),0);
				const FVector P = D*Radius + FVector(0,0,3+T*H*(1-.66f*Gather+.26f*Pulse));
				const float Opacity = FMath::Sin(T*PI)*.48f*(1-Smooth(.7f,1,Progress)*.7f);
				Ribbons.Pair(P,D,Pattern == ESpawnPattern::Sparks ? 1.1f : (12-8*T),Color(T,Opacity),T);
			}
			Ribbons.Join(Start,41);
		}
		if (Pattern != ESpawnPattern::Sparks)
		{
			// Broad, tapered turbulent tongues beneath the finer twisting ribbons.
			// Camera-facing cards are depth-tested against the puck, not drawn over it.
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = I*2.39996f + Age*.4f;
				const float Height = H*(.35f+.5f*SpawnSeed(I+9))*(.84f+.16f*FMath::Sin(I*3+Age*9))*(1-.55f*Gather+.42f*Pulse);
				const float Radius = R*(.45f+.4f*SpawnSeed(I+3));
				Facets.Quad(FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,Height*.5f+3),
					Right,FVector::UpVector,10+SpawnSeed(I)*9,Height*.5f,
					Color(Pattern == ESpawnPattern::Fire ? .2f+SpawnSeed(I)*.3f : SpawnSeed(I),
						.72f*(1-Smooth(.9f,1.f,Progress)*.6f)));
			}
		}
	}
	if (Pattern == ESpawnPattern::Ice)
	{
		for (int32 I = 0; I < 10; ++I)
		{
			const float A = I*2*PI/10, Scale = Smooth(.24f*SpawnSeed(I+2),.56f,Progress)*(1-Smooth(.08f+.24f*SpawnSeed(I+7),1.f,Release));
			Facets.Crystal(FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,2),A,7*Scale,
				H*(.35f+.6f*SpawnSeed(I))*Scale,Color(SpawnSeed(I+11),.65f));
			const FVector Base(FMath::Cos(A)*R,FMath::Sin(A)*R,2);
			const FVector Tip = Base+FVector(FMath::Cos(A),FMath::Sin(A),5)*H*(.07f+.12f*SpawnSeed(I))*Scale;
			const int32 Start = Ribbons.Vertices.Num();
			Ribbons.Pair(Base,Right,.45f,Color(.8f,0),0);
			Ribbons.Pair(FMath::Lerp(Base,Tip,.4f),Right,.65f,Color(.85f,.75f),.4f);
			Ribbons.Pair(Tip,Right,.4f,Color(1.f,0),1);
			Ribbons.Join(Start,3);
		}
	}
	if (Pattern == ESpawnPattern::Lightning)
	{
		const float Flicker = .55f+.45f*FMath::Square(FMath::Sin(Age*16));
		for (int32 Bolt = 0; Bolt < 5; ++Bolt)
		{
			const int32 Start = Ribbons.Vertices.Num();
			const float A = Bolt*2*PI/5 + .25f*FMath::Sin(Age*5);
			const FVector D(FMath::Cos(A),FMath::Sin(A),0), Side(-D.Y,D.X,0);
			TArray<FVector> Branches;
			for (int32 I = 0; I <= 18; ++I)
			{
				const float T = I/18.f;
				const float Jitter = FMath::Sin(I*39+Bolt*11+Age*12)*12*FMath::Sin(T*PI);
				const FVector P = D*(R*(1-T)) + Side*Jitter + FVector(0,0,3+T*H);
				Ribbons.Pair(P,Right,1.1f,Color(Bolt/5.f,Flicker*.75f*(1-Smooth(.93f,1.f,Progress))),T);
				if (I == 6 || I == 12)
					Branches.Add(P + Side*10);
			}
			Ribbons.Join(Start,19);
			for (const FVector& Branch : Branches)
				Ribbons.Quad(Branch,Side,Up,12,.7f,Color(.5f,Flicker*.55f));
		}
	}
	if (Pattern == ESpawnPattern::Galaxy)
	{
		for (int32 Cloud = 0; Cloud < 4; ++Cloud)
		{
			const float A = Cloud*PI*.5f+Age*.4f;
			Facets.Quad(FVector(FMath::Cos(A)*R*.25f,FMath::Sin(A)*R*.25f,H*.65f*(1-.78f*Gather)),Right,Up,
				R*.78f,R*.48f,Color(Cloud*.15f,.22f*(1-Smooth(.8f,1.f,Progress))));
		}
		Motes.Quad(FVector(0,0,H*.65f*(1-.78f*Gather)),Right,Up,11,11,Color(.4f,.85f));
		const FVector X(1,0,0), Y(0,.75f+.25f*Gather,.66f*(1-Gather));
		for (int32 Arm = 0; Arm < 3; ++Arm)
		{
			const int32 Start = Ribbons.Vertices.Num();
			for (int32 I = 0; I <= 48; ++I)
			{
				const float T = I/48.f, A = Arm*2*PI/3+T*7+Gather*3.5f+Recoil;
				const FVector D = X*FMath::Cos(A)+Y*FMath::Sin(A);
				Ribbons.Pair(D*(8+T*R*(1-.4f*Gather+.6f*Recoil)) + FVector(0,0,H*.65f*(1-.78f*Gather)),D,3+8*T,
					Color(T,.5f*FMath::Sin(T*PI)*(1-Smooth(.8f,1,Progress))),T);
			}
			Ribbons.Join(Start,49);
		}
	}
	// Motifs are not generic cubes: masks provide diamonds, hearts, stars or voxels.
	for (int32 I = 0; I < Look.Particles; ++I)
	{
		const float S = SpawnSeed(I+4), T = SpawnSeed(I+17);
		const float Approach = Smooth(.35f*T,1.f,Progress);
		const float Out = Smooth(.12f*S,.68f+.32f*T,Release);
		const bool bFloat = Pattern == ESpawnPattern::Hearts || Pattern == ESpawnPattern::Spirit;
		const float Spin = bSpiral ? 4.7f : bFloat ? 1.6f : .8f;
		const float A = I*2.39996f + Spin*(Approach + .28f*Out)*(bSpiral && I%2 ? -1.f : 1.f);
		float Radius = R*(.69f+.18f*S + (1-Approach)*(.58f+.4f*T) + Out*(.4f+.56f*S));
		float Z = 11 + H*((1-Approach)*(.36f+.55f*S) + Out*(1-Out)*(.5f+T));
		if (bFloat) Z = 12 + H*(.2f+.58f*S)*Approach + Out*35;
		if (Pattern == ESpawnPattern::Pixel)
		{
			Radius = FMath::GridSnap(Radius,5.f);
			Z = FMath::GridSnap(Z,6.f);
		}
		const float Opacity = (.46f+.49f*S)*Smooth(0,.15f,Approach)*(1-Out);
		const float Size = Pattern == ESpawnPattern::Hearts ? 5+S*4 : Pattern == ESpawnPattern::Pixel ? 2+S*4 : 1.5f+S*2;
		Motes.Quad(FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,Z),Right,Up,Size,Size,
			Color(I/float(Look.Particles),Opacity));
		if ((Pattern == ESpawnPattern::Sparks || Pattern == ESpawnPattern::Gold
			|| Pattern == ESpawnPattern::Fire || Pattern == ESpawnPattern::Lightning) && I%2 == 0)
		{
			const FVector Head(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,Z);
			const FVector Tail = FVector(FMath::Cos(A),FMath::Sin(A),.65f)*(7+S*13)*(2*Smooth(.85f,1.f,Progress)-1);
			const FVector StreakSide = FlickCosmeticGeometry::FacingSide(Tail,Right,Up);
			const int32 Start = Ribbons.Vertices.Num();
			Ribbons.Pair(Head-Tail,StreakSide,.35f,Color(.1f,0),0);
			Ribbons.Pair(Head-Tail*.3f,StreakSide,.65f,Color(.35f,Opacity*.6f),.7f);
			Ribbons.Pair(Head,StreakSide,.45f,Color(.85f,Opacity),1);
			Ribbons.Join(Start,3);
		}
	}
	Rings.Upload(*SpawnGeometry,0); Ribbons.Upload(*SpawnGeometry,1);
	Motes.Upload(*SpawnGeometry,2); Facets.Upload(*SpawnGeometry,3);
	SpawnGeometry->SetVisibility(true);
}
