#include "MercatorYard.h"

#include "Factory.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CanvasItem.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "StaticMeshAttributes.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercatorYard, Log, All);

namespace
{
	/** Colour, and in A how strongly it shines by itself. */
	FLinearColor Look(const FCatalogue& Catalogue, const FAssembly& A, const FPart& P, int32 Number)
	{
		if (P.Good != INDEX_NONE)
			return Catalogue.Goods[P.Good].Color.CopyWithNewOpacity(0);
		if (P.Makes != INDEX_NONE)  // a factory has a little of the colour of its product
			return FMath::Lerp(Catalogue.Types[P.Type].Color, Catalogue.Goods[P.Makes].Color, 0.6f).CopyWithNewOpacity(0);
		const FComponentType& T = Catalogue.Types[P.Type];
		if (T.Id == TEXT("flood_light"))
			return FLinearColor(1.0f, 0.9f, 0.75f, 12.0f);
		if (T.Id == TEXT("position_lamp"))  // like ships at sea: right is green, left is red
			return A.bStation ? FLinearColor(1, 1, 1, 8) : P.At.Y > 0 ? FLinearColor(0.05f, 1.0f, 0.2f, 12.0f) : FLinearColor(1.0f, 0.04f, 0.02f, 12.0f);
		return T.Color.CopyWithNewOpacity(0);
	}

	const FLinearColor LineColors[] = {FLinearColor(1.0f, 0.75f, 0.05f), FLinearColor(0.03f, 0.25f, 1.0f), FLinearColor(0.35f, 0.95f, 0.75f), FLinearColor(1.0f, 0.28f, 0.02f), FLinearColor(0.7f, 0.3f, 1.0f), FLinearColor(0.1f, 0.8f, 1.0f)};
	static_assert(UE_ARRAY_COUNT(LineColors) == MercatorLines::Num);

	/** One line: bright where it comes from, darker where it runs and where it is used. Red has to have it and does not. */
	FLinearColor LineLook(const FComponentType& T, uint8 Served, uint8 Waiting, int32 Line)
	{
		const uint8 Bit = 1 << Line;
		if ((T.Needs | T.Gives) & ~Served & ~Waiting & Bit)
			return FLinearColor(1, 0, 0, 6);
		if (T.Gives & Bit)
			return LineColors[Line].CopyWithNewOpacity(3.0f);
		if (T.Needs & Bit)
			return LineColors[Line].CopyWithNewOpacity(0.45f);
		if (T.Leads & Served & Bit)
			return (LineColors[Line] * 0.3f).CopyWithNewOpacity(0.4f);
		return FLinearColor(0.02f, 0.02f, 0.025f, 0);
	}

	/** Metres between two blocks. */
	constexpr double Gap = 0.22;

	/** Below: how much farther it goes down, in units, to close the lattice below the lowest floor too.
	 *  The block of a ring connector: a box that is wider at the floor than at the ceiling. Its middle is the one of FAssembly::Place. */
	UStaticMesh* Wedge(const FAssemblyFrame& Ring, const FPart& P, double Below)
	{
		const FVector2D Top = Ring.Edge(P.At.Z), Bottom = Ring.Edge(P.At.Z + P.Size.Z + Below);
		const double Down = Below / 2 * AMercatorBlocks::Unit;
		const double Unit = AMercatorBlocks::Unit, Less = 14, Half = (Bottom.Y - Top.Y) / 2 * Unit - Less, X = P.Size.X / 2.0 * Unit - Less;  // only a little deeper than the rooms, so the ring is one body
		const double Wide[] = {Top.X * Unit, Bottom.X * Unit};
		FMeshDescription Mesh;
		FStaticMeshAttributes Attributes(Mesh);
		Attributes.Register();
		const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Block");
		FVertexID Corner[8];
		for (int32 I = 0; I < 8; ++I)
		{
			Corner[I] = Mesh.CreateVertex();
			Attributes.GetVertexPositions()[Corner[I]] = FVector3f(I & 1 ? X : -X, Down + (I & 2 ? Half : -Half), (I & 4 ? 1 : -1) * Wide[I >> 1 & 1]);
		}
		const int32 Sides[6][4] = {{0, 2, 6, 4}, {1, 5, 7, 3}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 6, 7, 5}};
		for (const int32 (&Side)[4] : Sides)
		{
			FVector3f At[4];
			for (int32 K = 0; K < 4; ++K)
				At[K] = Attributes.GetVertexPositions()[Corner[Side[K]]];
			FVector3f Normal = FVector3f::CrossProduct(At[1] - At[0], At[2] - At[0]).GetSafeNormal();
			const bool bInside = FVector3f::DotProduct(Normal, At[0] + At[2] - FVector3f(0, 2 * Down, 0)) < 0;
			if (bInside)
				Normal = -Normal;
			TArray<FVertexInstanceID> Ring4;
			for (int32 K = 0; K < 4; ++K)
			{
				// the engine wants the corners clockwise, seen from outside
				const FVertexInstanceID V = Mesh.CreateVertexInstance(Corner[Side[bInside ? K : 3 - K]]);
				Attributes.GetVertexInstanceNormals()[V] = Normal;
				Attributes.GetVertexInstanceTangents()[V] = (At[1] - At[0]).GetSafeNormal();
				Attributes.GetVertexInstanceBinormalSigns()[V] = 1;
				Attributes.GetVertexInstanceColors()[V] = FVector4f(1, 0, 0.5f, 1);  // open, no edge, see Tools/make_station.py
				Ring4.Add(V);
			}
			Mesh.CreatePolygon(Group, Ring4);
		}
		UStaticMesh* Result = NewObject<UStaticMesh>();
		Result->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Block"), TEXT("Block")));
		UStaticMesh::FBuildMeshDescriptionsParams How;
		How.bFastBuild = true;
		How.bAllowCpuAccess = false;
		Result->BuildFromMeshDescriptions({&Mesh}, How);
		return Result;
	}

	UMaterialInterface* ShellMaterial() { return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_component_shell")); }

	/** The shape of a component, or nothing. */
	UStaticMesh* Shape(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Models/%s/%s/StaticMeshes/%s"), *Name, *Name, *Name);
		return FPackageName::DoesPackageExist(Path) ? LoadObject<UStaticMesh>(nullptr, *Path) : nullptr;
	}

	/** First the shapes, then the details: labels on the beams wait until all shapes are decided. */
	constexpr bool bLabels = false;

	UMaterialInterface* BlockMaterial() { return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Block")); }
}

AMercatorBlocks::AMercatorBlocks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

void AMercatorBlocks::Build(const FCatalogue& Catalogue, const FAssembly& What)
{
	Assembly = What;
	Bounds = Assembly.Bounds();
	Served = Assembly.Served(Catalogue);
	Angles.SetNumZeroed(Assembly.Frames.Num());
	Where.SetNum(Assembly.Parts.Num());
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	const int32 Connector = Catalogue.Find(TEXT("ring_connector")), Beam = Catalogue.Find(TEXT("beam"));
	// labels and small things follow the direction of a beam and sit only where nothing is attached
	UStaticMesh* Labels[] = {Shape(TEXT("beam_detail_water")), Shape(TEXT("beam_detail_gas")), Shape(TEXT("beam_detail_power"))};
	// every component has a shape, and some have a part that shines or has the colour of its goods
	TArray<UStaticMesh*> Shapes, Lights;
	for (const FComponentType& T : Catalogue.Types)
	{
		// the coloured part of a container is a mesh of its own too
		Shapes.Add(!(T.Look.IsEmpty() || T.Look == TEXT("bridge")) ? nullptr : Shape(TEXT("base_") + T.Id));
		Lights.Add(Shape(TEXT("base_") + T.Id + TEXT("_light")));
	}
	const int32 Lamp = Catalogue.Find(TEXT("position_lamp"));
	const FLinearColor Hues[] = {FLinearColor(1.0f, 0.02f, 0.01f), FLinearColor(0.02f, 1.0f, 0.12f), FLinearColor(1.0f, 0.95f, 0.85f)};
	TArray<FTransform> Blinking[3];
	UStaticMesh* const LampHead = Shape(TEXT("base_flood_light_head"));
	UStaticMesh* const Dome = Shape(TEXT("base_bridge_glass"));
	const TArray<FAssembly::FStand> Stands = Assembly.Stands(Catalogue);
	const TArray<int32> Runs = Assembly.Runs(Catalogue);
	for (int32 F = 0; F < Assembly.Frames.Num(); ++F)
	{
		USceneComponent* Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(RootComponent);
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->SetRelativeLocation(FVector(Assembly.Frames[F].X * Unit, 0, 0));
		Pivot->RegisterComponent();
		AddInstanceComponent(Pivot);
		Pivots.Add(Pivot);
	}

	// one group of instances for every shape in every frame
	struct FGroup { TArray<FTransform> Places; TArray<FLinearColor> Colors; };
	TArray<FGroup> Groups;
	TMap<FIntPoint, int32> Known;
	TArray<int32> InFrame;
	InFrame.SetNumZeroed(Assembly.Frames.Num());
	using FKey = TPair<int32, UStaticMesh*>;  // frame and shape
	TMap<FKey, TArray<FTransform>> Lying;
	TMap<FKey, FGroup> Shining;
	for (int32 I = 0; I < Assembly.Parts.Num(); ++I)
	{
		const FPart& P = Assembly.Parts[I];
		const bool bWedge = P.Type == Connector;
		UStaticMesh* const Mesh = Shapes[P.Type];
		UStaticMesh* const Light = Lights[P.Type];
		const bool bModel = Mesh || Light || !Catalogue.Types[P.Type].Look.IsEmpty();
		int32& Group = Known.FindOrAdd(FIntPoint(P.Frame, bWedge ? 10 + P.At.Z : bModel ? 2 : 0), INDEX_NONE);
		if (Group == INDEX_NONE)
		{
			UInstancedStaticMeshComponent* C = NewObject<UMercatorCopies>(this);
			C->SetupAttachment(Pivots[P.Frame]);
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(bWedge ? Wedge(Assembly.Frames[P.Frame], P, P.At.Z / MercatorGrid::Cell == FFactory::RingFloors - 1 ? 1 : 0) : Cube);
			C->SetMaterial(0, bWedge ? ShellMaterial() : BlockMaterial());
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->bAffectDistanceFieldLighting = P.Frame == 0;
			C->SetNumCustomDataFloats(4);
			C->RegisterComponent();
			AddInstanceComponent(C);
			Group = Drawn.Add(C);
			if (bWedge)
				Wedges.Add(C);
			if (bModel)
			{
				C->SetVisibility(false);
				Hidden.Add(C);
			}
			Groups.AddDefaulted();
		}
		FTransform T = Assembly.Place(P);
		T.SetLocation(T.GetLocation() * Unit);
		if (bModel)
		{
			// what is the same from all sides is not turned
			const bool bTurn = P.Good == INDEX_NONE;
			// in a room people stand upright, everything else stands on what holds it
			const bool bBridge = Catalogue.Types[P.Type].Look == TEXT("bridge");
			FTransform At = bBridge ? Assembly.Upright(P, Stands[I]) : bTurn ? Assembly.Place(P, Stands[I]) : FTransform::Identity;
			At.SetLocation(T.GetLocation());
			if (Mesh)
				Lying.FindOrAdd({P.Frame, Mesh}).Add(At);
			if (bBridge)
			{
				// one real room behind real glass, so it needs a real lamp
				if (Dome)
					Lying.FindOrAdd({P.Frame, Dome}).Add(At);
				UPointLightComponent* L = NewObject<UPointLightComponent>(this);
				L->SetupAttachment(Pivots[P.Frame]);
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas);
				L->SetIntensity(14.0f);
				L->SetAttenuationRadius(700.0f);
				L->SetSourceRadius(30.0f);
				L->SetLightColor(FLinearColor(1.0f, 0.85f, 0.68f));
				L->SetRelativeLocation(At.TransformPositionNoScale(FVector(-60, 0, 35)));
				L->RegisterComponent();
				AddInstanceComponent(L);
			}
			if (P.Type == Lamp && Light)
			{
				// as on every ship and aircraft: green is right, red is left, white in the middle
				const int32 Hue = FMath::Abs(P.At.Y) < 3 ? 2 : P.At.Y > 0 ? 1 : 0;
				Blinking[Hue].Add(At);
				UPointLightComponent* L = NewObject<UPointLightComponent>(this);
				L->SetupAttachment(Pivots[P.Frame]);
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas);
				L->SetIntensity(14.0f);
				L->SetAttenuationRadius(1500.0f);
				L->SetLightColor(Hues[Hue]);
				L->SetCastShadows(false);
				L->SetRelativeLocation(At.TransformPositionNoScale(FVector(0, 0, 60)));
				L->RegisterComponent();
				AddInstanceComponent(L);
				Flashes.Add(L);
			}
			else if (Light)
			{
				FGroup& G = Shining.FindOrAdd({P.Frame, Light});
				G.Places.Add(At);
				G.Colors.Add(Look(Catalogue, Assembly, P, InFrame[P.Frame] + 1));
			}
		}
		if (bLabels && P.Type == Beam && Labels[0] && Labels[1] && Labels[2])
		{
			FVector Run = FVector::ZeroVector;
			Run[Runs[I]] = 1;
			for (int32 Side = 0; Side < 6; ++Side)
			{
				const int32 Axis = Side / 2, Way = Side % 2 ? 1 : -1;
				const uint32 Chance = HashCombineFast(GetTypeHash(P.At), Side);
				if (Axis == Runs[I] || Chance % 4 || !Assembly.IsFree(I, Axis, Way))
					continue;
				FVector Out = FVector::ZeroVector;
				Out[Axis] = Way;
				// letters stand upright on the sides, and on top they can be read from where the camera starts
				const FVector Up = FVector::CrossProduct(Run, Out);
				const bool bTurned = Up.Z < -0.5 || (FMath::Abs(Up.Z) < 0.5 && Up.Y - Up.X < -0.5);
				Lying.FindOrAdd({P.Frame, Labels[Chance / 4 % 3]}).Add(FTransform(FRotationMatrix::MakeFromZX(Out, bTurned ? -Run : Run).ToQuat(), T.GetLocation()));
			}
		}
		// a small gap shows where one block ends; the cube of the engine is 1 m
		T.SetScale3D(bWedge ? FVector::OneVector : T.GetScale3D() * MercatorGrid::Metres - FVector(Gap));
		Where[I] = FIntPoint(Group, Groups[Group].Places.Add(T));
		Groups[Group].Colors.Add(Look(Catalogue, Assembly, P, ++InFrame[P.Frame]));
		if (Catalogue.Types[P.Type].Id == TEXT("flood_light"))
		{
			// it stands on a mast, and its head is turned to what it has to light
			const FVector Aim = P.Aim.GetSafeNormal();
			const FVector Head = T.GetLocation() + Assembly.Place(P, Stands[I]).GetRotation().GetUpVector() * 155.0;
			if (LampHead)
				Lying.FindOrAdd({P.Frame, LampHead}).Add(FTransform(FRotationMatrix::MakeFromZ(Aim).ToQuat(), Head));
			const bool bPier = FMath::Abs(P.At.Y) > 8;
			USpotLightComponent* L = NewObject<USpotLightComponent>(this);
			L->SetupAttachment(RootComponent);
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(bPier ? 3000.0f : P.At.Z < 0 ? 900.0f : 450.0f);
			L->SetAttenuationRadius(bPier ? 9000.0f : 6000.0f);
			L->SetInnerConeAngle(30.0f);
			L->SetOuterConeAngle(62.0f);
			L->SetLightColor(FLinearColor(1.0f, 0.88f, 0.7f));
			L->SetCastShadows(true);  // cheap with MegaLights, see Tools/build_yard.py
			L->SetRelativeLocationAndRotation(Head + Aim * 60.0, Aim.Rotation());
			L->RegisterComponent();
			AddInstanceComponent(L);
		}
	}
	// beams, passages and rooms are put together from pieces that fit to their neighbours
	TMap<FString, UStaticMesh*> Found;
	for (const FAssembly::FPiece& Piece : Assembly.Pieces(Catalogue))
	{
		UStaticMesh*& Mesh = Found.FindOrAdd(Piece.Shape);
		if (!Mesh)
			Mesh = Shape(TEXT("piece_") + Piece.Shape);
		if (ensureMsgf(Mesh, TEXT("no shape for the piece %s"), *Piece.Shape))
			Lying.FindOrAdd({Assembly.Parts[Piece.Part].Frame, Mesh}).Add(FTransform(Piece.At.GetRotation(), Piece.At.GetLocation() * Unit));
	}
	int32 Copies = 0;
	for (const TPair<FKey, TArray<FTransform>>& L : Lying)
		Copies += L.Value.Num();
	UE_LOG(LogMercatorYard, Display, TEXT("%s: %d parts are drawn as %d copies of %d shapes"), *Assembly.Name, Assembly.Parts.Num(), Copies, Lying.Num());
	for (int32 G = 0; G < Groups.Num(); ++G)
	{
		Drawn[G]->AddInstances(Groups[G].Places, false);
		for (int32 I = 0; I < Groups[G].Colors.Num(); ++I)
			Drawn[G]->SetCustomData(I, MakeArrayView(&Groups[G].Colors[I].R, 4), false);
		Drawn[G]->MarkRenderStateDirty();
	}
	auto Model = [&](const FKey& Key)
	{
		UInstancedStaticMeshComponent* C = NewObject<UMercatorCopies>(this);
		C->SetupAttachment(Pivots[Key.Key]);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Key.Value);
		// indirect light: for a ring that turns the engine needs 8 ms to update it, and in empty space nobody sees a difference
		C->bAffectDistanceFieldLighting = Key.Key == 0;
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Key.Value->GetName().StartsWith(TEXT("piece_grow_")))
			C->SetCastShadow(false);  // the sun shines through glass, and the shadows of a thousand beds of plants cost too much
		Models.Add(C);
		return C;
	};
	for (const TPair<FKey, TArray<FTransform>>& L : Lying)
	{
		UInstancedStaticMeshComponent* C = Model(L.Key);
		C->RegisterComponent();
		AddInstanceComponent(C);
		C->AddInstances(L.Value, false);
	}
	for (int32 Hue = 0; Hue < 3; ++Hue)
		if (Blinking[Hue].Num() > 0)
		{
			UInstancedStaticMeshComponent* C = Model({0, Lights[Lamp]});
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Beacon")), this);
			M->SetVectorParameterValue(TEXT("Colour"), Hues[Hue]);
			C->SetMaterial(0, M);
			C->RegisterComponent();
			AddInstanceComponent(C);
			C->AddInstances(Blinking[Hue], false);
			Beacons.Add(M);
		}
	Late = FMath::Frac((GetActorLocation().X + GetActorLocation().Y * 1.7) / 7919.0);
	for (const TPair<FKey, FGroup>& L : Shining)
	{
		UInstancedStaticMeshComponent* C = Model(L.Key);
		for (int32 M = 0; M < C->GetNumMaterials(); ++M)
			C->SetMaterial(M, BlockMaterial());
		C->SetNumCustomDataFloats(4);
		C->RegisterComponent();
		AddInstanceComponent(C);
		C->AddInstances(L.Value.Places, false);
		for (int32 I = 0; I < L.Value.Colors.Num(); ++I)
			C->SetCustomData(I, MakeArrayView(&L.Value.Colors[I].R, 4), false);
		C->MarkRenderStateDirty();
	}
}

void AMercatorBlocks::ShowLine(const FCatalogue& Catalogue, int32 Line)
{
	const uint8 Waiting = Catalogue.Waiting();
	TArray<int32> Next;
	Next.SetNumZeroed(Assembly.Frames.Num());
	for (int32 I = 0; I < Assembly.Parts.Num(); ++I)
	{
		const FPart& P = Assembly.Parts[I];
		const int32 Number = Next[P.Frame]++;  // the order of Build
		const FLinearColor Color = Line == INDEX_NONE ? Look(Catalogue, Assembly, P, Number + 1) : LineLook(Catalogue.Types[P.Type], Served[I], Waiting, Line);
		Drawn[Where[I].X]->SetCustomData(Where[I].Y, MakeArrayView(&Color.R, 4), false);
	}
	for (UInstancedStaticMeshComponent* C : Drawn)
		C->MarkRenderStateDirty();
	for (UInstancedStaticMeshComponent* C : Models)
		C->SetVisibility(Line == INDEX_NONE);
	for (UInstancedStaticMeshComponent* C : Wedges)
		C->SetMaterial(0, Line == INDEX_NONE ? ShellMaterial() : BlockMaterial());
	for (UInstancedStaticMeshComponent* C : Hidden)
		C->SetVisibility(Line != INDEX_NONE);
}

void AMercatorBlocks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// all lamps of a ship blink together, but every ship has its own moment
	if (const int32 On = FMath::Frac(GetWorld()->GetTimeSeconds() / 1.5 + Late) < 0.2 || !bBlinks ? 1 : 0; On != Lit)
	{
		Lit = On;
		for (UMaterialInstanceDynamic* M : Beacons)
			M->SetScalarParameterValue(TEXT("On"), On);
		for (UPointLightComponent* L : Flashes)
			L->SetVisibility(On == 1);
	}
	for (int32 F = 1; F < Pivots.Num(); ++F)
	{
		Angles[F] = FMath::Fmod(Angles[F] + Assembly.Frames[F].TurnsPerMinute * 6.0 * DeltaSeconds, 360.0);
		Pivots[F]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Angles[F])));
	}
}

void AMercatorBlocks::SetRingAngle(double Degrees)
{
	for (int32 F = 1; F < Pivots.Num(); ++F)
	{
		Angles[F] = Degrees;
		Pivots[F]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Degrees)));
	}
}

int32 AMercatorBlocks::Hit(const FVector& From, const FVector& Direction, double& Distance) const
{
	const FVector O = GetActorTransform().InverseTransformPosition(From) / Unit, D = GetActorTransform().InverseTransformVectorNoScale(Direction);
	const FVector To = Bounds.GetCenter() - O;
	if (FVector::CrossProduct(To, D).Size() > Bounds.GetExtent().Size())
		return INDEX_NONE;
	const int32 Part = Assembly.Hit(O, D, Angles, &Distance);
	Distance *= Unit;
	return Part;
}

AMercatorYard::AMercatorYard()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

void AMercatorYard::BeginPlay()
{
	Super::BeginPlay();
	Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	const double Unit = AMercatorBlocks::Unit;

	auto Put = [&](const FAssembly& A, const FVector& At, double Yaw, const FString& Facts)
	{
		AMercatorBlocks* B = GetWorld()->SpawnActor<AMercatorBlocks>(At, FRotator(0, Yaw, 0));
		B->Build(Catalogue, A);
		B->Facts = Facts;
		for (const FString& Problem : A.Check(Catalogue))
			UE_LOG(LogMercatorYard, Error, TEXT("%s: %s"), *A.Name, *Problem);
		return B;
	};

	// one of every ship, side by side
	TMap<FString, FAssembly> Ships;
	double X = -Designs.Ships.Num() / 2.0 * 9000;
	for (const FShipPlan& Plan : Designs.Ships)
	{
		const FAssembly& A = Ships.Add(Plan.Name, Factory.Ship(Plan));
		Put(A, FVector(X += 9000, -100000, FStrategyCamera::Plane), 90, FString::Printf(TEXT("%d blocks   %d containers   %d engines"), A.Parts.Num(), Plan.Containers, A.Count(Catalogue, TEXT("drive_engine"))));
	}

	// the middle station lies in the middle of the picture
	const double Rows[] = {-62000, 0, 90000};
	for (int32 I = 0; I < Designs.Stations.Num(); ++I)
	{
		const FStationPlan& Plan = Designs.Stations[I];
		const FAssembly A = Factory.Station(Plan);
		const FVector At(-A.Bounds().GetCenter().X * Unit, I < UE_ARRAY_COUNT(Rows) ? Rows[I] : Rows[2] + (I - 2) * 90000.0, FStrategyCamera::Plane);
		const FAssemblyFrame& Ring = A.Frames[1];
		AMercatorBlocks* Built = Put(A, At, 0, FString::Printf(TEXT("%d people   %d blocks   %s, one turn in %.0f seconds   makes %s"), Plan.People, A.Parts.Num(),
			A.Frames.Num() == 2 ? TEXT("1 ring") : *FString::Printf(TEXT("%d rings"), A.Frames.Num() - 1), 60.0 / FMath::Abs(Ring.TurnsPerMinute), *FString::Join(Plan.Makes, TEXT(", "))));

		Built->Dust = Plan.Dust;
		Built->Thick = Plan.Thick;

		// its asteroid is not a component, only a stone for now
		const double Radius = 40 + 0.6 * FMath::Sqrt((double)Plan.People);
		AStaticMeshActor* Stone = GetWorld()->SpawnActor<AStaticMeshActor>(At - FVector(Radius * 98, 0, 0), FRotator::ZeroRotator);
		Stone->SetMobility(EComponentMobility::Movable);
		Stone->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")));
		Stone->GetStaticMeshComponent()->SetMaterial(0, BlockMaterial());
		Stone->SetActorScale3D(FVector(2, 1.7, 1.5) * Radius);

		for (int32 S = 0; S < FMath::Min(Plan.Docked.Num(), A.Berths.Num()); ++S)
			if (const FAssembly* Ship = Ships.Find(Plan.Docked[S]))
				Put(*Ship, At + FVector(A.Berths[S].Nose) * Unit, A.Berths[S].Side > 0 ? -90 : 90, FString());
	}
	UE_LOG(LogMercatorYard, Display, TEXT("YARD has %d ships and %d stations"), Designs.Ships.Num(), Designs.Stations.Num());
}

FString AMercatorYardHUD::Help() const
{
	return TEXT("W A S D move    wheel zoom    right button turn    middle button drag    mouse shows the component    click lists all of them    Pause stops time    L shows the lines    F dust    Home start    H hide");
}

void AMercatorYardHUD::DrawHUD()
{
	Super::DrawHUD();
	const TActorIterator<AMercatorYard> Yard(GetWorld());
	if (PlayerOwner && Yard && PlayerOwner->WasInputKeyJustPressed(EKeys::L))
	{
		Line = Line + 1 < MercatorLines::Num ? Line + 1 : INDEX_NONE;
		for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
			B->ShowLine(Yard->Catalogue, Line);
	}
	if (!bShow || !Canvas || !PlayerOwner || !Yard)
		return;
	const FCatalogue& Catalogue = Yard->Catalogue;
	const float Scale = FMath::Max(0.8f, Canvas->ClipY / 1080.0f);
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(10 * Scale));
	const FSlateFontInfo Name = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(14 * Scale));
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Write = [&](const FString& Text, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color)
	{
		FCanvasTextItem Item(At, FText::FromString(Text), Letters, Color);
		Item.SlateFontInfo = Font;
		Canvas->DrawItem(Item);
	};
	const FLinearColor Back(0.01f, 0.015f, 0.025f, 0.78f), Orange(1.0f, 0.45f, 0.06f), Blue(0.08f, 0.65f, 1.0f);

	FVector Eye;
	FRotator Look;
	PlayerOwner->GetPlayerViewPoint(Eye, Look);
	const FVector2D Screen(Canvas->ClipX, Canvas->ClipY), Pad(7 * Scale, 4 * Scale);
	TArray<AMercatorBlocks*> Who;
	TArray<FBox2D> Wanted;
	for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
	{
		if (!Selected && B->Assembly.bStation)
			Selected = *B;
		// the text of a station is above its rings, there it covers no dock
		const double Middle = B->Assembly.bStation ? B->Assembly.Frames.Last().X : B->Bounds.GetCenter().X;
		const FVector Top = B->GetActorTransform().TransformPosition(FVector(Middle, 0, B->Bounds.Max.Z) * AMercatorBlocks::Unit);
		if (FVector::DotProduct(Top - Eye, Look.Vector()) < 100.0)
			continue;
		FVector P = Project(Top, false);
		if (B->Assembly.bStation && (P.X < 0 || P.Y < 60 * Scale || P.X > Screen.X || P.Y > Screen.Y))
			P = Project(B->GetActorTransform().TransformPosition(B->Bounds.GetCenter() * AMercatorBlocks::Unit), false);  // the rings are outside of the picture
		if (P.X < 0 || P.Y < 0 || P.X > Screen.X || P.Y > Screen.Y)
			continue;
		const FVector2D A(Measure->Measure(B->Assembly.Name, Name)), F(Measure->Measure(B->Facts, Small));
		const FVector2D Size = FVector2D(FMath::Max(A.X, F.X), A.Y + (B->Facts.IsEmpty() ? 0 : F.Y)) + Pad * 2;
		const FVector2D At(P.X - Size.X / 2, P.Y - Size.Y - 12 * Scale);
		Who.Add(*B);
		Wanted.Add(FBox2D(At, At + Size));
	}

	// everything of the selected one: colour, number and name
	FBox2D Panel(ForceInit);
	if (Selected)
	{
		const TArray<int32> Counts = Selected->Assembly.Counts(Catalogue);
		int32 Rows = 0;
		for (int32 N : Counts)
			Rows += N > 0;
		TArray<int32> Goods;
		Goods.SetNumZeroed(Catalogue.Goods.Num());
		for (const FPart& P : Selected->Assembly.Parts)
			if (P.Good != INDEX_NONE)
				++Goods[P.Good];
		for (int32 N : Goods)
			Rows += N > 0;
		const int32 Container = Catalogue.Find(TEXT("container"));
		const double Row = FMath::Min(19.0 * Scale, (Screen.Y - 100 * Scale) / (Rows + 2)), Width = 250 * Scale;
		Panel = FBox2D(FVector2D(Screen.X - Width - 10 * Scale, 14 * Scale), FVector2D(Screen.X - 10 * Scale, 14 * Scale + Row * (Rows + 1.7)));
		DrawRect(Back, Panel.Min.X, Panel.Min.Y, Panel.GetSize().X, Panel.GetSize().Y);
		FVector2D At = Panel.Min + Pad;
		Write(FString::Printf(TEXT("%s: %d blocks"), *Selected->Assembly.Name, Selected->Assembly.Parts.Num()), Name, At, Blue);
		At.Y += Row * 1.4;
		for (int32 I = 0; I < Counts.Num(); ++I)
			if (Counts[I] > 0)
			{
				FLinearColor Color = Catalogue.Types[I].Color;
				DrawRect(Color, At.X, At.Y + 2 * Scale, 12 * Scale, Row - 5 * Scale);
				const FString Number = FString::FromInt(Counts[I]);
				Write(Number, Small, At + FVector2D(54 * Scale - Measure->Measure(Number, Small).X, 0), FLinearColor::White);
				Write(FString::Printf(TEXT("%s  (%d)"), *Catalogue.Types[I].Name, Catalogue.Types[I].Number), Small, At + FVector2D(62 * Scale, 0), FLinearColor(0.8f, 0.85f, 0.9f));
				At.Y += Row;
				for (int32 G = 0; I == Container && G < Goods.Num(); ++G)  // what is in them
					if (Goods[G] > 0 && !Catalogue.Goods[G].bTank)  // these have containers of their own
					{
						DrawRect(Catalogue.Goods[G].Color, At.X + 62 * Scale, At.Y + 2 * Scale, 12 * Scale, Row - 5 * Scale);
						Write(FString::Printf(TEXT("%d %s"), Goods[G], *Catalogue.Goods[G].Name), Small, At + FVector2D(80 * Scale, 0), FLinearColor::White);
						At.Y += Row;
					}
			}
	}

	// which line is shown, and what it does in the selected one
	FBox2D LineBox(ForceInit);
	if (Line != INDEX_NONE && Selected)
	{
		int32 Give = 0, Use = 0, Without = 0;
		for (int32 I = 0; I < Selected->Assembly.Parts.Num(); ++I)
		{
			const FComponentType& T = Catalogue.Types[Selected->Assembly.Parts[I].Type];
			Give += T.Gives >> Line & 1;
			Use += T.Needs >> Line & 1;
			Without += (T.Needs | T.Gives) >> Line & ~Selected->Served[I] >> Line & 1;
		}
		const FString Text = FString::Printf(TEXT("%s in %s: %d blocks give it, %d use it, %d are not connected"), *FString(MercatorLines::Names[Line]).ToUpper(), *Selected->Assembly.Name, Give, Use, Without);
		const FVector2D Size = FVector2D(Measure->Measure(Text, Name)) + Pad * 2, At(10 * Scale, 48 * Scale);
		LineBox = FBox2D(At, At + Size);
		DrawRect(Back, At.X, At.Y, Size.X, Size.Y);
		DrawRect(Without ? FLinearColor::Red : LineColors[Line], At.X, At.Y, 3 * Scale, Size.Y);
		Write(Text, Name, At + Pad, FLinearColor::White);
	}

	FVector2D Mouse;
	const bool bMouse = PlayerOwner->GetMousePosition(Mouse.X, Mouse.Y);
	AMercatorBlocks* Under = nullptr;
	TArray<FBox2D> Keep = {FBox2D(FVector2D::ZeroVector, FVector2D(260, 42) * Scale)};  // the frames per second
	if (Selected)
		Keep.Add(Panel);
	if (LineBox.bIsValid)
		Keep.Add(LineBox);
	const TArray<FBox2D> Places = FLabels::Place(Wanted, Screen, 4 * Scale, Keep);
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		const FBox2D& Box = Places[I];
		const FLinearColor Color = Who[I] == Selected ? Blue : Orange;
		DrawRect(Back, Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		DrawRect(Color, Box.Min.X, Box.Min.Y, 3 * Scale, Box.GetSize().Y);
		Write(Who[I]->Assembly.Name, Name, Box.Min + Pad, Color);
		if (!Who[I]->Facts.IsEmpty())
			Write(Who[I]->Facts, Small, Box.Min + Pad + FVector2D(0, Measure->Measure(Who[I]->Assembly.Name, Name).Y), FLinearColor::White);
		if (bMouse && Box.IsInside(Mouse))
			Under = Who[I];
	}

	// the component under the mouse
	FVector From, Direction;
	if (bMouse && !Under && PlayerOwner->DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, From, Direction))
	{
		double Nearest = TNumericLimits<double>::Max();
		FString Text;
		for (AMercatorBlocks* B : Who)
		{
			double Distance = 0;
			const int32 Part = B->Hit(From, Direction, Distance);
			if (Part == INDEX_NONE || Distance >= Nearest)
				continue;
			Nearest = Distance;
			Under = B;
			const FPart& P = B->Assembly.Parts[Part];
			Text = FString::Printf(TEXT("%d  %s"), Catalogue.Types[P.Type].Number, *Catalogue.Types[P.Type].Name);
			if (P.Good != INDEX_NONE)
				Text += FString(TEXT(": ")) + Catalogue.Goods[P.Good].Name;
			if (P.Makes != INDEX_NONE)
				Text += TEXT(": makes ") + Catalogue.Goods[P.Makes].Name;
			if (const uint8 Needs = Catalogue.Types[P.Type].Needs)
				Text += TEXT("   needs ") + MercatorLines::List(Needs);
			if (const uint8 Gives = Catalogue.Types[P.Type].Gives)
				Text += TEXT("   gives ") + MercatorLines::List(Gives);
		}
		if (!Text.IsEmpty())
		{
			const FVector2D Size = FVector2D(Measure->Measure(Text, Name)) + Pad * 2, At = Mouse + FVector2D(18, 14) * Scale;
			DrawRect(FLinearColor(0, 0, 0, 0.9f), At.X, At.Y, Size.X, Size.Y);
			Write(Text, Name, At + Pad, FLinearColor::White);
		}
	}
	if (Under && PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton))
		Selected = Under;
}

AMercatorYardMode::AMercatorYardMode()
{
	HUDClass = AMercatorYardHUD::StaticClass();
}

TArray<FPlayerShot> AMercatorYardMode::PlayerShots() const
{
	const double Z = FStrategyCamera::Plane;
	return {
		{TEXT("y1-all"), FVector(0, 15000, Z), 330000, 90, 52, TEXT("City")},
		{TEXT("y2-town"), FVector(0, 0, Z), 120000, 90, 52, TEXT("Town")},
		{TEXT("y3-town-side"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Town")},
		{TEXT("y4-town-docks"), FVector(-14000, 0, Z), 38000, 70, 45, TEXT("Hauler")},
		{TEXT("y4b-town-stores"), FVector(6000, 0, Z - 2500), 42000, 60, 22, TEXT("Town")},
		{TEXT("y5-city"), FVector(0, 90000, Z), 190000, 90, 52, TEXT("City")},
		{TEXT("y6-outpost"), FVector(0, -62000, Z), 80000, 60, 45, TEXT("Outpost")},
		{TEXT("y7-ships"), FVector(4500, -106000, Z), 62000, 90, 52, TEXT("Heavy hauler")},
		{TEXT("y8-hauler"), FVector(0, -105000, Z), 20000, 50, 38, TEXT("Hauler")},
		{TEXT("y8f-nose"), FVector(0, -100500, Z), 5000, 235, 30, TEXT("Hauler")},
		{TEXT("y8g-hull"), FVector(-600, -100800, Z), 4200, 50, 32, TEXT("Hauler")},
		{TEXT("y8h-passengers"), FVector(9000, -101400, Z), 5800, 235, 34, TEXT("Passenger ship")},
		{TEXT("y8b-ring"), FVector::ZeroVector, 17000, 200, 26, TEXT("Town"), TEXT("Pause")},
		{TEXT("y8i-farm"), FVector::ZeroVector, 6500, 70, 30, TEXT("Town"), TEXT("Pause")},
		{TEXT("y8j-ring-floor"), FVector::ZeroVector, 14000, 65, 30, TEXT("Town"), TEXT("Pause")},
		{TEXT("y8c-against-sun"), FVector(-6000, 0, Z), 90000, 265, 26, TEXT("Town")},
		{TEXT("y8d-side-light"), FVector(-6000, 0, Z), 90000, 180, 26, TEXT("Town")},
		{TEXT("y8e-shafts"), FVector(-6000, 0, Z), 60000, 292, 12, TEXT("Town")},
		// the same view from farther and farther away: the dust hides the station
		{TEXT("y12-far"), FVector(0, 0, Z), 250000, 60, 40, TEXT("Town")},
		{TEXT("y13-farther"), FVector(0, 0, Z), 500000, 60, 40, TEXT("Town")},
		{TEXT("y9-dark-side"), FVector(0, 0, Z), 110000, 250, 35, TEXT("Town")},
		// every one of these presses L once: first power, then water
		{TEXT("y10-power"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Town"), TEXT("L")},
		{TEXT("y11-water"), FVector(0, -105000, Z), 20000, 50, 38, TEXT("Hauler"), TEXT("L")},
	};
}

void AMercatorYardMode::Show(const FPlayerShot& Shot, AMercatorPawn& Pawn)
{
	Super::Show(Shot, Pawn);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (AMercatorYardHUD* HUD = Player ? Cast<AMercatorYardHUD>(Player->GetHUD()) : nullptr)
		for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
		{
			if (B->Assembly.Name == Shot.Follow)
				HUD->Selected = *B;
			if (B->Assembly.Name == Shot.Follow && Shot.Name == TEXT("y8b-ring"))
			{
				// close to the side wall, where the ring crosses the height of the docks
				const FAssemblyFrame& Ring = B->Assembly.Frames[1];
				B->SetRingAngle(3);
				Pawn.View.Set(B->GetActorLocation() + FVector(Ring.X, Ring.Ceiling + 8, 0) * AMercatorBlocks::Unit, Shot.Distance, Shot.Yaw, Shot.Pitch);
			}
			if (B->Assembly.Name == Shot.Follow && (Shot.Name == TEXT("y8i-farm") || Shot.Name == TEXT("y8j-ring-floor")))
			{
				// where the ring crosses the height of the docks, seen from inside and from outside; there a farm begins
				const FAssemblyFrame& Ring = B->Assembly.Frames[1];
				B->SetRingAngle(22);
				Pawn.View.Set(B->GetActorLocation() + FVector(Ring.X, (Shot.Name == TEXT("y8i-farm") ? 1 : -1) * (Ring.Ceiling + 4), 0) * AMercatorBlocks::Unit, Shot.Distance, Shot.Yaw, Shot.Pitch);
			}
			if (B->Assembly.bStation)
				UE_LOG(LogMercatorYard, Display, TEXT("RING %s at %.1f degrees after %.2f seconds"), *B->Assembly.Name, B->RingAngle(), GetWorld()->GetTimeSeconds());
		}
}
