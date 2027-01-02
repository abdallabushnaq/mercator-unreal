#include "MercatorYard.h"
#include "MercatorFilm.h"

#include "Algo/AnyOf.h"
#include "Factory.h"
#include "Async/Async.h"
#include "MercatorDust.h"
#include "MercatorPath.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "StaticMeshResources.h"
#include "Components/RectLightComponent.h"
#include "Engine/DirectionalLight.h"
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
#include "MercatorEars.h"
#include "Thrusters.h"
#include "GameFramework/WorldSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercatorYard, Log, All);
/** To find out what moving things cost: 1 rings stand still for the engine, 2 stones, 3 both. */
static TAutoConsoleVariable<int32> CVarStill(TEXT("mercator.Still"), 0, TEXT("Tests of speed: 1 rings are not moved, 2 stones, 3 both"));
/** What our own code costs, for Tools/build.sh speed. */
CSV_DEFINE_CATEGORY(Mercator, true);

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
		Result->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Block")));
		Result->GetStaticMaterials().Last().UVChannelData = FMeshUVChannelInfo(1.0f);  // how dense its texture is: only the editor finds that out itself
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

	UInstancedStaticMeshComponent* Copies(AActor* Owner, USceneComponent* On, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner);
		C->SetupAttachment(On);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->bAffectDistanceFieldLighting = false;
		return C;
	}

	/** A container has a frame and a coloured part, and one for liquids looks different. */
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> MakeBoxes(AActor* Owner, USceneComponent* On)
	{
		TArray<TObjectPtr<UInstancedStaticMeshComponent>> Result;
		for (const TCHAR* Name : {TEXT("base_container"), TEXT("base_container_light"), TEXT("base_container_tank"), TEXT("base_container_tank_light")})
		{
			UInstancedStaticMeshComponent* C = Copies(Owner, On, Shape(Name));
			if (Result.Num() % 2)
			{
				for (int32 M = 0; M < C->GetNumMaterials(); ++M)
					C->SetMaterial(M, BlockMaterial());
				C->SetNumCustomDataFloats(4);
			}
			C->RegisterComponent();
			Owner->AddInstanceComponent(C);
			Result.Add(C);
		}
		return Result;
	}

	/** Where it flies, not where its nose is. */
	double Heading(const FVoyage& V) { return FMath::RadiansToDegrees(FMath::Atan2(V.Flight.Velocity.Y, V.Flight.Velocity.X)); }

	/** Slower than this it has no direction. */
	bool Moves(const FVoyage& V) { return V.Flight.Velocity.Size2D() > 0.15; }

	void ShowBoxes(const FCatalogue& Catalogue, TArray<TObjectPtr<UInstancedStaticMeshComponent>>& Boxes, const TArray<TPair<int32, FTransform>>& What)
	{
		for (UInstancedStaticMeshComponent* C : Boxes)
			C->ClearInstances();
		for (const TPair<int32, FTransform>& W : What)
		{
			const FGoodType& Good = Catalogue.Goods[W.Key];
			const int32 Kind = Good.bTank ? 2 : 0;
			const FLinearColor Color = Good.Color.CopyWithNewOpacity(0);
			Boxes[Kind]->AddInstance(W.Value);
			Boxes[Kind + 1]->SetCustomData(Boxes[Kind + 1]->AddInstance(W.Value), MakeArrayView(&Color.R, 4), true);
		}
	}
}

AMercatorBlocks::AMercatorBlocks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

TAutoConsoleVariable<float> CVarBeams(TEXT("mercator.Beams"), 10.0f, TEXT("How bright the dust is in the light of searchlights. 1 is what the other lamps have."));
static TAutoConsoleVariable<float> CVarHeat(TEXT("mercator.Heat"), 14.0f, TEXT("Light of a hot radiator in candela for every square metre"));
static TAutoConsoleVariable<int32> CVarLamps(TEXT("mercator.Lamps"), 1, TEXT("Jets and hot radiators light what is near them. 0 is not at all"));

void AMercatorBlocks::Build(const FCatalogue& Catalogue, const FAssembly& What, bool bTrades)
{
	Assembly = What;
	Bounds = Assembly.Bounds();
	Served = Assembly.Served(Catalogue);
	Angles.SetNumZeroed(Assembly.Frames.Num());
	Facing = Radii = Angles;
	for (const FPart& P : Assembly.Parts)
		Radii[P.Frame] = FMath::Max(Radii[P.Frame], FVector2D(Assembly.Place(P).GetLocation().Y, Assembly.Place(P).GetLocation().Z).Size() * Unit);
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

	// every pier has the number of its dock: on top for the player, and on its end for the ship that arrives
	for (int32 B = 0; B < Assembly.Berths.Num(); ++B)
	{
		const FAssembly::FBerth& Berth = Assembly.Berths[B];
		const double Deep = 8, Wide = MercatorGrid::Cell * Unit - 10, Half = MercatorGrid::Cell * Unit / 2;
		const FVector Top = Berth.Plate * Unit, Out(0, Berth.Side, 0), End = Top + Out * Half - FVector(0, 0, Berth.Plate.Z * Unit);
		const TTuple<FVector, FVector, FVector> Plates[] = {{Top, FVector::UpVector, Out}, {End, Out, FVector::UpVector}};  // where, where it looks, and where its upper edge is: on top one reads it from the port
		for (const auto& [Where0, Look0, Up] : Plates)
		{
			UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
			P->SetupAttachment(Pivots[0]);
			P->SetMobility(EComponentMobility::Movable);
			P->SetStaticMesh(Cube);
			P->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_component_slate")));
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			const FQuat Turn = FRotationMatrix::MakeFromXZ(Look0, Up).ToQuat();
			P->SetRelativeTransform(FTransform(Turn, Where0 + Look0 * Deep / 2, FVector(Deep, Wide, Wide) / 100));
			P->RegisterComponent();
			AddInstanceComponent(P);
			MercatorLetters::Paint(this, Pivots[0], FString::FromInt(B + 1), Wide * 0.95, FTransform(Turn, Where0 + Look0 * (Deep + 2)));
		}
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
		const bool bWedge = P.Type == Connector, bLoose = bTrades && P.IsCargo() && (!Assembly.bStation || P.Berth != INDEX_NONE);
		if (bLoose)
			Loose.Add(I);
		// the arms and tugs of a harbour move, AMercatorYard draws them
		const bool bTug = Catalogue.Types[P.Type].Id == TEXT("cargo_tug"), bMoves = bTrades && (bTug || Catalogue.Types[P.Type].Id == TEXT("berthing_arm"));
		UStaticMesh* const Mesh = bLoose || P.bGone || bMoves ? nullptr : Shapes[P.Type];
		UStaticMesh* const Light = bLoose || P.bGone || bMoves ? nullptr : Lights[P.Type];
		const bool bModel = P.IsCargo() || bMoves || Mesh || Light || !Catalogue.Types[P.Type].Look.IsEmpty();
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
			const bool bTurn = !P.IsCargo();
			// in a room people stand upright, everything else stands on what holds it
			const bool bBridge = Catalogue.Types[P.Type].Look == TEXT("bridge");
			const bool bSign = Catalogue.Types[P.Type].Id == TEXT("battery");  // so one can read its signs
			FTransform At = bBridge || bSign ? Assembly.Upright(P, Stands[I]) : bTurn ? Assembly.Place(P, Stands[I]) : FTransform(Assembly.Place(P).GetRotation());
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
		T.SetScale3D(P.bGone ? FVector(0.001) : bWedge ? FVector::OneVector : T.GetScale3D() * MercatorGrid::Metres - FVector(Gap));
		Where[I] = FIntPoint(Group, Groups[Group].Places.Add(T));
		Groups[Group].Colors.Add(Look(Catalogue, Assembly, P, ++InFrame[P.Frame]));
		if (Catalogue.Types[P.Type].Id == TEXT("searchlight"))
		{
			FBeam& B = Beams.AddDefaulted_GetRef();
			B.Make(this, Pivots[P.Frame], T.GetLocation() + FVector(0, 0, 6), 1, 26000, 500, 9);
			B.Search.Set(FVector::ForwardVector, 80, 12);
			B.Show(false, FVector::ForwardVector, 0);
			if (bExhibit)
				B.Dust->SetVisibility(false);  // it is 300 m long, also while the lamp is off
		}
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
		C->bAffectDistanceFieldLighting = Key.Key == 0 && (Assembly.bStation || !bTrades);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Key.Value->GetName().StartsWith(TEXT("piece_grow_")))
			C->SetCastShadow(false);  // the sun shines through glass, and the shadows of a thousand beds of plants cost too much
		Models.Add(C);
		return C;
	};
	for (const TPair<FKey, TArray<FTransform>>& L : Lying)
	{
		UInstancedStaticMeshComponent* C = Model(L.Key);
		if (bTrades && !Assembly.bStation && L.Key.Value->GetName().StartsWith(TEXT("piece_radiator_")))
			for (int32 M = 0; M < C->GetNumMaterials(); ++M)
			{
				UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(C->GetMaterial(M), this);
				C->SetMaterial(M, Own);
				Radiators.Add(Own);
			}
		C->RegisterComponent();
		AddInstanceComponent(C);
		C->AddInstances(L.Value, false);
	}
	// hot radiators are lamps as large as they are: one on each side of the ship, that shines up, and one that shines down
	if (bTrades && !Assembly.bStation)
		for (const int32 Side : {-1, 1})
		{
			FBox Wing(ForceInit);
			for (const FPart& P : Assembly.Parts)
				if (Catalogue.Types[P.Type].Id == TEXT("radiator") && P.At.Y * Side > 0)
					Wing += FBox::BuildAABB(Assembly.Place(P).GetLocation() * Unit, FVector(P.Size) * Unit / 2);
			for (const int32 Up : {-1, 1})
			{
				if (!Wing.IsValid)
					continue;
				URectLightComponent* L = NewObject<URectLightComponent>(this);
				L->SetupAttachment(RootComponent);
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas);
				L->SetAttenuationRadius(5000.0f);
				L->SetSourceWidth(Wing.GetSize().Y);
				L->SetSourceHeight(Wing.GetSize().X);
				L->SetBarnDoorLength(0.0f);
				L->SetLightColor(FLinearColor(1.0f, 0.22f, 0.05f));
				L->SetVisibility(false);
				L->SetRelativeLocationAndRotation(FVector(Wing.GetCenter().X, Wing.GetCenter().Y, Up > 0 ? Wing.Max.Z + 15 : Wing.Min.Z - 15), FRotationMatrix::MakeFromXY(FVector(0, 0, Up), FVector(0, 1, 0)).ToQuat());
				L->RegisterComponent();
				AddInstanceComponent(L);
				HotLights.Add(L);
			}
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

void AMercatorBlocks::SetCargo(const FCatalogue& Catalogue, int32 Part, int32 Good)
{
	FPart& P = Assembly.Parts[Part];
	if (P.Good == Good && P.bGone == (Good == INDEX_NONE))
		return;
	P.Good = Good;
	P.bGone = Good == INDEX_NONE;
	P.Type = Catalogue.Find(Good != INDEX_NONE && Catalogue.Goods[Good].bTank ? TEXT("container_tank") : TEXT("container"));
	// its block, which is seen when a line is shown
	FTransform T = Assembly.Place(P);
	T.SetLocation(T.GetLocation() * Unit);
	T.SetScale3D(P.bGone ? FVector(0.001) : T.GetScale3D() * MercatorGrid::Metres - FVector(Gap));
	Drawn[Where[Part].X]->UpdateInstanceTransform(Where[Part].Y, T, false, true, true);
	bNewCargo = true;
}

void AMercatorBlocks::ShowCargo(const FCatalogue& Catalogue)
{
	if (Boxes.IsEmpty() && !Loose.IsEmpty())
	{
		Boxes = MakeBoxes(this, Pivots[0]);
		Models.Append(Boxes);
		bNewCargo = true;
	}
	if (!bNewCargo)
		return;
	bNewCargo = false;
	TArray<TPair<int32, FTransform>> What;
	for (int32 I : Loose)
		if (const FPart& P = Assembly.Parts[I]; !P.bGone)
			What.Add({P.Good, FTransform(FTraffic::Lid(Assembly, P).Turn(), Assembly.Place(P).GetLocation() * Unit)});
	ShowBoxes(Catalogue, Boxes, What);
}

void AMercatorBlocks::Burn(const FShipBody& Body, TConstArrayView<double> Power, double Reactor, double Fade)
{
	if (!Flames)
	{
		Flames = Copies(this, RootComponent, Shape(TEXT("flame")));
		Flames->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flame")));
		Flames->SetCastShadow(false);
		Flames->SetNumCustomDataFloats(1);
		Flames->RegisterComponent();
		AddInstanceComponent(Flames);
		TArray<FTransform> Places;
		Places.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)), Body.Jets.Num());
		Flames->AddInstances(Places, false);
		// one light for the main drive and one for every thruster block
		for (int32 I = 0; I < 5; ++I)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent);
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetAttenuationRadius(I ? 3000.0f : 12000.0f);
			L->SetSourceRadius(I ? 60.0f : 400.0f);
			L->SetLightColor(FLinearColor(0.42f, 0.66f, 1.0f));
			L->SetCastShadows(I == 0);
			L->SetVisibility(false);
			L->RegisterComponent();
			AddInstanceComponent(L);
			FlameLights.Add(L);
		}
	}
	TArray<FTransform> Places;
	double Sum[5] = {}, Mains = 0;
	FVector At[5] = {FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector};
	int32 Small = 0;
	for (int32 I = 0; I < Body.Jets.Num(); ++I)
	{
		const FJet& J = Body.Jets[I];
		const double P = (Power.IsValidIndex(I) ? Power[I] : 0.0) * Fade;
		FTransform T = FFlame::Place({J.At * 100, J.Out, J.Radius * 100 * (J.bMain ? 0.92 : 1.0)}, P);
		if (J.bMain && P > 0.01)
			T.SetScale3D(T.GetScale3D() * FVector(2.4, 1, 1));  // faster gas, longer flame
		Places.Add(T);
		const float Value = J.bMain ? P * 0.3 : P;  // twelve flames lie behind each other
		Flames->SetCustomData(I, MakeArrayView(&Value, 1), false);
		const int32 Light = J.bMain ? 0 : 1 + FMath::Min(3, Small++ / 5);
		Sum[Light] += P;
		Mains += J.bMain;
		At[Light] += (J.At + J.Out * (J.bMain ? 9.0 : 2.5)) * 100 * P;
	}
	Flames->BatchUpdateInstancesTransforms(0, Places, false, true, true);
	for (int32 I = 0; I < 5; ++I)
	{
		const bool bShines = Sum[I] > 0.01 && CVarLamps.GetValueOnGameThread();
		FlameLights[I]->SetVisibility(bShines);
		if (!bShines)
			continue;
		FlameLights[I]->SetRelativeLocation(At[I] / Sum[I]);
		FlameLights[I]->SetIntensity(I ? 700.0 * Sum[I] : 60000.0 * Sum[I] / FMath::Max(1.0, Mains));
	}
	for (URectLightComponent* L : HotLights)
		if (const bool bShines = Reactor > 0.02 && CVarLamps.GetValueOnGameThread(); L->IsVisible() != bShines)
			L->SetVisibility(bShines);
	if (FMath::Abs(Reactor - Hot) > 0.004)
	{
		Hot = Reactor;
		for (URectLightComponent* L : HotLights)
		{
			// as bright as its surface: a larger radiator gives more light
			L->SetIntensity(CVarHeat.GetValueOnGameThread() * L->SourceWidth * L->SourceHeight / 1e4 * Reactor * Reactor);
		}
		for (UMaterialInstanceDynamic* M : Radiators)
		{
			M->SetScalarParameterValue(TEXT("Glow"), 0.9 * Reactor * Reactor);
			FLinearColor Cold;
			M->Parent->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Colour")), Cold);
			M->SetVectorParameterValue(TEXT("Colour"), FMath::Lerp(Cold, FLinearColor(1.0f, 0.10f, 0.015f), 0.95f * (float)Reactor));  // about 900 degrees
		}
	}
}

void FBeam::Make(AActor* Owner, USceneComponent* On, const FVector& At, double Scale, double Candela, double Metres, double Cone)
{
	Head = Copies(Owner, On, Shape(TEXT("piece_searchlight_head")));
	Head->SetRelativeLocation(At);
	Head->SetRelativeScale3D(FVector(Scale));
	Glass = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_component_glow")), Owner);
	Glass->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.80f, 0.92f, 1.0f));
	Head->SetMaterial(Head->GetMaterialIndex(TEXT("glow")), Glass);
	Head->RegisterComponent();
	Owner->AddInstanceComponent(Head);
	Head->AddInstance(FTransform::Identity);
	Lamp = NewObject<USpotLightComponent>(Owner);
	Lamp->SetupAttachment(Head);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(Candela);
	Lamp->SetAttenuationRadius(Metres * 100);
	Lamp->SetInnerConeAngle(Cone * 0.6);
	Lamp->SetOuterConeAngle(Cone);
	Lamp->SetSourceRadius(35 * Scale);
	Lamp->SetLightColor(FLinearColor(0.80f, 0.92f, 1.0f));  // colder than the lamps of a station, so one sees whose light it is
	Lamp->SetCastShadows(true);
	Lamp->SetRelativeLocationAndRotation(FVector(0, 0, 45), FRotator(90, 0, 0));
	Lamp->SetVolumetricScatteringIntensity(0);  // its dust is drawn below: the grid of the fog is too coarse for a beam from near
	Lamp->RegisterComponent();
	Owner->AddInstanceComponent(Lamp);
	// the mesh is a little wider than the beam, its tip is so far behind the lens that it is wide enough there
	Most = Metres;
	const double Radius = 0.35 * Scale, Wider = FMath::Tan(FMath::DegreesToRadians(Cone)), Mesh = Wider * 1.2, Tip = 1.4 * Radius / Mesh, Long = Tip + Metres * 1.3 + 4;
	Dust = NewObject<UStaticMeshComponent>(Owner);
	Dust->SetupAttachment(Head);
	Dust->SetMobility(EComponentMobility::Movable);
	Dust->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone")));
	Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dust->SetCastShadow(false);
	DustLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Beam")), Owner);
	const FVector Size(Long * Mesh / 50, Long * Mesh / 50, Long / 100);  // metres for one cm of the mesh
	DustLook->SetVectorParameterValue(TEXT("Size"), FLinearColor(Size));
	DustLook->SetVectorParameterValue(TEXT("Lens"), FLinearColor(Tip, Radius, Wider, Mesh));
	Dust->SetMaterial(0, DustLook);
	// the head may be smaller, the beam is not
	Dust->SetRelativeTransform(FTransform(FRotator(180, 0, 0), FVector(0, 0, 45 + (Long / 2 - Tip) * 100 / Scale), Size * 100 / Scale));
	Dust->RegisterComponent();
	Owner->AddInstanceComponent(Dust);
}

void FBeam::Show(bool bOn, const FVector& Wanted, double Seconds, double Metres)
{
	// candela times what the dust scatters in one metre
	const FLinearColor Now = bOn ? AMercatorDust::InBeams * Lamp->GetLightColor() * (Lamp->Intensity * CVarBeams.GetValueOnGameThread() * 3.5e-5f) : FLinearColor::Black;
	if (!Now.Equals(DustColour, 0.01f * FMath::Max(DustColour.GetMax(), 1e-3f)))
	{
		DustColour = Now;
		DustLook->SetVectorParameterValue(TEXT("Colour"), Now);
	}
	if (const double End = FMath::Clamp(Metres, 5.0, Most); bOn && FMath::Abs(End - Reach) > 0.02 * Reach)
	{
		Reach = End;
		DustLook->SetScalarParameterValue(TEXT("Reach"), End);
	}
	if (const bool bSeen = Now.GetMax() > 1e-4f; Dust->IsVisible() != bSeen)
		Dust->SetVisibility(bSeen);
	const FVector Before = Search.Aim;
	Search.Turn(bOn ? Wanted : Search.Axis, Seconds);
	if (Seconds <= 0 || !Search.Aim.Equals(Before, 1e-5))
		Head->SetRelativeRotation(FRotationMatrix::MakeFromZ(Search.Aim).ToQuat());
	if (Seconds <= 0 || bOn != Search.bOn)
		Glass->SetScalarParameterValue(TEXT("Glow"), bOn ? 30 : 0);
	Search.bOn = bOn;
	if (Lamp->IsVisible() != bOn)
		Lamp->SetVisibility(bOn);
}

void AMercatorBlocks::Search(bool bOn, const FVector& At, double Seconds)
{
	for (FBeam& B : Beams)
	{
		const FVector Way = At - B.Head->GetComponentLocation();
		B.Show(bOn, GetActorTransform().InverseTransformVector(Way), Seconds, Way.Size() / 100);
	}
}

void AMercatorBlocks::Keep(double Seconds, const FVector& Push)
{
	CSV_SCOPED_TIMING_STAT(Mercator, Balance);
	TArray<double> Turned;
	for (int32 F = 1; F < Angles.Num(); ++F)
		Turned.Add(FMath::DegreesToRadians(Angles[F]));
	Keeper.Step(Seconds, Push, Turned);
	for (int32 R = 0, Next = 0; R < Keeper.Rings.Num(); ++R)
	{
		const FRingKeeper& K = Keeper.Rings[R];
		for (const FRingTank& T : K.Balance.Tanks)
			Assembly.Parts[T.Part].Ballast = T.Water;
		if (!RingFlames.IsValidIndex(R))
		{
			UInstancedStaticMeshComponent* C = Copies(this, Pivots[R + 1], Shape(TEXT("flame")));
			C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flame")));
			C->SetCastShadow(false);
			C->SetNumCustomDataFloats(1);
			C->RegisterComponent();
			AddInstanceComponent(C);
			TArray<FTransform> Places;
			Places.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)), K.Jets.Num());
			C->AddInstances(Places, false);
			RingFlames.Add(C);
			for (int32 I = 0; I < K.Jets.Num() / 5; ++I)
			{
				UPointLightComponent* L = NewObject<UPointLightComponent>(this);
				L->SetupAttachment(Pivots[R + 1]);
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas);
				L->SetAttenuationRadius(5000.0f);
				L->SetSourceRadius(60.0f);
				L->SetLightColor(FLinearColor(0.42f, 0.66f, 1.0f));
				L->SetCastShadows(false);
				L->SetVisibility(false);
				L->RegisterComponent();
				AddInstanceComponent(L);
				RingLights.Add(L);
			}
		}
		TArray<FTransform> Places;
		for (int32 I = 0; I < K.Jets.Num(); I += 5)
		{
			double Sum = 0;
			FVector At = FVector::ZeroVector;
			for (int32 J = I; J < I + 5; ++J)
			{
				Places.Add(FFlame::Place({K.Jets[J].At * 100, K.Jets[J].Out, K.Jets[J].Radius * 100}, K.Power[J]));
				const float Value = K.Power[J];
				RingFlames[R]->SetCustomData(J, MakeArrayView(&Value, 1), false);
				Sum += K.Power[J];
				At += (K.Jets[J].At + K.Jets[J].Out * 2.5) * 100 * K.Power[J];
			}
			UPointLightComponent* L = RingLights[Next++];
			L->SetVisibility(Sum > 0.01);
			if (Sum > 0.01)
			{
				L->SetRelativeLocation(At / Sum);
				L->SetIntensity(1200.0 * Sum);
			}
		}
		RingFlames[R]->BatchUpdateInstancesTransforms(0, Places, false, true, true);
	}
}

void AMercatorYard::BreakTank(AMercatorBlocks* Station)
{
	if (Station && Station->Keeper.Rings.Num() > 0)
		Station->Keeper.Rings[0].Break();
}

void AMercatorBlocks::ShowLine(const FCatalogue& Catalogue, int32 Line)
{
	const uint8 Waiting = Catalogue.Waiting(Assembly.bStation);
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

void AMercatorBlocks::Tell() const
{
	for (int32 F = 0; F < Pivots.Num(); ++F)
	{
		TArray<USceneComponent*> On;
		Pivots[F]->GetChildrenComponents(true, On);
		int32 Seen = 0, Many = 0, Lamps = 0;
		for (const USceneComponent* C : On)
		{
			Lamps += C->IsA<ULightComponent>();
			if (const UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(C))
				Seen += I->IsVisible(), Many += I->IsVisible() ? I->GetInstanceCount() : 0;
		}
		UE_LOG(LogMercatorYard, Display, TEXT("FRAME %s %d: %d components, %d visible with %d copies, %d lamps"), *Assembly.Name, F, On.Num(), Seen, Many, Lamps);
	}
}

void AMercatorBlocks::Tick(float DeltaSeconds)
{
	CSV_SCOPED_TIMING_STAT(Mercator, Rings);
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
	// thousands of parts hang on a pivot, so it is turned only when somebody sees it
	Waited += DeltaSeconds;
	// and only when it moves by half a pixel; a ring beside the picture still throws its shadow into it, so it turns a few times in a second
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	const bool bTurn = !(CVarStill.GetValueOnGameThread() & 1) && !IsHidden() && (!bCoarse || Waited > 0.1);
	if (bTurn)
		Waited = 0;
	for (int32 F = 1; F < Pivots.Num(); ++F)
	{
		Angles[F] = FMath::Fmod(Angles[F] + Assembly.Frames[F].TurnsPerMinute * (Keeper.Rings.IsValidIndex(F - 1) ? Keeper.Rings[F - 1].Speed : 1.0) * 6.0 * DeltaSeconds, 360.0);
		if (!bTurn)
			continue;
		const FVector At = Pivots[F]->GetComponentLocation();
		const double Moved = FMath::DegreesToRadians(FMath::Abs(FMath::FindDeltaAngleDegrees(Facing[F], Angles[F]))) * Radii[F];
		const double Away = Pawn ? FMath::Max(0.0, FVector::Dist(At, Pawn->View.Eye()) - Radii[F]) : 0;
		const double Pixel = Pawn ? Pawn->View.PixelAt(Pawn->View.Eye() + FVector(Away, 0, 0)) * 100 : 0;
		if (Moved < Pixel * (Pawn && !Pawn->View.Sees(At, Radii[F] * 1.2) ? 8 : 0.5))
			continue;
		Facing[F] = Angles[F];
		Pivots[F]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Angles[F])));
	}
}

void AMercatorBlocks::SetRingAngle(double Degrees)
{
	for (int32 F = 1; F < Pivots.Num(); ++F)
	{
		Angles[F] = Facing[F] = Degrees;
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
	PrimaryActorTick.bCanEverTick = true;
}

void AMercatorYard::BeginPlay()
{
	Super::BeginPlay();
	Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	const double Unit = AMercatorBlocks::Unit;

	auto Put = [&](const FAssembly& A, const FVector& At, double Yaw, const FString& Facts, bool bTrades = false)
	{
		AMercatorBlocks* B = GetWorld()->SpawnActor<AMercatorBlocks>(At, FRotator(0, Yaw, 0));
		B->Build(Catalogue, A, bTrades);
		if (!bTrades || A.bStation)
			Scenery.Add(B);
		B->Facts = Facts;
		for (const FString& Problem : A.Check(Catalogue))
			UE_LOG(LogMercatorYard, Error, TEXT("%s: %s"), *A.Name, *Problem);
		return B;
	};

	// one of every ship, side by side
	TMap<FString, FAssembly> Ships;
	double X = -Designs.Ships.Num() / 2.0 * 9000, Longest = 0;
	for (const FShipPlan& Plan : Designs.Ships)
	{
		const FAssembly& A = Ships.Add(Plan.Name, Factory.Ship(Plan));
		Longest = FMath::Max(Longest, A.Bounds().GetSize().X * MercatorGrid::Metres);
		Put(A, FVector(X += 9000, -130000, FStrategyCamera::Plane), 90, FString::Printf(TEXT("%d blocks   %d containers   %d engines"), A.Parts.Num(), Plan.Containers, A.Count(Catalogue, TEXT("drive_engine"))));
	}

	Traffic.Catalogue = &Catalogue;
	TArray<FStone> Asteroids;
	TArray<FBox> Around;
	for (int32 I = 0; I < Designs.Stations.Num(); ++I)
	{
		const FStationPlan& Plan = Designs.Stations[I];
		const FAssembly A = Factory.Station(Plan);
		const FVector At = FTraffic::Place(I, A) * 100;
		const int32 Port = Traffic.AddPort(Plan, A, At / 100, Longest);
		const FAssemblyFrame& Ring = A.Frames[1];
		AMercatorBlocks* Built = Put(A, At, 0, FString::Printf(TEXT("%d people   %d blocks   %s, one turn in %.0f seconds   makes %s"), Plan.People, A.Parts.Num(),
			A.Frames.Num() == 2 ? TEXT("1 ring") : *FString::Printf(TEXT("%d rings"), A.Frames.Num() - 1), 60.0 / FMath::Abs(Ring.TurnsPerMinute), *FString::Join(Plan.Makes, TEXT(", "))), true);
		Stations.Add(Built);
		Built->Keeper = FStationKeeper::Make(Catalogue, A, Plan.People);
		Plain.Add(Built->Facts);
		People.Add(Plan.People);

		Built->Dust = Plan.Dust;
		Built->Thick = Plan.Thick;

		Around.Add(FDebris::Around(A, At / 100));
		Asteroids.Add(FDebris::Asteroid(Plan, FVector(At.X / 100 + A.Bounds().GetCenter().X * MercatorGrid::Metres, At.Y / 100, At.Z / 100), I));

		AMercatorMap::FThing& Sign = Rocks.AddDefaulted_GetRef();
		Sign.Name = Plan.AsteroidName;
		Sign.At = Asteroids.Last().At * 100;
		Sign.Asteroid = Plan.AsteroidSize * FDebris::Reach * 2;

		for (int32 S = 0; S < FMath::Min(Plan.Docked.Num(), A.Berths.Num()); ++S)
			if (const FAssembly* Ship = Ships.Find(Plan.Docked[S]))
			{
				const FVoyage& V = Traffic.Ships[Traffic.AddShip(*Ship, Port, S, 4 + 7 * S)];
				FAssembly Named = *Ship;
				Named.Name = V.Name;
				Flying.Add(Put(Named, At + FVector(A.Berths[S].Nose) * Unit, A.Berths[S].Side > 0 ? -90 : 90, FString(), true));
			}
	}
	PutStones(Asteroids, Around);
	Draw();
	for (const AMercatorBlocks* S : Stations)
		S->Tell();
	UE_LOG(LogMercatorYard, Display, TEXT("YARD has %d ships and %d stations"), Designs.Ships.Num(), Designs.Stations.Num());
}

/** The model of the asteroid is 1000 m large, the others 1 m. */
static double Scale(const FStone& S) { return S.Shape == 0 ? S.Size / 1000 : S.Size; }

void AMercatorYard::PutStones(TArray<FStone> Asteroids, TConstArrayView<FBox> Around)
{
	const double Top = FStrategyCamera::Plane / 100;
	TArray<FStone> Below = FDebris::Scatter(Asteroids, Around, Top, FDebris::Many, 7), Above;
	FDebris::Stir(Below, Asteroids, Around, Top, 7);
	for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
		Above = FDebris::Sunward(Asteroids, Around, -Sun->GetActorForwardVector(), Top, 9);
	Below.Append(Asteroids);
	UMaterialInterface* Fading = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RockFading"));
	ensureMsgf(Fading, TEXT("no M_RockFading, run Tools/build.sh yard"));
	for (const bool bUpper : {false, true})
	{
		AActor* Field = GetWorld()->SpawnActor<AActor>();
		if (bUpper)
			Upper = Field;
		USceneComponent* Root = NewObject<USceneComponent>(Field);
		Field->SetRootComponent(Root);
		Root->RegisterComponent();
		for (int32 I = 0; I <= FDebris::Shapes; ++I)
		{
			FHeap Heap;
			Heap.bUpper = bUpper;
			for (const FStone& S : bUpper ? Above : Below)
				if (S.Shape == I)
					Heap.Stones.Add(S);
			if (Heap.Stones.IsEmpty())
				continue;
			const FString Name = I == 0 ? FString(TEXT("asteroid")) : FString::Printf(TEXT("rock_%d"), I);
			UMercatorCopies* C = NewObject<UMercatorCopies>(Field);
			for (const FStone& S : Heap.Stones)
				C->Room = FMath::Max(C->Room, 2 * S.Strays() * 100), Heap.Fast.Add(S.Fastest());
			Heap.Due.Init(0, Heap.Stones.Num());
			C->SetupAttachment(Root);
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Shape(Name));
			if (bUpper && Fading)
				C->SetMaterial(0, Fading);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetNumCustomDataFloats(5);
			C->bAffectDistanceFieldLighting = I == 0;  // thousands of moving ones would cost a lot, and nobody sees a difference
			for (const FStone& S : Heap.Stones)
				Heap.Places.Add(FTransform(S.Faces(0), S.At * 100, FVector(Scale(S))));
			C->AddInstances(Heap.Places, false);
			for (int32 N = 0; N < Heap.Stones.Num(); ++N)
			{
				const FStone& S = Heap.Stones[N];
				const float Data[] = {(float)Scale(S), S.Colour.R, S.Colour.G, S.Colour.B, 1.0f};
				C->SetCustomData(N, Data);
			}
			// the circle on the map is a bit wider than the rock is, seen from above
			for (int32 N = 0; I == 0 && N < Heap.Places.Num() && Rocks.IsValidIndex(N); ++N)
			{
				const FPositionVertexBuffer& Points = C->GetStaticMesh()->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
				double Wide = 0;
				for (uint32 V = 0; Points.GetVertexData() && V < Points.GetNumVertices(); ++V)
					Wide = FMath::Max(Wide, FVector::Dist2D(Heap.Places[N].TransformPosition(FVector(Points.VertexPosition(V))), Rocks[N].At));
				if (Wide > 0)
					Rocks[N].Asteroid = Wide / 100 * 2 * 1.08;
				UE_LOG(LogMercatorYard, Display, TEXT("circle of %s: %.0f m for a rock of %.0f m"), *Rocks[N].Name, Rocks[N].Asteroid, Heap.Stones[N].Size);
			}
			Heap.Seen.Init(1.0f, Heap.Stones.Num());
			C->RegisterComponent();
			Heap.Drawn = C;
			Heaps.Add(MoveTemp(Heap));
		}
	}
}

static TAutoConsoleVariable<float> CVarStones(TEXT("mercator.Stones"), 1.0f, TEXT("How fast stones turn and drift, 0 is not at all"));

void AMercatorYard::DrawStones()
{
	CSV_SCOPED_TIMING_STAT(Mercator, Stones);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	if (!Pawn || CVarStill.GetValueOnGameThread() & 2)
		return;
	const bool bMap = Pawn->View.Distance > FStrategyCamera::Map;
	if (Upper && Upper->IsHidden() != bMap)
		Upper->SetActorHiddenInGame(bMap);
	const double Now = GetWorld()->GetTimeSeconds() * CVarStones.GetValueOnGameThread();
	const FVector Eye = Pawn->View.Eye() / 100, Focus = Pawn->View.Focus / 100;
	for (FHeap& Heap : Heaps)
	{
		if (Heap.Stones[0].Shape == 0)
			continue;
		// on the map stones are smaller than a pixel and nearly black
		if (Heap.Drawn->IsVisible() == bMap)
			Heap.Drawn->SetVisibility(!bMap);
		if (bMap)
			continue;
		for (int32 N = 0; N < Heap.Stones.Num(); ++N)
		{
			const FStone& S = Heap.Stones[N];
			// thousands of stones, but only those move that move by half a pixel; beside the picture only the shadows count
			if (Now >= Heap.Due[N])
			{
				const FVector Old = Heap.Places[N].GetLocation();
				const double Pixels = Pawn->View.PixelAt(Old) * (Pawn->View.Sees(Old, S.Size * 100) ? 0.5 : 4);
				Heap.Due[N] = Now + FMath::Min(0.4, Pixels / FMath::Max(Heap.Fast[N], 0.001));  // the camera can come closer
				Heap.Places[N].SetLocation(S.Where(Now) * 100);
				Heap.Places[N].SetRotation(S.Faces(Now));
				Heap.Drawn->UpdateInstanceTransform(N, Heap.Places[N], false, false, false);
			}
			if (!Heap.bUpper)
				continue;
			const FVector At = Heap.Places[N].GetLocation() / 100;
			const float Seen = FDebris::Seen(At, S.Size, Eye, Focus);
			if (FMath::Abs(Seen - Heap.Seen[N]) > 0.01f || (Seen != Heap.Seen[N] && (Seen == 0 || Seen == 1)))
				Heap.Drawn->SetCustomDataValue(N, 4, Heap.Seen[N] = Seen);
		}
	}
}

AMercatorBlocks* AMercatorYard::OnMap(const APlayerController& Player, const FVector2D& Mouse, double Near) const
{
	AMercatorBlocks* Best = nullptr;
	auto Try = [&](AMercatorBlocks* B, FVector At)
	{
		FVector2D P;
		At.Z = FStrategyCamera::Plane - AMercatorPath::Below;
		if (Player.ProjectWorldLocationToScreen(At, P) && FVector2D::Distance(P, Mouse) < Near)
		{
			Near = FVector2D::Distance(P, Mouse);
			Best = B;
		}
	};
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
		if (Traffic.Ships[I].Stage != EStage::Trading && !Traffic.Ships[I].IsAway())
			Try(Flying[I], Traffic.Ships[I].Flight.Position * 100);
	if (!Best)  // ships are smaller, so they come first
		for (AMercatorBlocks* S : Stations)
			Try(S, S->GetActorTransform().TransformPosition(FVector(S->Bounds.GetCenter().X, 0, 0) * AMercatorBlocks::Unit));
	return Best;
}

void AMercatorYard::DrawMap()
{
	CSV_SCOPED_TIMING_STAT(Mercator, Map);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	if (!Pawn)
		return;
	if (!Map)
		Map = GetWorld()->SpawnActor<AMercatorMap>();
	// everything is black there and smaller than a pixel
	if (const bool bNow = Pawn->View.Distance > 1000000.0; bNow != bFar)
	{
		bFar = bNow;
		for (AActor* A : Scenery)
			A->SetActorHiddenInGame(bFar);
	}
	if (const bool bNow = Pawn->View.Distance > FStrategyCamera::Map * 1.1; bNow != bArrows)
	{
		Smooth(bArrows = bNow);
		for (UInstancedStaticMeshComponent* A : Arms)
			A->SetVisibility(!bArrows);
		for (USceneComponent* C : Carriers)
			C->SetHiddenInGame(bArrows, true);
		for (UInstancedStaticMeshComponent* C : Resting)
			C->SetVisibility(!bArrows);
	}
	for (AMercatorBlocks* S : Stations)
		S->bCoarse = bArrows;
	TArray<AMercatorMap::FThing> Things = Rocks;
	for (int32 I = 0; I < Stations.Num(); ++I)
	{
		const int32 Docked = DockedAt(I);
		const AMercatorBlocks* S = Stations[I];
		Things.Add({S->Assembly.Name, Docked ? FString::Printf(TEXT("%d docked"), Docked) : FString(),
			S->GetActorTransform().TransformPosition(FVector(S->Bounds.GetCenter().X, 0, 0) * AMercatorBlocks::Unit), 0, false, true, Chosen == S});
	}
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
		if (const FVoyage& V = Traffic.Ships[I]; V.Stage != EStage::Trading && V.Stage != EStage::Waiting && !V.IsAway())
			Things.Add({V.Name, FString(), (V.Flight.Position + V.Flight.Velocity * Traffic.Rest) * 100, Heading(V), Moves(V), false, Chosen == Flying[I]});
	Map->Show(Things, Pawn->View);
}

AMercatorBlocks* AMercatorYard::Skip(const FString& Ship, EStage Stage, double More)
{
	const int32 I = Traffic.Ships.IndexOfByPredicate([&](const FVoyage& V) { return V.Name == Ship; });
	if (I == INDEX_NONE || !Traffic.Skip(I, Stage, More))
	{
		UE_LOG(LogMercatorYard, Error, TEXT("%s never comes to stage %d"), *Ship, int32(Stage));
		return nullptr;
	}
	bJumped = true;
	Draw();
	return Flying[I];
}

void AMercatorYard::Smooth(bool bCheap)
{
	IConsoleVariable* Way = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
	if (!Way || bCheap == (Smoothing != INDEX_NONE))
		return;
	const int32 Before = Way->GetInt();
	Way->Set(bCheap ? 2 : Smoothing, ECVF_SetByCode);
	Smoothing = bCheap ? Before : INDEX_NONE;
}

void AMercatorYard::EndPlay(const EEndPlayReason::Type Why)
{
	Smooth(false);  // the editor goes on with it
	Super::EndPlay(Why);
}

void AMercatorYard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	{
		CSV_SCOPED_TIMING_STAT(Mercator, Traffic);
		Traffic.Hour = FGameClock::At(GetWorld()->GetTimeSeconds()).GetHour();
		Traffic.Advance(DeltaSeconds);
	}
	for (int32 I = 0; I < Stations.Num(); ++I)
	{
		// an arm that pushes a ship away pushes the station the other way
		FVector Push = FVector::ZeroVector;
		for (const FVoyage& V : Traffic.Ships)
			if (V.Port == I && (V.Stage == EStage::Pushing || V.Stage == EStage::Pulling))
				Push -= V.Flight.Outside;
		Stations[I]->Keep(DeltaSeconds, Push);
		const FString News = Stations[I]->Keeper.Tell();
		Stations[I]->Facts = News.IsEmpty() ? Plain[I] : News;
	}
	DrawStones();
	Turning = bJumped ? 60 : DeltaSeconds;
	bJumped = false;
	Draw();
}

void AMercatorYard::DrawArms()
{
	CSV_SCOPED_TIMING_STAT(Mercator, Arms);
	static const TCHAR* Names[] = {TEXT("piece_arm_carriage"), TEXT("piece_arm_upper"), TEXT("piece_arm_fore")};
	int32 Next = 0;
	auto Place = [&](const FVector& At, const FVector& Along)
	{
		if (!Arms.IsValidIndex(Next))
		{
			UInstancedStaticMeshComponent* C = Copies(this, RootComponent, Shape(Names[Next % 3]));
			C->RegisterComponent();
			AddInstanceComponent(C);
			C->AddInstance(FTransform::Identity);
			Arms.Add(C);
		}
		Arms[Next++]->SetWorldLocationAndRotation(At * 100, FRotationMatrix::MakeFromZX(FVector::UpVector, Along).ToQuat());
	};
	for (int32 I = 0; I < Traffic.Ports.Num(); ++I)
		for (int32 K = 0; K < Traffic.Ports[I].Berths.Num(); ++K)
		{
			const FPortBerth& B = Traffic.Ports[I].Berths[K];
			// two parts of 14 m: folded they lie side by side along the pier, unfolded they reach the ship
			const FVoyage* Held = B.ArmOut > 0 ? Traffic.Ships.FindByPredicate([&](const FVoyage& V) { return V.Port == I && V.Berth == K; }) : nullptr;
			const FVector Base(B.ArmX, B.ArmBase, B.Nose.Z);
			const double Reach = Held ? B.ArmX - FTraffic::GripAt(*Held).X : 25.0, Soft = FMath::SmoothStep(0.0, 1.0, B.ArmOut);
			const double Long = 14, D = FMath::Min(2 * Long - 0.1, FMath::Lerp(1.6, Reach, Soft)), H = FMath::Sqrt(Long * Long - D * D / 4);
			const FVector Elbow = Base + FVector(-D / 2, B.Side * H, 0), End = Base + FVector(-D, 0, 0);
			Place(Base, FVector::RightVector);
			Place(Base, (Elbow - Base).GetSafeNormal());
			Place(Elbow, (End - Elbow).GetSafeNormal());
		}
}

void AMercatorYard::Hit(const AMercatorBlocks* Ship)
{
	const int32 I = Flying.IndexOfByPredicate([&](const auto& B) { return B == Ship; });
	if (!Ship || !Traffic.Ships.IsValidIndex(I))
		HitText = TEXT("Click a ship first, then X hits it");
	else
	{
		const FVector Way = (FMath::VRand() * FVector(1, 1, 0.5)).GetSafeNormal();
		const double Speed = FMath::FRandRange(0.5, 3.0), Spin = FMath::FRandRange(-0.03, 0.03);
		const bool bHit = Traffic.Hit(I, Way * Speed, Spin);
		for (TActorIterator<AMercatorEars> Ears(GetWorld()); bHit && Ears; ++Ears)
			Ears->Hit(Ship, Speed);
		HitText = bHit ? FString::Printf(TEXT("%s was hit: %.1f m/s and %.1f degrees per second"), *Traffic.Ships[I].Name, Speed, FMath::RadiansToDegrees(FMath::Abs(Spin)))
			: FString::Printf(TEXT("%s is held by the dock or far away"), *Traffic.Ships[I].Name);
	}
	HitUntil = GetWorld()->GetRealTimeSeconds() + 5;
}

bool AMercatorYard::IsShown(int32 I, bool bOnMap) const
{
	static const bool bClean = FParse::Param(FCommandLine::Get(), TEXT("Clean"));
	return Paths > 0 && (bOnMap || !bClean) && (bOnMap || Chosen == Flying[I]);
}

void AMercatorYard::DrawPath(int32 I)
{
	CSV_SCOPED_TIMING_STAT(Mercator, Paths);
	const FVoyage& V = Traffic.Ships[I];
	if (!Ways.IsValidIndex(I))
	{
		Ways.Add(GetWorld()->SpawnActor<AMercatorPath>());
		ShownLeg.Add(0);
		AskedLeg.Add(0);
		Asked.AddDefaulted();
		Drawn.AddDefaulted();
	}
	const bool bFlies = V.Stage != EStage::Trading && !V.IsAway();
	// the autopilot finds its way also after a push, but then it is another way
	const bool bOff = bFlies && ShownLeg[I] == V.Leg && FTraffic::Off(Drawn[I], V) > 5;
	if (bFlies && (AskedLeg[I] != V.Leg || bOff) && !Asked[I].IsValid())
	{
		AskedLeg[I] = V.Leg;
		// a copy, so the game goes on while it is calculated
		Asked[I] = Async(EAsyncExecution::ThreadPool, [World = MakeShared<FTraffic>(Traffic), I]() { return World->Predict(I); });
	}
	if (Asked[I].IsValid() && Asked[I].IsReady())
	{
		const FVector Size = V.Assembly.Bounds().GetSize() * MercatorGrid::Metres;
		Drawn[I] = AskedLeg[I] == V.Leg ? FTraffic::Whole(V, Asked[I].Get()) : Asked[I].Get();
		Ways[I]->Show(Drawn[I], Size.X, Size.Y);
		Asked[I].Reset();
		ShownLeg[I] = AskedLeg[I];
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	const bool bChosen = Chosen == Flying[I], bShow = bFlies && ShownLeg[I] == V.Leg && IsShown(I, Pawn && Pawn->View.Distance > FStrategyCamera::Map * 0.9);
	Ways[I]->SetActorHiddenInGame(!bShow);
	if (bShow && Pawn)
	{
		Ways[I]->Move(V.Flown, bChosen, (V.Flight.Position + V.Flight.Velocity * Traffic.Rest) * 100, Moves(V), Heading(V), Pawn->View);
	}
}

void AMercatorYard::DrawArrows(int32 I)
{
	if (!Arrows.IsValidIndex(I))
		Arrows.Add(GetWorld()->SpawnActor<AMercatorArrows>());
	const FVoyage& V = Traffic.Ships[I];
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	const bool bShow = Pawn && Pawn->View.Distance < FStrategyCamera::Map && V.Stage != EStage::Trading && V.Stage != EStage::Waiting && !V.IsAway() && IsShown(I, false);
	Arrows[I]->SetActorHiddenInGame(!bShow);
	if (!bShow)
		return;
	const FBox Hull = V.Assembly.Bounds();
	FFlight Now = V.Flight;
	Now.Position += Now.Velocity * Traffic.Rest;
	const FVector Middle = Now.Nose(V.Body) + Now.Turned(Hull.GetCenter() * MercatorGrid::Metres);
	// who pushes, and how much it could
	FVector Most = V.Body.Push() / V.Body.Mass;
	FString By[3] = {TEXT("thrusters"), TEXT("thrusters"), TEXT("thrusters")};
	if (!Now.Outside.IsNearlyZero())
	{
		Most = FVector(FTraffic::ArmForce / V.Body.Mass);
		for (FString& B : By)
			B = TEXT("arm");
	}
	else if (V.Stage == EStage::Burning || V.Stage == EStage::Braking)
	{
		Most.X = V.Body.MainForce() / V.Body.Mass;
		By[0] = TEXT("main drive");
	}
	Arrows[I]->Show(Middle * 100, FMath::RadiansToDegrees(Now.Yaw), Hull.GetExtent() * MercatorGrid::Metres, Now.Back(Now.Velocity), Now.Back(Now.Acceleration), Most, By, Pawn->View);
}

void AMercatorYard::Draw()
{
	CSV_SCOPED_TIMING_STAT(Mercator, Draw);
	DrawArms();
	for (int32 I = 0; I < Traffic.Ships.Num() && I < Flying.Num(); ++I)
	{
		DrawPath(I);
		DrawArrows(I);
	}
	DrawMap();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	for (int32 I = 0; I < Traffic.Ports.Num() && !bArrows; ++I)
	{
		for (const FPortBerth& B : Traffic.Ports[I].Berths)
			for (int32 K = 0; K < B.Parts.Num(); ++K)
				Stations[I]->SetCargo(Catalogue, B.Parts[K], B.Goods[K]);
		Stations[I]->ShowCargo(Catalogue);
	}
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
	{
		const FVoyage& V = Traffic.Ships[I];
		AMercatorBlocks* B = Flying[I];
		B->SetActorHiddenInGame(V.IsAway() || bArrows);
		if (V.IsAway())
			continue;
		// a hidden ship: only where it is counts, for the camera that follows it
		if (bArrows && (!Pawn || Pawn->Followed != B) && (GFrameCounter + I) % 16)
			continue;
		FFlight Now = V.Flight;  // a little farther than the last step
		Now.Position += Now.Velocity * Traffic.Rest;
		Now.Yaw += Now.Spin * Traffic.Rest;
		// a ship beside the picture throws only its shadow into it, that does not have to be smooth
		const FVector Nose = Now.Nose(V.Body) * 100;
		if (Pawn && Pawn->Followed != B && !Pawn->View.Sees(Nose, 25000) && (GFrameCounter + I) % 12)
			continue;
		B->SetActorLocationAndRotation(Nose, FRotator(0, FMath::RadiansToDegrees(Now.Yaw), 0));
		if (bArrows)
			continue;
		for (int32 K = 0; K < V.Holds.Num(); ++K)
			B->SetCargo(Catalogue, V.Holds[K], V.Goods[K]);
		B->ShowCargo(Catalogue);
		B->Burn(V.Body, V.Flight.Power, V.Reactor, 1 - FMath::SmoothStep(0.72, 0.98, Traffic.Away(V) / 9000));
		FVector Port;
		const bool bSearches = Traffic.Lights(V, Port);
		B->Search(bSearches, Port * 100, Turning);
		B->Facts = Traffic.Tell(V);
	}
	DrawTugs();
}

bool AMercatorYard::TugAt(int32 Tug, FVector& At) const
{
	const int32 I = Carried.Find(Tug);
	if (Tug == INDEX_NONE || I == INDEX_NONE)
		return false;
	At = Carriers[I]->GetComponentLocation();
	return true;
}

void AMercatorYard::DrawTugs()
{
	CSV_SCOPED_TIMING_STAT(Mercator, Tugs);
	// green is right, red is left, white in the middle, as on the ships
	static const FLinearColor Hues[] = {FLinearColor(1.0f, 0.95f, 0.85f), FLinearColor(0.02f, 1.0f, 0.12f), FLinearColor(1.0f, 0.02f, 0.01f)};
	static const FVector Lamps[] = {FVector(0, 0, 220), FVector(0, 230, 105), FVector(0, -230, 105)};
	const FTransform Body(FVector(0, 0, MercatorGrid::Metres * 100));  // a shape has its origin in the middle of its box
	// two searchlights beside the container; each looks past it on its own side
	constexpr double EyeScale = 0.72;
	auto Eye = [](int32 Side) { return FVector(0, Side * 310, 85); };
	auto Down = [](int32 Side) { return FVector(0, Side * 0.35, -1).GetSafeNormal(); };
	auto Add = [this](USceneComponent* On, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = Copies(this, On, Mesh);
		C->RegisterComponent();
		AddInstanceComponent(C);
		return C;
	};
	if (TugLamps.IsEmpty())
	{
		Resting.Add(Add(RootComponent, Shape(TEXT("base_cargo_tug"))));
		for (const FLinearColor& Hue : Hues)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Beacon")), this);
			M->SetVectorParameterValue(TEXT("Colour"), Hue);
			TugLamps.Add(M);
			Resting.Add_GetRef(Add(RootComponent, Shape(TEXT("piece_tug_lamp"))))->SetMaterial(0, M);
		}
		UMaterialInstanceDynamic* Dark = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_component_glow")), this);
		Dark->SetScalarParameterValue(TEXT("Glow"), 0);
		UInstancedStaticMeshComponent* Heads = Resting.Add_GetRef(Add(RootComponent, Shape(TEXT("piece_searchlight_head"))));
		Heads->SetMaterial(Heads->GetMaterialIndex(TEXT("glow")), Dark);
	}
	const bool bOn = FMath::Frac(GetWorld()->GetTimeSeconds() / 1.5) < 0.2;
	for (UMaterialInstanceDynamic* M : TugLamps)
		M->SetScalarParameterValue(TEXT("On"), bOn ? 1 : 0);
	// Those that are at home are one group. Everything that flies hangs on a pivot of its own, so the engine knows how it moves and draws it sharp.
	TArray<int32> Now;
	for (int32 I = 0; I < Traffic.Tugs.Num(); ++I)
		if (Traffic.Tugs[I].bHome)
			Now.Add(I);
	if (Now != AtHome)
	{
		AtHome = Now;
		for (int32 K = 0; K < Resting.Num(); ++K)
		{
			TArray<FTransform> Places;
			for (int32 I : AtHome)
			{
				const FTransform On(Traffic.Tugs[I].Facing(), Traffic.Tugs[I].Lid() * 100);
				if (K < 4)
					Places.Add((K ? FTransform(Lamps[K - 1]) : Body) * On);
				else
					for (int32 Side : {-1, 1})
						Places.Add(FTransform(FRotationMatrix::MakeFromZ(Down(Side)).ToQuat(), Eye(Side), FVector(EyeScale)) * On);
			}
			Resting[K]->ClearInstances();
			Resting[K]->AddInstances(Places, false, true);
		}
	}
	for (int32 I = 0; I < Carriers.Num(); ++I)
		if (Carried[I] != INDEX_NONE && Traffic.Tugs[Carried[I]].bHome)
		{
			Carried[I] = INDEX_NONE;
			Carriers[I]->SetVisibility(false, true);
		}
	if (bArrows)
		return;
	for (int32 N = 0; N < Traffic.Tugs.Num(); ++N)
	{
		const FTug& Tug = Traffic.Tugs[N];
		if (Tug.bHome)
			continue;
		int32 I = Carried.Find(N);
		const bool bNew = I == INDEX_NONE;
		if (bNew && (I = Carried.Find(INDEX_NONE)) == INDEX_NONE)
		{
			USceneComponent* Pivot = NewObject<USceneComponent>(this);
			Pivot->SetupAttachment(RootComponent);
			Pivot->SetMobility(EComponentMobility::Movable);
			Pivot->RegisterComponent();
			AddInstanceComponent(Pivot);
			MakeBoxes(this, Pivot);  // the first four
			UInstancedStaticMeshComponent* Flames = Add(Pivot, Shape(TEXT("flame")));
			Flames->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flame")));
			Flames->SetCastShadow(false);
			Flames->SetNumCustomDataFloats(1);
			for (const FJet& J : FTug::Jets())
				Flames->AddInstance(FTransform(FQuat::Identity, J.At * 100, FVector(0.001)));
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(Pivot);
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(14.0f);
			L->SetAttenuationRadius(1500.0f);
			L->SetLightColor(Hues[0]);
			L->SetCastShadows(false);
			L->SetRelativeLocation(Lamps[0] + FVector(0, 0, 60));
			L->RegisterComponent();
			AddInstanceComponent(L);
			Add(Pivot, Shape(TEXT("base_cargo_tug")))->AddInstance(Body);
			for (int32 K = 0; K < 3; ++K)
			{
				UInstancedStaticMeshComponent* Lamp = Add(Pivot, Shape(TEXT("piece_tug_lamp")));
				Lamp->SetMaterial(0, TugLamps[K]);
				Lamp->AddInstance(FTransform(Lamps[K]));
			}
			TStaticArray<FBeam, 2>& Eyes = TugBeams.AddDefaulted_GetRef();
			for (int32 K = 0; K < 2; ++K)
			{
				Eyes[K].Make(this, Pivot, Eye(K * 2 - 1), EyeScale, 3500, 90, 13);
				Eyes[K].Search.Set(Down(K * 2 - 1), 75, 35);
			}
			I = Carriers.Add(Pivot);
			Carried.Add(INDEX_NONE);
			Loads.Add(INDEX_NONE);
			Burning.Add(false);
		}
		const TArray<TObjectPtr<USceneComponent>>& On = Carriers[I]->GetAttachChildren();
		if (bNew)
		{
			Carried[I] = N;
			Carriers[I]->SetVisibility(true, true);
			for (FBeam& B : TugBeams[I])
				B.Show(false, B.Search.Axis, 0);
		}
		if (bNew || Tug.Flies() || Carriers[I]->GetComponentLocation() != Tug.Lid() * 100)
		{
			// a little farther than the last step
			const FVector At = Tug.Lid() + (Tug.Flies() ? Tug.Velocity * Traffic.Rest : FVector::ZeroVector);
			const FQuat Facing = Tug.Facing() * FQuat::MakeFromRotationVector(Tug.Flies() ? Tug.Spin * Traffic.Rest : FVector::ZeroVector);
			Carriers[I]->SetWorldLocationAndRotation(At * 100, Facing, false, nullptr, bNew ? ETeleportType::ResetPhysics : ETeleportType::None);
		}
		CastChecked<UPointLightComponent>(On[5])->SetVisibility(bOn);
		// they look at the lid that it goes to, or at the place where its container has to stand; at its place at the container that it holds
		const FVector Goal = Tug.Spot.At - (Tug.Good != INDEX_NONE ? Tug.Spot.Out * 2 * FTug::Half : FVector::ZeroVector);
		for (int32 K = 0; K < 2; ++K)
		{
			FBeam& B = TugBeams[I][K];
			FVector Wanted = Tug.Flies() ? Tug.Facing().UnrotateVector(Goal * 100 - B.Head->GetComponentLocation()).GetSafeNormal() : B.Search.Axis;
			if (const double Past = 0.3; Tug.Good != INDEX_NONE && Wanted.Y * (K * 2 - 1) < Past)  // it must not blind the crew with the light on its own container
			{
				Wanted.Y = 0;
				Wanted = Wanted.GetSafeNormal(UE_SMALL_NUMBER, FVector(0, 0, -1)) * FMath::Sqrt(1 - Past * Past) + FVector(0, (K * 2 - 1) * Past, 0);
			}
			B.Show(true, Wanted, Turning, FVector::Dist(Goal * 100, B.Head->GetComponentLocation()) / 100);
		}
		if (Loads[I] != Tug.Good)
		{
			Loads[I] = Tug.Good;
			TArray<TObjectPtr<UInstancedStaticMeshComponent>> Boxes;
			for (int32 K = 0; K < 4; ++K)
				Boxes.Add(CastChecked<UInstancedStaticMeshComponent>(On[K]));
			TArray<TPair<int32, FTransform>> What;
			if (Tug.Good != INDEX_NONE)
				What.Add({Tug.Good, FTransform(FVector(0, 0, -FTug::Half * 100))});
			ShowBoxes(Catalogue, Boxes, What);
		}
		const bool bBurns = Algo::AnyOf(Tug.Power, [](double P) { return P > 0; });
		if (!bBurns && !Burning[I])
			continue;
		Burning[I] = bBurns;
		UInstancedStaticMeshComponent* Flames = CastChecked<UInstancedStaticMeshComponent>(On[4]);
		TArray<FTransform> Places;
		for (int32 K = 0; K < 16; ++K)
		{
			const FJet& J = FTug::Jets()[K];
			Places.Add(FFlame::Place({J.At * 100, J.Out, J.Radius * 100}, Tug.Power[K]));
			const float Value = Tug.Power[K];
			Flames->SetCustomData(K, MakeArrayView(&Value, 1), false);
		}
		Flames->BatchUpdateInstancesTransforms(0, Places, false, true, true);
	}
}

int32 AMercatorYard::DockedAt(int32 Port) const
{
	int32 N = 0;
	for (const FVoyage& V : Traffic.Ships)
		N += V.Port == Port && (V.Stage == EStage::Trading || V.Stage == EStage::Waiting);
	return N;
}

const FWave* AMercatorYard::Voice(int32 Ship)
{
	const FVoyage& V = Traffic.Ships[Ship];
	if (!V.Talk.bSpeaks || V.Talk.Pieces.IsEmpty())
		return nullptr;
	FVoice& Its = Voices.FindOrAdd(Ship);
	if (Its.Number != V.Talk.Number)
	{
		Its.Number = V.Talk.Number;
		Its.Wave = Async(EAsyncExecution::ThreadPool, [Pieces = V.Talk.Pieces]
		{
			const TSharedPtr<const FMusic, ESPMode::ThreadSafe> Music = FMusic::Join(Pieces);
			return Music ? FWave::Of(*Music) : FWave();
		});
	}
	return Its.Wave.IsReady() ? &Its.Wave.Get() : nullptr;
}

void AMercatorYardHUD::DrawVoice(AMercatorYard& Yard, int32 Ship, const FVector2D& At, double Scale)
{
	const FVoyage& V = Yard.Traffic.Ships[Ship];
	const FWave* Wave = Yard.Voice(Ship);
	// a flat line while the other one thinks about the answer
	const FLinearColor Color = !V.Talk.bSpeaks ? FLinearColor(0.5f, 0.55f, 0.6f) : FTalkBook::Get().Calls[int32(V.Talk.Call)].Who == ESpeaker::Ship ? FLinearColor(0.08f, 0.65f, 1.0f) : FLinearColor(1.0f, 0.45f, 0.06f);
	for (int32 I = 0; I < FWave::Bars; ++I)
	{
		const double High = FMath::Max(2.0, FWave::High * (Wave ? Wave->Bar(I, V.Talk.Gone) : 0)) * Scale;
		DrawRect(Color, At.X + I * 4 * Scale, At.Y - High / 2, 2.5 * Scale, High);
	}
}

TArray<FKeyText> AMercatorYardHUD::Keys() const
{
	TArray<FKeyText> All = Super::Keys();
	All.Append(FKeyMap::Yard());
	return All;
}

FString AMercatorYardHUD::Help() const
{
	const AMercatorPawn* Seen = Cast<AMercatorPawn>(GetOwningPawn());
	if (Seen && Seen->View.Distance > FStrategyCamera::Map)
		return FString::Printf(TEXT("Map: one square is %g km    wheel zoom    click a ship to follow it    C all components    O all keys and settings"), AMercatorMap::Square(Seen->View) / 1000);
	return TEXT("W A S D move    wheel zoom    right button turn    middle button drag    click a ship to follow it    C all components    O all keys and settings");
}

AMercatorHUD::FNews AMercatorYardHUD::News() const
{
	FNews N;
	auto Value = [](const TCHAR* Name) { const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetFloat() : 0.0f; };
	const TActorIterator<AMercatorYard> Yard(GetWorld());
	const TActorIterator<AMercatorEars> Ears(GetWorld());
	const TActorIterator<AMercatorDust> Dust(GetWorld());
	// the place is the station that is nearest to what the camera looks at
	if (const AMercatorPawn* Seen = Cast<AMercatorPawn>(GetOwningPawn()); Yard && Seen)
	{
		int32 Port = INDEX_NONE;
		double Near = TNumericLimits<double>::Max();
		for (int32 I = 0; I < Yard->Traffic.Ports.Num(); ++I)
			if (const double Away = FVector::Dist2D(Yard->Traffic.Ports[I].At, Seen->View.Focus / 100); Away < Near)
			{
				Near = Away;
				Port = I;
			}
		if (Port != INDEX_NONE)
		{
			const FPort& P = Yard->Traffic.Ports[Port];
			const int32 Docked = Yard->DockedAt(Port);
			N.Place = P.Name.ToUpper();
			N.Facts = FString::Printf(TEXT("%d people    %d docks, %d %s docked"), Yard->PeopleOf(Port), P.Berths.Num(), Docked, Docked == 1 ? TEXT("ship") : TEXT("ships"));
			if (Near > 1000)
				N.Facts += FString::Printf(TEXT("    %.1f km away"), Near / 1000);
		}
	}
	if (Ears)
		N.Music = Ears->Song();
	const float Stars = Value(TEXT("mercator.Glow")) > 0 ? Value(TEXT("mercator.Star")) : -1, Hall = Value(TEXT("mercator.Room"));
	const int32 Thick = Dust ? Dust->Thickness() : 0;
	const bool bSound = Ears && Ears->bOn, bWays = Yard && Yard->Paths > 0;
	N.Switches = {
		{TEXT("M"), TEXT("Sound"), bSound ? TEXT("on") : TEXT("off"), bSound},
		{TEXT("R"), TEXT("Echo"), Hall <= 0 ? TEXT("none") : Hall < 1.5f ? TEXT("normal") : TEXT("strong"), Hall > 0},
		{TEXT("G"), TEXT("Stars"), Stars <= 0 ? TEXT("none") : Stars < 0.65f ? TEXT("weak") : TEXT("strong"), Stars > 0},
		{TEXT("F"), TEXT("Dust"), Thick == 0 ? TEXT("normal") : Thick == 1 ? TEXT("thick") : TEXT("none"), Thick < 2},
		{TEXT("P"), TEXT("Ways"), bWays ? TEXT("on") : TEXT("off"), bWays},
		{TEXT("L"), TEXT("Lines"), Line == INDEX_NONE ? TEXT("none") : MercatorLines::Names[Line], Line != INDEX_NONE}};
	N.Switches.Append(Super::News().Switches);
	return N;
}

void AMercatorYardHUD::DrawYard()
{
	Super::DrawHUD();
	const TActorIterator<AMercatorYard> Yard(GetWorld());
	if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::T))
		GetWorldSettings()->SetTimeDilation(FTimeSpeed::Next(GetWorldSettings()->TimeDilation));
	if (PlayerOwner && Yard && PlayerOwner->WasInputKeyJustPressed(EKeys::P))
		Yard->Paths = 1 - Yard->Paths;
	if (Yard)
		Yard->Chosen = Selected;
	AMercatorPawn* const Pawn = Cast<AMercatorPawn>(GetOwningPawn());
	if (const AMercatorBlocks* Ship = Pawn ? Cast<AMercatorBlocks>(Pawn->Followed) : nullptr; Ship && Yard && Yard->IsAway(Ship))
		Pawn->Followed = nullptr;  // too far away to see
	if (PlayerOwner && Yard && PlayerOwner->WasInputKeyJustPressed(EKeys::X))
		Yard->Hit(Selected);
	if (Canvas && Yard && GetWorld()->GetRealTimeSeconds() < Yard->HitUntil)
	{
		FCanvasTextItem Item(FVector2D(Canvas->ClipX / 2, Canvas->ClipY * 0.12), FText::FromString(Yard->HitText), GEngine->GetMediumFont(), FLinearColor(1.0f, 0.75f, 0.1f));
		Item.bCentreX = true;
		Item.Scale = FVector2D(1.5 * FMath::Max(1.0f, Canvas->ClipY / 1080));
		Canvas->DrawItem(Item);
	}
	if (PlayerOwner && Yard && PlayerOwner->WasInputKeyJustPressed(EKeys::B))
		Yard->BreakTank(Selected);
	if (PlayerOwner && Yard && PlayerOwner->WasInputKeyJustPressed(EKeys::L))
	{
		Line = Line + 1 < MercatorLines::Num ? Line + 1 : INDEX_NONE;
		for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
			if (!B->bExhibit)
				B->ShowLine(Yard->Catalogue, Line);
	}
	if (!bShow || !Canvas || !PlayerOwner || !Yard || (bMenu && Page != 1))  // the keyboard and the encyclopedia need the whole picture
		return;
	// what the crew of the selected ship says and hears on the radio. Faster time leaves no time to read it
	if (const int32 Ship = Yard->ShipOf(Selected); Ship != INDEX_NONE && !Film.bOn && GetWorldSettings()->TimeDilation < 1.5f)
		if (const FVoyage& V = Yard->Traffic.Ships[Ship]; V.Talk.bSpeaks && !V.IsAway())
		{
			const float Scale = FMath::Max(0.8f, Canvas->ClipY / 1080.0f);
			const FSlateFontInfo Bold = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(13 * Scale)), Plain = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(13 * Scale));
			const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const FString Who = Yard->Traffic.Speaker(V) + TEXT(":  "), Text = Yard->Traffic.Words(V);
			const FVector2D A(Measure->Measure(Who, Bold)), B(Measure->Measure(Text, Plain)), Pad(12 * Scale, 7 * Scale), Size(A.X + B.X + 2 * Pad.X, A.Y + 2 * Pad.Y);
			const FVector2D At((Canvas->ClipX - Size.X) / 2, Canvas->ClipY - 90 * Scale);
			const bool bShip = FTalkBook::Get().Calls[int32(V.Talk.Call)].Who == ESpeaker::Ship;
			DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.78f), At.X, At.Y, Size.X, Size.Y);
			auto Put = [&](const FString& What, const FSlateFontInfo& Font, double X, const FLinearColor& Color)
			{
				FCanvasTextItem Item(At + Pad + FVector2D(X, 0), FText::FromString(What), Letters, Color);
				Item.SlateFontInfo = Font;
				Canvas->DrawItem(Item);
			};
			Put(Who, Bold, 0, bShip ? FLinearColor(0.08f, 0.65f, 1.0f) : FLinearColor(1.0f, 0.45f, 0.06f));
			Put(Text, Plain, A.X, FLinearColor::White);
		}
	if (Pawn && Pawn->View.Distance > FStrategyCamera::Map)
	{
		// the map has its own names, no labels and no list. Only who talks is shown, above the ship
		const double Big = FMath::Max(0.8f, Canvas->ClipY / 1080.0f);
		const FVector2D Half((FWave::Wide / 2 + 5) * Big, (FWave::High / 2 + 3) * Big), All(Canvas->ClipX, Canvas->ClipY);
		TArray<int32> Talkers;
		TArray<FBox2D> Near, Keep = {Bar.Left, Bar.Right, Bar.Middle};
		Keep.RemoveAll([](const FBox2D& B) { return B.GetSize().X <= 0; });
		for (int32 I = 0; I < Yard->Traffic.Ships.Num(); ++I)
			if (const FVoyage& V = Yard->Traffic.Ships[I]; !V.Talk.IsQuiet() && !V.IsAway())
			{
				const FVector P = Project(FVector(V.Flight.Position.X * 100, V.Flight.Position.Y * 100, FStrategyCamera::Plane - AMercatorPath::Below), false);
				const FVector2D Middle(P.X, P.Y - 30 * Big);
				if (P.Z <= 0 || P.X < 0 || P.Y < 0 || P.X > All.X || P.Y > All.Y || Keep.ContainsByPredicate([&](const FBox2D& B) { return B.IsInside(FVector2D(P)); }))
					continue;
				Talkers.Add(I);
				Near.Add(FBox2D(Middle - Half, Middle + Half));
			}
		const TArray<FBox2D> Free = FLabels::Place(Near, All, 2 * Big, Keep);
		for (int32 I = 0; I < Free.Num(); ++I)
		{
			DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.78f), Free[I].Min.X, Free[I].Min.Y, 2 * Half.X, 2 * Half.Y);
			DrawVoice(**Yard, Talkers[I], FVector2D(Free[I].Min.X + 5 * Big, Free[I].GetCenter().Y), Big);
		}
		FVector2D At;
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton) && PlayerOwner->GetMousePosition(At.X, At.Y) && !OnBar(At))
			if (AMercatorBlocks* Hit = Yard->OnMap(*PlayerOwner, At, 0.02 * Canvas->ClipX))
			{
				Selected = Hit;
				if (!Hit->Assembly.bStation)
					Pawn->Follow(Hit, Hit->Bounds.GetCenter() * AMercatorBlocks::Unit);
			}
		return;
	}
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
		if (B->IsHidden() || B->bExhibit)
			continue;
		if (!Selected && B->Assembly.bStation)
			Selected = *B;
		// the text of a station is above its rings, there it covers no dock
		const double Middle = B->Assembly.bStation ? B->Assembly.Frames.Last().X : B->Bounds.GetCenter().X;
		const FVector Top = B->GetActorTransform().TransformPosition(FVector(Middle, 0, B->Bounds.Max.Z) * AMercatorBlocks::Unit);
		if (FVector::DotProduct(Top - Eye, Look.Vector()) < 100.0)
			continue;
		FVector P = Project(Top, false);
		if (B->Assembly.bStation && (P.X < 0 || P.Y < 110 * Scale || P.X > Screen.X || P.Y > Screen.Y))
			P = Project(B->GetActorTransform().TransformPosition(B->Bounds.GetCenter() * AMercatorBlocks::Unit), false);  // the rings are outside of the picture
		if (P.X < 0 || P.Y < 0 || P.X > Screen.X || P.Y > Screen.Y)
			continue;
		if (Film.bOn && !Film.bNames)
			continue;
		const FVector2D A(Measure->Measure(B->Assembly.Name, Name)), F(Measure->Measure(B->Facts, Small));
		// beside the name of a ship is always space for its radio, so the label does not jump
		const FVector2D Size = FVector2D(FMath::Max(A.X + (Yard->ShipOf(*B) != INDEX_NONE ? (FWave::Wide + 12) * Scale : 0), F.X), A.Y + (B->Facts.IsEmpty() ? 0 : F.Y)) + Pad * 2;
		const FVector2D At(P.X - Size.X / 2, P.Y - Size.Y - 12 * Scale);
		Who.Add(*B);
		Wanted.Add(FBox2D(At, At + Size));
	}

	// everything of the selected one: colour, number and name
	const double Top = (Film.bOn ? 14 : 2 * FStatusBar::Edge + FStatusBar::Height) * Scale;  // below the bar
	FBox2D Panel(ForceInit);
	if (Selected && (!Film.bOn || Film.bList))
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
		const double Row = FMath::Min(19.0 * Scale, (Screen.Y - 160 * Scale) / (Rows + 3)), Width = 250 * Scale;
		Panel = FBox2D(FVector2D(Screen.X - Width - 10 * Scale, Top), FVector2D(Screen.X - 10 * Scale, Top + Row * (Rows + 2.9)));
		DrawRect(Back, Panel.Min.X, Panel.Min.Y, Panel.GetSize().X, Panel.GetSize().Y);
		FVector2D At = Panel.Min + Pad;
		Write(FString::Printf(TEXT("%s: %d blocks"), *Selected->Assembly.Name, Selected->Assembly.Parts.Num()), Name, At, Blue);
		At.Y += Row * 1.3;
		const FFactory::FEnergy Energy = FFactory{Catalogue}.Energy(Selected->Assembly);
		Write(FString::Printf(TEXT("%.0f MW   sun %.0f kW   stored %.0f MWh"), Energy.Reactors / 1000, Energy.Sun, Energy.Stored), Small, At, LineColors[0]);
		At.Y += Row * 1.3;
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
		const FVector2D Size = FVector2D(Measure->Measure(Text, Name)) + Pad * 2, At(10 * Scale, Top);
		LineBox = FBox2D(At, At + Size);
		DrawRect(Back, At.X, At.Y, Size.X, Size.Y);
		DrawRect(Without ? FLinearColor::Red : LineColors[Line], At.X, At.Y, 3 * Scale, Size.Y);
		Write(Text, Name, At + Pad, FLinearColor::White);
	}

	FVector2D Mouse = FVector2D::ZeroVector;
	const bool bMouse = Film.bOn ? Film.bPointer : PlayerOwner->GetMousePosition(Mouse.X, Mouse.Y) && !OnBar(Mouse);
	if (Film.bOn)
		Mouse = Film.Pointer * Screen;
	AMercatorBlocks* Under = nullptr;
	TArray<FBox2D> Keep = {Bar.Left, Bar.Right};
	if (Bar.Middle.GetSize().X > 0)
		Keep.Add(Bar.Middle);
	if (Selected)
		Keep.Add(Panel);
	if (bMenu)
		Keep.Add(MenuBox);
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
		if (const int32 Ship = Yard->ShipOf(Who[I]); Ship != INDEX_NONE && !Yard->Traffic.Ships[Ship].Talk.IsQuiet())
			DrawVoice(**Yard, Ship, FVector2D(Box.Max.X - Pad.X - FWave::Wide * Scale, Box.Min.Y + Pad.Y + Measure->Measure(Who[I]->Assembly.Name, Name).Y / 2), Scale);
		if (bMouse && Box.IsInside(Mouse))
			Under = Who[I];
	}

	// the component under the mouse
	FVector From, Direction;
	if (bMouse && !Under && PlayerOwner->DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, From, Direction))
	{
		double Nearest = TNumericLimits<double>::Max();
		FString Text;
		if (Film.bOn && !Film.bNames)
			for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
				if (!B->IsHidden())
					Who.Add(*B);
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
			if (P.Ballast > 0)
				Text += FString::Printf(TEXT(": %.0f t of water"), P.Ballast);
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
	{
		Selected = Under;
		if (Pawn && !Under->Assembly.bStation)
			Pawn->Follow(Under, Under->Bounds.GetCenter() * AMercatorBlocks::Unit);
	}
}

AMercatorYardMode::AMercatorYardMode()
{
	HUDClass = AMercatorYardHUD::StaticClass();
}

void AMercatorYardMode::BeginPlay()
{
	Super::BeginPlay();
	if (FString Into; FParse::Value(FCommandLine::Get(), TEXT("Film="), Into))
		GetWorld()->SpawnActor<AMercatorFilm>();
	else
		GetWorld()->SpawnActor<AMercatorEars>();
}

TArray<FPlayerShot> AMercatorYardMode::PlayerShots() const
{
	const double Z = FStrategyCamera::Plane;
	// every page of the encyclopedia: -Book=0 the first half, -Book=1 the second
	if (int32 Half = 0; FParse::Value(FCommandLine::Get(), TEXT("Book="), Half))
	{
		TArray<FPlayerShot> Pages;
		const FCatalogue Catalogue = FCatalogue::Load();
		for (int32 I = Half; I < Catalogue.Types.Num(); I += 2)
			Pages.Add({TEXT("Book"), TEXT("e-") + Catalogue.Types[I].Id, FVector(0, 0, Z), 110000, 35, 30, TEXT(""), TEXT("=") + Catalogue.Types[I].Id, 1.2});
		return Pages;
	}
	return {
		// the outer rim of a ring: thrusters and stores
		{TEXT("Rings"), TEXT("g1-rim"), FVector::ZeroVector, 9000, 60, 20, TEXT("Halden")},
		{TEXT("Rings"), TEXT("g2-stores"), FVector::ZeroVector, 16000, 40, 10, TEXT("Halden")},
		{TEXT("Rings"), TEXT("g3-city"), FVector::ZeroVector, 30000, 40, 20, TEXT("Meridian")},
		{TEXT("Rings"), TEXT("g4-outpost"), FVector::ZeroVector, 14000, 50, 15, TEXT("Lantern")},
		// solar panels and batteries
		{TEXT("Energy"), TEXT("p1-panels"), FVector::ZeroVector, 14000, 125, 38, TEXT("Halden")},
		{TEXT("Energy"), TEXT("p2-foot"), FVector::ZeroVector, 4500, 125, 32, TEXT("Halden")},
		{TEXT("Energy"), TEXT("p3-city"), FVector::ZeroVector, 36000, 60, 45, TEXT("Meridian")},
		{TEXT("Ships"), TEXT("p4-hauler"), FVector::ZeroVector, 9000, 60, 40, TEXT("Hauler Heron")},
		// what the glass of a bridge mirrors at the dock, from both sides of its nose
		{TEXT("Glass"), TEXT("q1-bridge"), FVector::ZeroVector, 1000, 65, 24, TEXT("Hauler Heron")},
		{TEXT("Glass"), TEXT("q2-bridge"), FVector::ZeroVector, 1000, 115, 24, TEXT("Hauler Heron")},
		{TEXT("Energy"), TEXT("p5-batteries"), FVector::ZeroVector, 5000, 40, 12, TEXT("Halden")},
		// the wings mirror the sun: exactly at the angle of a mirror, 10 degrees beside it, and from far away
		{TEXT("Light"), TEXT("p6-glint"), FVector::ZeroVector, 14000, 292, 38, TEXT("Halden")},
		{TEXT("Light"), TEXT("p7-beside"), FVector::ZeroVector, 14000, 282, 38, TEXT("Halden")},
		{TEXT("Light"), TEXT("p8-glint-far"), FVector::ZeroVector, 90000, 292, 38, TEXT("Halden")},
		// the asteroid below, and the stones
		{TEXT("Asteroids"), TEXT("r1-above"), FVector(0, 0, Z), 160000, 60, 50, TEXT("Halden")},
		{TEXT("Asteroids"), TEXT("r2-flat"), FVector(0, 0, Z), 150000, 40, 18, TEXT("Halden")},
		{TEXT("Asteroids"), TEXT("r3-city"), FVector(0, 290000, Z), 260000, 120, 35, TEXT("Meridian")},
		{TEXT("Asteroids"), TEXT("r4-stones"), FVector(-60000, 60000, Z - 30000), 40000, 60, 25, TEXT("Halden")},
		{TEXT("Asteroids"), TEXT("r5-outpost"), FVector(0, -260000, Z), 90000, 60, 40, TEXT("Lantern")},
		{TEXT("Asteroids"), TEXT("r6-ground"), FVector(0, 0, Z - 50000), 30000, 60, 35, TEXT("Halden")},
		// shadows of stones wander over the station
		{TEXT("Light"), TEXT("s1-shadows"), FVector(0, 0, Z), 70000, 60, 52, TEXT("Halden")},
		{TEXT("Light"), TEXT("s2-towards-sun"), FVector(0, 0, Z), 120000, 255, 26, TEXT("Halden")},
		// farther and farther away: the map
		{TEXT("TacticalMap"), TEXT("t1-near"), FVector(-60000, 0, Z), 250000, 60, 45, TEXT("Hauler Heron")},
		{TEXT("TacticalMap"), TEXT("t2-map"), FVector(-60000, 30000, Z), 900000, 60, 50, TEXT("Hauler Heron")},
		{TEXT("TacticalMap"), TEXT("t5-zoomed"), FVector(-60000, 30000, Z), 60000, 60, 50, TEXT("Hauler Heron"), FString(), 12.0},
		{TEXT("Traveling"), TEXT("t6-hit"), FVector::ZeroVector, 200000, 60, 50, TEXT("Hauler Heron"), TEXT("X"), 9.0},
		{TEXT("TacticalMap"), TEXT("t3-farther"), FVector(-900000, 0, Z), 2500000, 60, 55, TEXT("Hauler Heron")},
		{TEXT("TacticalMap"), TEXT("t4-farthest"), FVector(-1800000, 0, Z), 9000000, 60, 60, TEXT("Hauler Heron")},
		{TEXT("Stations"), TEXT("y1-all"), FVector(0, 0, Z), 338000, 90, 52, TEXT("Meridian")},
		{TEXT("Stations"), TEXT("y2-town"), FVector(0, 0, Z), 120000, 90, 52, TEXT("Halden")},
		{TEXT("Stations"), TEXT("y3-town-side"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden")},
		{TEXT("Docking"), TEXT("y4-town-docks"), FVector(-14000, 0, Z), 38000, 70, 45, TEXT("Hauler Heron")},
		{TEXT("Stations"), TEXT("y4b-town-stores"), FVector(6000, 0, Z - 2500), 42000, 60, 22, TEXT("Halden")},
		{TEXT("Stations"), TEXT("y5-city"), FVector(0, 290000, Z), 190000, 90, 52, TEXT("Meridian")},
		{TEXT("Stations"), TEXT("y6-outpost"), FVector(0, -260000, Z), 80000, 60, 45, TEXT("Lantern")},
		{TEXT("Ships"), TEXT("y7-ships"), FVector(4500, -136000, Z), 62000, 90, 52, TEXT("Heavy hauler")},
		{TEXT("Ships"), TEXT("y8-hauler"), FVector(0, -135000, Z), 20000, 50, 38, TEXT("Hauler")},
		{TEXT("Ships"), TEXT("y8f-nose"), FVector(0, -130500, Z), 5000, 235, 30, TEXT("Hauler")},
		{TEXT("Ships"), TEXT("y8g-hull"), FVector(-600, -130800, Z), 4200, 50, 32, TEXT("Hauler")},
		{TEXT("Ships"), TEXT("y8h-passengers"), FVector(9000, -131400, Z), 5800, 235, 34, TEXT("Passenger ship")},
		{TEXT("Rings"), TEXT("y8b-ring"), FVector::ZeroVector, 17000, 200, 26, TEXT("Halden"), TEXT("Pause")},
		{TEXT("Rings"), TEXT("y8i-farm"), FVector::ZeroVector, 6500, 70, 30, TEXT("Halden"), TEXT("Pause")},
		{TEXT("Rings"), TEXT("y8j-ring-floor"), FVector::ZeroVector, 14000, 65, 30, TEXT("Halden"), TEXT("Pause")},
		{TEXT("Light"), TEXT("y8c-against-sun"), FVector(-6000, 0, Z), 90000, 265, 26, TEXT("Halden")},
		{TEXT("Light"), TEXT("y8d-side-light"), FVector(-6000, 0, Z), 90000, 180, 26, TEXT("Halden")},
		{TEXT("Light"), TEXT("y8e-shafts"), FVector(-6000, 0, Z), 60000, 292, 12, TEXT("Halden")},
		// the same view from farther and farther away: the dust hides the station
		{TEXT("Light"), TEXT("y12-far"), FVector(0, 0, Z), 250000, 60, 40, TEXT("Halden")},
		{TEXT("Light"), TEXT("y13-farther"), FVector(0, 0, Z), 500000, 60, 40, TEXT("Halden")},
		{TEXT("Light"), TEXT("y9-dark-side"), FVector(0, 0, Z), 110000, 250, 35, TEXT("Halden")},
		// searchlights: a ship on its last curve, one that the arm pulls in, and a tug
		{TEXT("Light"), TEXT("u1-curve"), FVector::ZeroVector, 17000, 60, 40, TEXT("Hauler Heron")},
		{TEXT("Light"), TEXT("u2-port"), FVector::ZeroVector, 8000, 75, 28, TEXT("Hauler Heron")},
		{TEXT("Light"), TEXT("u3-tug"), FVector::ZeroVector, 3000, 40, 30, TEXT("Hauler Heron")},
		// a voyage: time jumps to the stage in Show
		{TEXT("CargoTugs"), TEXT("v1-unloading"), FVector::ZeroVector, 26000, 40, 35, TEXT("Hauler Heron")},
		{TEXT("CargoTugs"), TEXT("v1b-tug"), FVector::ZeroVector, 3200, 40, 30, TEXT("Hauler Heron")},
		{TEXT("CargoTugs"), TEXT("v1c-over-the-pier"), FVector::ZeroVector, 9000, 150, 35, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v2-arm"), FVector::ZeroVector, 20000, 40, 40, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v2a-grapple"), FVector::ZeroVector, 2600, 130, 40, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v2b-undocked"), FVector::ZeroVector, 60000, 60, 42, TEXT("Hauler Heron")},
		{TEXT("Traveling"), TEXT("v2c-way"), FVector(-110000, 20000, Z), 250000, 60, 45, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v3-turning"), FVector::ZeroVector, 22000, 60, 40, TEXT("Hauler Heron")},
		{TEXT("Traveling"), TEXT("v4-reactors"), FVector::ZeroVector, 20000, 30, 30, TEXT("Hauler Heron")},
		{TEXT("Traveling"), TEXT("v5-drive"), FVector::ZeroVector, 26000, 215, 28, TEXT("Hauler Heron")},
		{TEXT("Traveling"), TEXT("v6-gone"), FVector(-170000, 20000, Z), 260000, 165, 25, TEXT("")},
		{TEXT("Traveling"), TEXT("v7-braking"), FVector::ZeroVector, 30000, 130, 28, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("y4c-number"), FVector::ZeroVector, 5000, 90, 50, TEXT("Halden")},
		{TEXT("Docking"), TEXT("y4e-number-two"), FVector::ZeroVector, 5000, 270, 50, TEXT("Halden")},
		{TEXT("Docking"), TEXT("y4d-number-end"), FVector::ZeroVector, 5000, 250, 15, TEXT("Halden")},
		{TEXT("Docking"), TEXT("v7c-radio"), FVector::ZeroVector, 40000, 130, 32, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v7b-arriving"), FVector::ZeroVector, 70000, 130, 32, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v8-docking"), FVector::ZeroVector, 24000, 40, 35, TEXT("Hauler Heron")},
		{TEXT("Docking"), TEXT("v9-heavy"), FVector::ZeroVector, 34000, 60, 34, TEXT("Heavy hauler Albatross")},
		// every one of these presses L once: first power, then water
		{TEXT("Energy"), TEXT("y10-power"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden"), TEXT("L")},
		{TEXT("Energy"), TEXT("y11-water"), FVector(0, -135000, Z), 20000, 50, 38, TEXT("Hauler"), TEXT("L")},
		// all keys, and the settings of the picture
		{TEXT("Menu"), TEXT("k1-keys"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden"), TEXT("O")},
		{TEXT("Menu"), TEXT("k2-picture"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden"), TEXT("O+Tab")},
		{TEXT("Menu"), TEXT("k3-engine"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden"), TEXT("=drive_engine"), 6.0},
		{TEXT("Menu"), TEXT("k4-lamp"), FVector(0, 0, Z), 110000, 35, 30, TEXT("Halden"), TEXT("=position_lamp"), 6.0},
		// the last one, because time stays fast
		{TEXT("Traveling"), TEXT("z1-fast"), FVector(0, 0, Z), 120000, 90, 52, TEXT("Halden"), TEXT("T")},
		// a tank breaks and the thrusters brake the ring; at the end, because the ring stays disturbed for a while
		{TEXT("Rings"), TEXT("g5-braking"), FVector::ZeroVector, 9000, 60, 20, TEXT("Halden")},
		{TEXT("Rings"), TEXT("g6-whole"), FVector::ZeroVector, 62000, 60, 25, TEXT("Halden")},
	};
}

void AMercatorYardMode::Show(const FPlayerShot& Shot, AMercatorPawn& Pawn)
{
	if (APlayerController* Holder = Cast<APlayerController>(Pawn.GetController()))
		Holder->SetPause(false);  // the picture before may have stopped time
	Super::Show(Shot, Pawn);
	const TActorIterator<AMercatorYard> Known(GetWorld());
	if (!Known)
		return;
	const TMap<FString, TPair<EStage, double>> Voyage = {{TEXT("t1-"), {EStage::Backing, 20}}, {TEXT("t2-"), {EStage::Leaving, 30}}, {TEXT("t5-"), {EStage::Leaving, 30}}, {TEXT("t6-"), {EStage::Leaving, 40}}, {TEXT("t3-"), {EStage::Burning, 200}}, {TEXT("v1-"), {EStage::Trading, 60}}, {TEXT("v1b"), {EStage::Trading, 46}}, {TEXT("v1c"), {EStage::Trading, 75}}, {TEXT("u1-"), {EStage::Berthing, 40}}, {TEXT("u2-"), {EStage::Pulling, 4}}, {TEXT("u3-"), {EStage::Trading, 46}}, {TEXT("v2-"), {EStage::Pushing, 12}}, {TEXT("v2a"), {EStage::Pushing, 8}}, {TEXT("v2b"), {EStage::Backing, 15}}, {TEXT("v2c"), {EStage::Backing, 50}}, {TEXT("v3-"), {EStage::Backing, 60}}, {TEXT("v4-"), {EStage::Leaving, 40}},
		{TEXT("v9-"), {EStage::Backing, 50}}, {TEXT("v5-"), {EStage::Burning, 14}}, {TEXT("v6-"), {EStage::Burning, 170}}, {TEXT("v7-"), {EStage::Braking, 160}}, {TEXT("v7b"), {EStage::Arriving, 60}}, {TEXT("v7c"), {EStage::Arriving, 11}}, {TEXT("v8-"), {EStage::Pulling, 8}}};
	if (const TPair<EStage, double>* To = Voyage.Find(Shot.Name.Left(3)))
		for (TActorIterator<AMercatorYard> Yard(GetWorld()); Yard; ++Yard)
			if (AMercatorBlocks* Ship = Yard->Skip(Shot.Follow == TEXT("Heavy hauler Albatross") ? Shot.Follow : FString(TEXT("Hauler Heron")), To->Key, To->Value); Ship && !Shot.Follow.IsEmpty())
			{
				FVector Middle = Ship->Bounds.GetCenter() * AMercatorBlocks::Unit;
				if (Shot.Name == TEXT("v2a-grapple"))
					Middle = Yard->Traffic.Ships[Yard->Traffic.Ships.IndexOfByPredicate([](const FVoyage& V) { return V.Name == TEXT("Hauler Heron"); })].Grip * 100;
				if (Shot.Name.StartsWith(TEXT("u")))
					Middle = FVector(Shot.Name.StartsWith(TEXT("u1")) ? 1500 : 0, 0, 0);  // before its nose
				if (!Shot.Focus.IsZero())
					continue;
				Pawn.View.Set(Ship->GetActorTransform().TransformPosition(Middle), Shot.Distance, Shot.Yaw, Shot.Pitch);
				Pawn.Follow(Ship, Middle);
			}
	// a tug that carries something, nearly standing still
	const bool bClose = Shot.Name.StartsWith(TEXT("v1b")) || Shot.Name.StartsWith(TEXT("u3-"));
	GetWorldSettings()->SetTimeDilation(bClose || Shot.Name.StartsWith(TEXT("v1c")) ? 0.001f : 1.0f);
	// the user: the close picture of a tug shows more without shadows; the game itself keeps them
	static const int32 Shadows = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShadowQuality"))->GetInt();
	IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShadowQuality"))->Set(Shot.Name.StartsWith(TEXT("v1b")) ? 0 : Shadows, ECVF_SetByConsole);
	if (GetWorldSettings()->TimeDilation < 1)
	{
		// the close picture waits for the best moment while the ship is docked: a tug above it that burns its jets and has the sun on its tanks
		FVector ToSun = FVector::UpVector;
		for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
			ToSun = -Sun->GetActorForwardVector();
		auto Worth = [ToSun](const FTraffic& In, const FTug& T)
		{
			const FVoyage& Of = In.Ships[T.Ship];
			if (T.Good == INDEX_NONE || !T.Flies() || Of.Name != TEXT("Hauler Heron") || T.Lid().Z < Of.Flight.Position.Z + 8)
				return -1.0;
			double Sum = 0;
			for (double P : T.Power)
				Sum += P;
			return Sum < 1 ? -1.0 : 2 * FMath::Max(0.0, T.Facing().GetAxisZ() | ToSun) + FMath::Min(Sum, 3.0) / 3;
		};
		if (bClose)
		{
			FTraffic Ahead = Known->Traffic;
			double Best = 0, When = 0;
			for (int32 I = 1; I < 1200; ++I)
			{
				Ahead.Advance(0.25);
				const FVoyage* Of = Ahead.Ships.FindByPredicate([](const FVoyage& V) { return V.Name == TEXT("Hauler Heron"); });
				if (!Of || Of->Stage != EStage::Trading)
					break;
				for (const FTug& T : Ahead.Tugs)
					if (T.Ship != INDEX_NONE && Worth(Ahead, T) > Best)
					{
						Best = Worth(Ahead, T);
						When = I * 0.25;
					}
			}
			for (double Gone = 0; Gone < When; Gone += 0.25)
				Known->Traffic.Advance(0.25);
			Known->bJumped = true;
			UE_LOG(LogMercatorYard, Display, TEXT("CLOSE TUG: %.2f after %.0f s"), Best, When);
		}
		// the one whose jets burn most
		const FTug* Best = nullptr;
		double Most = -100;
		for (const FTug& T : Known->Traffic.Tugs)
			if (T.Good != INDEX_NONE && T.Flies() && Known->Traffic.Ships[T.Ship].Name == TEXT("Hauler Heron"))
			{
				double Sum = bClose ? 100 * Worth(Known->Traffic, T) : 0;
				for (double P : T.Power)
					Sum += P;
				if (Sum > Most)
				{
					Most = Sum;
					Best = &T;
				}
			}
		if (Best)
		{
			// the ship stands still, so the camera follows it beside the tug; and it looks at the side with the tanks
			const FVector At = Best->Lid() * 100, Out = Best->Facing().GetAxisZ();
			const bool bSide = bClose && Out.Z < 0.8;
			Pawn.View.Set(At, Shot.Distance, bSide ? FMath::RadiansToDegrees(FMath::Atan2(-Out.Y, -Out.X)) + 30 : Shot.Yaw, Shot.Pitch);
			if (AActor* const Beside = Pawn.Followed)
				Pawn.Follow(Beside, Beside->GetActorTransform().InverseTransformPosition(At));
		}
	}
	if (Shot.Name == TEXT("t5-zoomed"))
		Pawn.View.WantedDistance = 900000;  // like a player who turns the wheel
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	AMercatorYardHUD* HUD = Player ? Cast<AMercatorYardHUD>(Player->GetHUD()) : nullptr;
	if (HUD && HUD->Line != INDEX_NONE && Shot.Press != TEXT("L"))
	{
		// a picture before has switched the lines on
		HUD->Line = INDEX_NONE;
		for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
			B->ShowLine(Known->Catalogue, INDEX_NONE);
	}
	if (HUD)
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
			if (B->Assembly.Name == Shot.Follow && Shot.Name.StartsWith(TEXT("q")))
				if (const FPart* Bridge = B->Assembly.Parts.FindByPredicate([&](const FPart& P) { return Known->Catalogue.Types[P.Type].Look == TEXT("bridge"); }))
					Pawn.View.Set(B->GetActorTransform().TransformPosition(B->Assembly.Place(*Bridge).GetLocation() * AMercatorBlocks::Unit), Shot.Distance, Shot.Yaw, Shot.Pitch);
			if (B->Assembly.Name == Shot.Follow && Shot.Name.StartsWith(TEXT("p")) && Shot.Name != TEXT("p5-batteries"))
			{
				const FPart* First = B->Assembly.Parts.FindByPredicate([&](const FPart& P) { return P.Type == Known->Catalogue.Find(TEXT("solar_panel")); });
				if (First)
					Pawn.View.Set(B->GetActorTransform().TransformPosition(FVector(First->At.X, First->At.Y > 0 ? 10 : -10, 0) * AMercatorBlocks::Unit), Shot.Distance, Shot.Yaw, Shot.Pitch);
			}
			if (B->Assembly.Name == Shot.Follow && (Shot.Name == TEXT("y4c-number") || Shot.Name == TEXT("y4e-number-two") || Shot.Name == TEXT("y4d-number-end")))
				Pawn.View.Set(B->GetActorTransform().TransformPosition(B->Assembly.Berths[Shot.Name == TEXT("y4e-number-two") ? 1 : 0].Plate * AMercatorBlocks::Unit), Shot.Distance, Shot.Yaw, Shot.Pitch);
			if (B->Assembly.Name == Shot.Follow && Shot.Name == TEXT("p5-batteries"))
			{
				// the first ones in a ring, turned to the side of the camera
				const FPart* First = B->Assembly.Parts.FindByPredicate([&](const FPart& P) { return P.bInRing && P.Type == Known->Catalogue.Find(TEXT("battery")); });
				if (APlayerController* Holder = Cast<APlayerController>(Pawn.GetController()))
					Holder->SetPause(true);
				if (First)
				{
					const FVector At = B->Assembly.Place(*First).GetLocation();
					B->SetRingAngle(180 - FMath::RadiansToDegrees(FMath::Atan2(At.Z, At.Y)));
					Pawn.View.Set(B->GetActorLocation() + FVector(B->Assembly.Frames[First->Frame].X + At.X, -FVector2D(At.Y, At.Z).Size(), 0) * AMercatorBlocks::Unit, Shot.Distance, Shot.Yaw, Shot.Pitch);
				}
			}
			if (B->Assembly.Name == Shot.Follow && Shot.Name.StartsWith(TEXT("g")))
			{
				if (APlayerController* Holder = Cast<APlayerController>(Pawn.GetController()))
					Holder->SetPause(Shot.Name != TEXT("g6-whole"));
				// the end of a spoke on the side of the camera
				const FAssemblyFrame& Ring = B->Assembly.Frames[1];
				const bool bBrakes = Shot.Name == TEXT("g5-braking") || Shot.Name == TEXT("g6-whole");
				if (bBrakes)
				{
					B->Keeper.Rings[0].Break();
					for (int32 I = 0; I < 900 && B->Keeper.Rings[0].State != ERing::Braking; ++I)
						B->Keep(0.1, FVector::ZeroVector);
				}
				B->SetRingAngle(bBrakes ? -1 : Shot.Name == TEXT("g2-stores") ? -20 : 4);
				Pawn.View.Set(B->GetActorLocation() + (Shot.Name == TEXT("g6-whole") ? FVector(Ring.X, 0, 0) : FVector(Ring.X, -(Ring.Ceiling + 12), 0)) * AMercatorBlocks::Unit, Shot.Distance, Shot.Yaw, Shot.Pitch);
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
