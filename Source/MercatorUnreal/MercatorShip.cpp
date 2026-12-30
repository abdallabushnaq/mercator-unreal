#include "MercatorShip.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "LandingGear.h"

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
	static const TCHAR* const PartNames[] = {TEXT("Piston"), TEXT("Foot"), TEXT("BraceFrontUpper"), TEXT("BraceFrontLower"), TEXT("BraceBackUpper"), TEXT("BraceBackLower")};
	PistonJoints.Init(FVector::ZeroVector, 4);
	for (int32 Leg = 0; Leg < 4; ++Leg)
		for (int32 Part = 0; Part < int32(ELegPart::Num); ++Part)
		{
			UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Leg%d%s"), Leg, PartNames[Part]));
			// the foot hangs on the piston, the lower half of a brace on the upper one
			const bool bOnOther = ELegPart(Part) == ELegPart::Foot || ELegPart(Part) == ELegPart::BraceFrontLower || ELegPart(Part) == ELegPart::BraceBackLower;
			C->SetupAttachment(bOnOther ? LegParts.Last().Get() : RootComponent.Get());
			C->SetCollisionProfileName("NoCollision");
			LegParts.Add(C);
		}
	Flames = CreateDefaultSubobject<UInstancedStaticMeshComponent>("Flames");
	Flames->SetupAttachment(RootComponent);
	Flames->SetCastShadow(false);
	Flames->SetCollisionProfileName("NoCollision");
	Flames->SetNumCustomDataFloats(1);
	for (int32 I = 0; I < 4; ++I)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("FlameLight%d"), I));
		Light->SetupAttachment(RootComponent);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetCastShadows(false);
		Light->SetLightColor(FLinearColor(0.45f, 0.68f, 1.0f));
		Light->SetAttenuationRadius(3500.0f);
		Light->SetRelativeLocation(FVector(I & 1 ? 2930 : -2930, I & 2 ? 1900 : -1900, 1320));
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
	R.bLands = Dock != nullptr;
	R.Load = Load;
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
	Load = double(Hold.Places.Num()) / FCargoHold::Size;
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

void AMercatorShip::FreezeAt(double Seconds)
{
	bFrozen = true;
	Clock = Seconds;
}

FString AMercatorShip::Describe() const
{
	FString Text;
	const TCHAR* Between = TEXT("");
	for (int32 Good = 0; Good < MercatorGoods::Num; ++Good)
		if (const int32 N = Hold.Count(Good))
		{
			Text += FString::Printf(TEXT("%s%s %d"), Between, MercatorGoods::Names[Good], N);
			Between = TEXT(", ");
		}
	return Text.IsEmpty() ? FString(TEXT("empty")) : Text;
}

void AMercatorShip::Burn(const FShipRoute::FState& State, float DeltaSeconds)
{
	// Full power is 2.5 m/s^2, and 2.5 degrees/s^2 for turning. The root makes small corrections visible.
	auto Part = [](double Value) { return FMath::Sign(Value) * FMath::Sqrt(FMath::Min(1.0, FMath::Abs(Value))); };
	const FVector A = GetActorQuat().UnrotateVector(State.Acceleration) / 250.0;
	const TArray<float> Wanted = FThrusterControl::Mix(Thrusters, FVector(Part(A.X), Part(A.Y), Part(A.Z)), Part(State.YawAcceleration / 2.5));
	float Lights[4] = {};
	for (int32 I = 0; I < Thrusters.Num(); ++I)
	{
		const FThruster& T = Thrusters[I];
		Power[I] = FMath::FInterpConstantTo(Power[I], Wanted[I], DeltaSeconds, 5.0f);  // valves need a moment
		Flames->UpdateInstanceTransform(I, FFlame::Place(T, Power[I]), false, false, true);
		Flames->SetCustomDataValue(I, 0, Power[I], false);
		Lights[(T.At.X > 0 ? 1 : 0) + (T.At.Y > 0 ? 2 : 0)] += Power[I];
	}
	Flames->MarkRenderStateDirty();
	for (int32 I = 0; I < 4; ++I)
		FlameLights[I]->SetIntensity(Lights[I] * 260.0f);
}

UStaticMeshComponent* AMercatorShip::SetLegPart(int32 Leg, ELegPart Part, UStaticMesh* Mesh, FVector Joint)
{
	const int32 I = Leg * int32(ELegPart::Num) + int32(Part);
	if (!LegParts.IsValidIndex(I) || Part >= ELegPart::Num)
		return nullptr;
	UStaticMeshComponent* C = LegParts[I];
	C->SetStaticMesh(Mesh);
	// parts must be set in their order, a part needs the place of the one it hangs on
	const USceneComponent* On = C->GetAttachParent();
	C->SetRelativeLocation(On == RootComponent ? Joint : Joint - On->GetRelativeLocation());
	if (Part == ELegPart::Piston)
		PistonJoints[Leg] = Joint;
	return C;
}

void AMercatorShip::SetLegs(double Piston)
{
	const double A = FLandingGear::Brace(Piston);
	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		auto Get = [&](ELegPart Part) { return LegParts[Leg * int32(ELegPart::Num) + int32(Part)].Get(); };
		Get(ELegPart::Piston)->SetRelativeLocation(PistonJoints[Leg] + FVector(0, 0, Piston));
		Get(ELegPart::BraceFrontUpper)->SetRelativeRotation(FRotator(A, 0, 0));
		Get(ELegPart::BraceFrontLower)->SetRelativeRotation(FRotator(-2 * A, 0, 0));
		Get(ELegPart::BraceBackUpper)->SetRelativeRotation(FRotator(-A, 0, 0));
		Get(ELegPart::BraceBackLower)->SetRelativeRotation(FRotator(2 * A, 0, 0));
	}
}

void AMercatorShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stops.Num() < 2)
		return;
	if (!bFrozen)
		Clock += DeltaSeconds;
	Load = FMath::FInterpTo(Load, double(Hold.Places.Num()) / FCargoHold::Size, DeltaSeconds, 2.0);
	const FShipRoute::FState State = Route().At(Clock);
	if (!bFrozen)
		Trade(State, DeltaSeconds);
	SetActorLocationAndRotation(State.Position, FRotator(0, State.Yaw, 0));
	Burn(State, DeltaSeconds);
	// the feet stay where they are on the ground, whatever the ship does
	SetLegs(Dock ? FLandingGear::PistonAt(State.Position.Z - Stops[0].Z) : 0.0);
	const bool bNearDock = Dock && FVector::Dist(State.Position, Stops[0]) < 40000.0;
	LandingLight->SetIntensity(bNearDock ? 6000.0f : 0.0f);
}
