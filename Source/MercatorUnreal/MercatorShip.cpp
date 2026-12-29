#include "MercatorShip.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** Edge of a container in cm. */
	constexpr double Box = 550.0;
}

AMercatorCargoActor::AMercatorCargoActor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	for (int32 Good = 0; Good < MercatorGoods::Num; ++Good)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Boxes%d"), Good));
		C->SetupAttachment(RootComponent);
		C->SetCollisionProfileName("NoCollision");
		Boxes.Add(C);
	}
}

void AMercatorCargoActor::SetLook(int32 Good, UStaticMesh* Mesh, UMaterialInterface* Material)
{
	if (Boxes.IsValidIndex(Good))
	{
		Boxes[Good]->SetStaticMesh(Mesh);
		const int32 Slot = Boxes[Good]->GetMaterialIndex("cargo");
		if (ensureMsgf(Slot != INDEX_NONE, TEXT("a container without a material called cargo")))
			Boxes[Good]->SetMaterial(Slot, Material);
	}
}

void AMercatorCargoActor::Show(int32 Good, const TArray<FTransform>& Places)
{
	UInstancedStaticMeshComponent* C = Boxes[Good];
	// only the difference, so that a container keeps its look while others come and go
	while (C->GetInstanceCount() > Places.Num())
		C->RemoveInstance(C->GetInstanceCount() - 1);
	for (int32 I = 0; I < Places.Num(); ++I)
		if (I < C->GetInstanceCount())
			C->UpdateInstanceTransform(I, Places[I], false, false, true);
		else
			C->AddInstance(Places[I]);
	C->MarkRenderStateDirty();
}

void AMercatorDock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Stock.SetNumZeroed(MercatorGoods::Num);
	Refresh();
}

AMercatorDock::AMercatorDock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 5.0f;
}

void AMercatorDock::BeginPlay()
{
	Super::BeginPlay();
	Usual = Stock;
}

void AMercatorDock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	bool bChanged = false;
	for (int32 Good = 0; Good < Usual.Num(); ++Good)
		if (const int32 Way = FMath::Sign(Usual[Good] - Stock[Good]))
		{
			Stock[Good] += Way;
			bChanged = true;
		}
	if (bChanged)
		Refresh();
}

void AMercatorDock::Refresh()
{
	// every good has its own corner beside the ship: 6 long, 2 deep and as high as needed
	for (int32 Good = 0; Good < MercatorGoods::Num; ++Good)
	{
		const double SideX = Good & 1 ? 1.0 : -1.0;
		const double SideY = Good & 2 ? 1.0 : -1.0;
		TArray<FTransform> Places;
		for (int32 I = 0; I < Stock[Good]; ++I)
			Places.Add(FTransform(FVector(SideX * (450.0 + I % 6 * 600.0), SideY * (2450.0 + I / 6 % 2 * 600.0), I / 12 * Box)));
		Show(Good, Places);
	}
}

AMercatorShip::AMercatorShip()
{
	PrimaryActorTick.bCanEverTick = true;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>("Hull");
	Hull->SetupAttachment(RootComponent);
	Hull->SetCollisionProfileName("NoCollision");
	Flames = CreateDefaultSubobject<UInstancedStaticMeshComponent>("Flames");
	Flames->SetupAttachment(RootComponent);
	Flames->SetCastShadow(false);
	Flames->SetCollisionProfileName("NoCollision");
	Flames->SetNumCustomDataFloats(1);
	for (int32 I = 0; I < 5; ++I)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("FlameLight%d"), I));
		Light->SetupAttachment(RootComponent);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetCastShadows(false);
		Light->SetLightColor(FLinearColor(0.45f, 0.68f, 1.0f));
		Light->SetAttenuationRadius(I == 4 ? 9000.0f : 3500.0f);
		Light->SetRelativeLocation(I == 4 ? FVector(-5200, 0, 1450) : FVector(I & 1 ? 2930 : -2930, I & 2 ? 1900 : -1900, 1320));
		FlameLights.Add(Light);
	}
	LandingLight = CreateDefaultSubobject<USpotLightComponent>("LandingLight");
	LandingLight->SetupAttachment(RootComponent);
	LandingLight->SetIntensityUnits(ELightUnits::Candelas);
	LandingLight->SetIntensity(0.0f);
	LandingLight->SetCastShadows(false);
}

void AMercatorShip::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Hold.Places = Cargo;
	Refresh();
}

FShipRoute AMercatorShip::Route() const
{
	FShipRoute R;
	R.Stops = Stops;
	R.Waits = Waits;
	R.Speed = Speed;
	return R;
}

void AMercatorShip::BeginPlay()
{
	Super::BeginPlay();
	Hold.Places = Cargo;
	Refresh();
	Clock = StartSeconds;
	Power.Init(0.0f, Thrusters.Num());
	Flames->ClearInstances();
	for (const FThruster& T : Thrusters)
		Flames->AddInstance(FFlame::Place(T, 0.0));
	const int32 Slot = Hull->GetMaterialIndex("engine");
	if (Slot != INDEX_NONE)
		EngineGlow = Hull->CreateDynamicMaterialInstance(Slot);
	if (Stops.Num() > 1)
		SetActorRotation(FRotator(0, Route().At(Clock).Yaw, 0));
}

void AMercatorShip::Refresh()
{
	TArray<FTransform> Places[MercatorGoods::Num];
	for (int32 I = 0; I < Hold.Places.Num(); ++I)
	{
		// from the design: 10 columns with 15.3 mm between them for a container of 15 mm, the lower row 3 mm above the ground
		const double X = (68.85 - 15.3 * (I % FCargoHold::Columns)) / 15.0 * Box;
		const double Z = (I < FCargoHold::Columns ? 18.0 : 3.0) / 15.0 * Box;
		if (Hold.Places[I] >= 0 && Hold.Places[I] < MercatorGoods::Num)
			Places[Hold.Places[I]].Add(FTransform(FVector(X, 0, Z)));
	}
	for (int32 Good = 0; Good < MercatorGoods::Num; ++Good)
		Show(Good, Places[Good]);
}

void AMercatorShip::Trade(const FShipRoute::FState& State, double DeltaSeconds)
{
	// far away, where nobody looks, everything is sold and new cargo bought at once
	if (State.Stop == 2 && Dock)
	{
		if (!bTradedFarAway)
		{
			Hold.Places.Init(BringsGood, FMath::Clamp(BringsCount, 0, FCargoHold::Size));
			Refresh();
		}
		bTradedFarAway = true;
		return;
	}
	bTradedFarAway = false;
	if (State.Stop != 0 || !Dock)
	{
		bVisiting = false;
		return;
	}
	if (!bVisiting)
	{
		bVisiting = true;
		Visit = FCargoExchange();
		Visit.Good = BuysGood;
		Visit.Wanted = BuysCount;
		UntilNextMove = 2.0;
	}
	UntilNextMove -= DeltaSeconds;
	if (UntilNextMove <= 0.0 && Visit.Step(Hold, Dock->Stock))
	{
		UntilNextMove += SecondsPerContainer;
		Refresh();
		Dock->Refresh();
		// it does not leave before everything is done
		Clock -= FMath::Max(0.0, 3.0 - State.WaitLeft);
	}
}

FString AMercatorShip::Describe() const
{
	FString Text = FString::Printf(TEXT("%s   %d of %d"), *TraderName, Hold.Places.Num(), FCargoHold::Size);
	const TCHAR* Between = TEXT("   ");
	for (int32 Good = 0; Good < MercatorGoods::Num; ++Good)
		if (const int32 N = Hold.Count(Good))
		{
			Text += FString::Printf(TEXT("%s%s %d"), Between, MercatorGoods::Names[Good], N);
			Between = TEXT(", ");
		}
	return Text;
}

void AMercatorShip::Burn(const FShipRoute::FState& State, float DeltaSeconds)
{
	// Full power is 6 m/s^2 for the big engines, 2.5 m/s^2 for the small ones and 2.5 degrees/s^2 for turning. The root makes small corrections visible.
	auto Part = [](double Value, double Full) { return FMath::Sign(Value) * FMath::Sqrt(FMath::Min(1.0, FMath::Abs(Value) / Full)); };
	const FVector A = GetActorQuat().UnrotateVector(State.Acceleration);
	const TArray<float> Wanted = FThrusterControl::Mix(Thrusters, FVector(Part(A.X, A.X > 0 ? 600.0 : 250.0), Part(A.Y, 250.0), Part(A.Z, 250.0)), Part(State.YawAcceleration, 2.5));
	float Lights[5] = {};
	float Main = 0.0f;
	for (int32 I = 0; I < Thrusters.Num(); ++I)
	{
		const FThruster& T = Thrusters[I];
		// valves need a moment, the big engines longer
		Power[I] = FMath::FInterpConstantTo(Power[I], Wanted[I], DeltaSeconds, T.bMain ? 0.7f : 5.0f);
		const float P = Power[I];
		Flames->UpdateInstanceTransform(I, FFlame::Place(T, P), false, false, true);
		Flames->SetCustomDataValue(I, 0, P, false);
		if (T.bMain)
			Main = FMath::Max(Main, P);
		Lights[T.bMain ? 4 : (T.At.X > 0 ? 1 : 0) + (T.At.Y > 0 ? 2 : 0)] += P;
	}
	Flames->MarkRenderStateDirty();
	for (int32 I = 0; I < 5; ++I)
		FlameLights[I]->SetIntensity(Lights[I] * (I == 4 ? 2500.0f : 260.0f));
	if (EngineGlow)
		EngineGlow->SetScalarParameterValue("Glow", 0.35f + 16.0f * Main);
}

void AMercatorShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stops.Num() < 2)
		return;
	Clock += DeltaSeconds;
	const FShipRoute::FState State = Route().At(Clock);
	Trade(State, DeltaSeconds);
	SetActorLocationAndRotation(State.Position, FRotator(0, State.Yaw, 0));
	Burn(State, DeltaSeconds);
	const bool bNearDock = Dock && FVector::Dist(State.Position, Stops[0]) < 40000.0;
	LandingLight->SetIntensity(bNearDock ? 6000.0f : 0.0f);
}
