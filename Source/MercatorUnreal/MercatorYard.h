#pragma once

#include "CoreMinimal.h"
#include "Debris.h"
#include "Factory.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Async/Future.h"
#include "MercatorGameMode.h"
#include "RingKeeper.h"
#include "Traffic.h"
#include "MercatorPath.h"
#include "Radio.h"
#include "Searchlight.h"
#include "MercatorYard.generated.h"

/** Copies that never move against each other. The engine measures all of them again whenever a ring turns, this one remembers how large they are together. */
UCLASS()
class UMercatorCopies : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& To) const override
	{
		if (Measured != GetInstanceCount())
		{
			Measured = GetInstanceCount();
			Around = Super::CalcBounds(FTransform::Identity);
		}
		return Around.ExpandBy(Room).TransformBy(To);
	}
	/** So many cm the copies move against each other. */
	double Room = 0;

private:
	mutable int32 Measured = INDEX_NONE;
	mutable FBoxSphereBounds Around;
};

/** A searchlight as one sees it: its head turns, and it is a real lamp. */
struct FBeam
{
	TObjectPtr<UInstancedStaticMeshComponent> Head;
	TObjectPtr<class USpotLightComponent> Lamp;
	TObjectPtr<class UMaterialInstanceDynamic> Glass;
	/** The dust in its light. */
	TObjectPtr<UStaticMeshComponent> Dust;
	TObjectPtr<class UMaterialInstanceDynamic> DustLook;
	FLinearColor DustColour = FLinearColor::Black;
	double Reach = 0, Most = 0;
	FSearchlight Search;

	/** Scale: of its head. Metres: so far its light reaches. */
	void Make(AActor* Owner, USceneComponent* On, const FVector& At, double Scale, double Candela, double Metres, double Cone);
	/** Wanted: from the lamp to what it has to light, as its ship or tug sees it. Metres: how far that is, the beam ends there. */
	void Show(bool bOn, const FVector& Wanted, double Seconds, double Metres = 0);
};

/** Draws a ship or a station of the factory: every component is one coloured block, and the rings turn. */
UCLASS()
class MERCATORUNREAL_API AMercatorBlocks : public AActor
{
	GENERATED_BODY()

public:
	AMercatorBlocks();
	virtual void Tick(float DeltaSeconds) override;

	/** With bTrades the containers that ships bring and take can be changed later, and a ship gets flames. */
	void Build(const FCatalogue& Catalogue, const FAssembly& What, bool bTrades = false);
	/** What is at this place now, INDEX_NONE for nothing. Call ShowCargo after all changes. */
	void SetCargo(const FCatalogue& Catalogue, int32 Part, int32 Good);
	void ShowCargo(const FCatalogue& Catalogue);
	/** Jets burn, and radiators glow while the reactors run. Fade makes flames smaller, very far away. */
	void Burn(const FShipBody& Body, TConstArrayView<double> Power, double Reactor, double Fade);
	/** Searchlights look at this place of the world, or are off. */
	void Search(bool bOn, const FVector& At, double Seconds);
	/** A station keeps its rings in balance and itself at its place, and its thrusters burn. Push: from the arms, in kN. */
	void Keep(double Seconds, const FVector& Push);
	FStationKeeper Keeper;
	/** The part under a ray of the world, INDEX_NONE if it hits nothing. */
	int32 Hit(const FVector& From, const FVector& Direction, double& Distance) const;

	FAssembly Assembly;
	/** The lines that arrive at every part. */
	TArray<uint8> Served;
	/** Shows only one line, or everything with INDEX_NONE. */
	/** Writes into the log how much hangs on every ring. */
	void Tell() const;
	void ShowLine(const FCatalogue& Catalogue, int32 Line);
	/** On the map: rings turn ten times in a second and not in every frame, nobody sees a difference, and it costs a lot. */
	bool bCoarse = false;
	/** The second line of its text. A docked ship has none. */
	FString Facts;
	/** Colour of the dust around it and how thick it is, 0 for a ship: it has none of its own. */
	FLinearColor Dust = FLinearColor::White;
	double Thick = 0;
	/** Its position lamps blink. On the sheet of all components they shine all the time. */
	bool bBlinks = true;
	/** It stands in the encyclopedia and not in the world, see AMercatorShowcase. */
	bool bExhibit = false;
	void SetRingAngle(double Degrees);
	double RingAngle() const { return Angles.Num() > 1 ? Angles[1] : 0.0; }
	/** In units. */
	FBox Bounds = FBox(ForceInit);

	/** Centimetres of one unit. */
	static constexpr double Unit = MercatorGrid::Metres * 100.0;

private:
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Drawn;
	/** Components that have a model already, and their blocks, which are only seen when a line is shown. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Models;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Hidden;
	/** The connectors of the rings, their shape is made here. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Wedges;
	/** Everything of one frame hangs on its pivot. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Pivots;
	/** Which of Drawn has a part, and its number there. */
	TArray<FIntPoint> Where;
	TArray<double> Angles;
	/** Flames of the thrusters on every ring, and one light for every thruster. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> RingFlames;
	UPROPERTY()
	TArray<TObjectPtr<class UPointLightComponent>> RingLights;
	/** Position lamps: what shines, and its light. */
	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> Beacons;
	UPROPERTY()
	TArray<TObjectPtr<class UPointLightComponent>> Flashes;
	/** Containers that are changed while the game runs. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Boxes;
	TArray<int32> Loose;
	bool bNewCargo = false;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Flames;
	UPROPERTY()
	TArray<TObjectPtr<class UPointLightComponent>> FlameLights;
	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> Radiators;
	UPROPERTY()
	TArray<TObjectPtr<class URectLightComponent>> HotLights;
	double Hot = -1;
	TArray<FBeam> Beams;
	double Late = 0, Waited = 0;
	/** The angles that the rings are drawn at, and how far the parts of a ring are from its axis. */
	TArray<double> Facing, Radii;
	int32 Lit = -1;
};

/** Builds everything from Data/designs.json when the game starts: the stations with their docked ships, and one of every ship. */
UCLASS()
class MERCATORUNREAL_API AMercatorYard : public AActor
{
	GENERATED_BODY()

public:
	AMercatorYard();
	virtual void Tick(float DeltaSeconds) override;
	FCatalogue Catalogue;
	/** Where ships are and what they do; this actor only draws it. */
	FTraffic Traffic;
	/** Whose way is shown strongly, with texts. */
	TWeakObjectPtr<AMercatorBlocks> Chosen;
	/** The ship is too far away to be anywhere. */
	bool IsAway(const AMercatorBlocks* Ship) const { const int32 I = Flying.IndexOfByKey(Ship); return I != INDEX_NONE && Traffic.Ships[I].IsAway(); }
	/** Its number in the traffic, INDEX_NONE for a station or nothing. */
	int32 ShipOf(const AMercatorBlocks* Ship) const { return Ship ? Flying.IndexOfByKey(Ship) : INDEX_NONE; }
	/** Ships that are at the docks of this station now, and the people who live there. */
	int32 DockedAt(int32 Port) const;
	/** The loudness of what is said now on the radio of this ship. Nothing when nobody speaks, when there is no recording, or while it is still unpacked. */
	const FWave* Voice(int32 Ship);
	int32 PeopleOf(int32 Port) const { return People.IsValidIndex(Port) ? People[Port] : 0; }
	/** On the map: the ship or station whose sign is near this place of the picture. */
	AMercatorBlocks* OnMap(const APlayerController& Player, const FVector2D& Mouse, double Near) const;
	/** Ways and arrows: 1 drawn, 0 not. */
	int32 Paths = 1;
	/** To try out the autopilot: something hits this ship from a random side. */
	void Hit(const AMercatorBlocks* Ship);
	/** What it was, for some seconds. */
	FString HitText;
	double HitUntil = 0;
	/** To try it out: a water tank of this station breaks. */
	void BreakTank(AMercatorBlocks* Station);
	/** For pictures: goes on until a ship is in this stage. */
	AMercatorBlocks* Skip(const FString& Ship, EStage Stage, double More);
	/** Where the lid of this tug is drawn, in cm. False when it rests at home. */
	bool TugAt(int32 Tug, FVector& At) const;
	/** Time has jumped, so the searchlights have had enough time to turn. */
	bool bJumped = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	/** On the map there are only lines and letters: the engine smooths them in the cheap way. */
	void Smooth(bool bCheap);
	int32 Smoothing = INDEX_NONE;

private:
	void Draw();
	/** Seconds that searchlights turn in this frame. */
	double Turning = 0;
	void DrawArms();
	void DrawMap();
	/** The asteroids and everything that floats around them. On the map the asteroids stay, they hide the back of their circles. */
	void PutStones(TArray<FStone> Stones, TConstArrayView<FBox> Around);
	/** Stones turn and drift. The ones towards the sun fade when they are in front of what the camera looks at, their shadows stay. */
	void DrawStones();
	/** One for every shape, first those below the stations, then those towards the sun. */
	struct FHeap
	{
		TObjectPtr<UInstancedStaticMeshComponent> Drawn;
		TArray<FStone> Stones;
		TArray<float> Seen;
		/** The time when every stone has to move again, and how fast it is at most. */
		TArray<double> Due, Fast;
		TArray<FTransform> Places;
		bool bUpper = false;
	};
	TArray<FHeap> Heaps;
	UPROPERTY()
	TObjectPtr<AActor> Upper;
	UPROPERTY()
	TObjectPtr<class AMercatorMap> Map;
	/** What nobody can see from very far away, so it is not drawn. */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> Scenery;
	bool bFar = false;
	/** On the map ships are arrows, so they, the arms and what is carried are not drawn. */
	bool bArrows = false;
	void DrawPath(int32 Ship);
	/** Key P. Near the ships only the chosen one has a way and arrows, the map shows the ways of all. */
	bool IsShown(int32 Ship, bool bOnMap) const;
	/** What is drawn now, to see when something has pushed a ship off its way. */
	TArray<TArray<FPathPoint>> Drawn;
	/** Speed and push of every ship that moves. */
	void DrawArrows(int32 Ship);
	UPROPERTY()
	TArray<TObjectPtr<class AMercatorArrows>> Arrows;
	UPROPERTY()
	TArray<TObjectPtr<class AMercatorPath>> Ways;
	/** The way that is drawn, and the one that is being calculated beside the game. */
	TArray<int32> ShownLeg, AskedLeg;
	TArray<TFuture<TArray<FPathPoint>>> Asked;
	struct FVoice { int32 Number = INDEX_NONE; TFuture<FWave> Wave; };
	TMap<int32, FVoice> Voices;
	/** Carriage, upper arm and fore arm for every berth of every station. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Arms;
	/** The same order as the ships and ports of the traffic. */
	UPROPERTY()
	TArray<TObjectPtr<AMercatorBlocks>> Flying;
	UPROPERTY()
	TArray<TObjectPtr<AMercatorBlocks>> Stations;
	/** Signs of the asteroids for the map. */
	TArray<AMercatorMap::FThing> Rocks;
	/** The second line of the text of a station while nothing happens. */
	TArray<FString> Plain;
	TArray<int32> People;
	/** Cargo tugs that work, each with its container, its flames and its lamps. */
	void DrawTugs();
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Carriers;
	/** Which tug every one of them is, what it shows as its load, and whether it shows flames. INDEX_NONE for none. */
	TArray<int32> Carried, Loads;
	TArray<bool> Burning;
	TArray<TStaticArray<FBeam, 2>> TugBeams;
	/** Those that rest on their docks, and their lamps. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Resting;
	TArray<int32> AtHome;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TugLamps;
};

/** Texts of ships and stations, the name of the component under the mouse, and a list of all components of what was clicked. */
UCLASS()
class MERCATORUNREAL_API AMercatorYardHUD : public AMercatorHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override { DrawYard(); DrawFilm(); }
	void DrawYard();
	/** The moving wave of the radio of this ship, from its left end and its middle line. */
	void DrawVoice(AMercatorYard& Yard, int32 Ship, const FVector2D& At, double Scale);

	UPROPERTY()
	TObjectPtr<AMercatorBlocks> Selected;
	/** The line that is shown, INDEX_NONE for the normal colours. */
	int32 Line = INDEX_NONE;

protected:
	virtual FString Help() const override;
	virtual FNews News() const override;
	virtual TArray<FKeyText> Keys() const override;
};

UCLASS()
class MERCATORUNREAL_API AMercatorYardMode : public AMercatorGameMode
{
	GENERATED_BODY()

public:
	AMercatorYardMode();

protected:
	virtual void BeginPlay() override;
	virtual TArray<FPlayerShot> PlayerShots() const override;
	virtual void Show(const FPlayerShot& Shot, AMercatorPawn& Pawn) override;
};
