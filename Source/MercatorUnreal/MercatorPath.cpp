#include "MercatorPath.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StrategyCamera.h"

namespace
{
	const double PlaneZ = FStrategyCamera::Plane - AMercatorPath::Below;
	FVector OnPlane(const FVector& Metres) { return FVector(Metres.X * 100, Metres.Y * 100, PlaneZ); }

	/** 0 thrusters, 1 main drive, 2 the arm: the colours in M_Path. */
	int32 Kind(EStage S)
	{
		return S == EStage::Burning || S == EStage::Braking ? 1 : S == EStage::Held || S == EStage::Pushing || S == EStage::Letting || S == EStage::Grabbing || S == EStage::Pulling ? 2 : 0;
	}

	UInstancedStaticMeshComponent* Make(AActor* Owner, UMaterialInterface* Look)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner);
		C->SetupAttachment(Owner->GetRootComponent());
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane")));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMaterial(0, Look);
		C->SetNumCustomDataFloats(5);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		return C;
	}

	UMaterialInstanceDynamic* MakeLook(AActor* Owner) { return UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Path")), Owner); }

	UTextRenderComponent* MakeText(AActor* Owner, const TCHAR* Material = TEXT("/Game/Materials/M_PathText"))
	{
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(Owner);
		T->SetupAttachment(Owner->GetRootComponent());
		T->SetMobility(EComponentMobility::Movable);
		T->SetFont(LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/RobotoDistanceField")));
		T->SetTextMaterial(LoadObject<UMaterialInterface>(nullptr, Material));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetCastShadow(false);
		T->RegisterComponent();
		Owner->AddInstanceComponent(T);
		return T;
	}

	void Put(UInstancedStaticMeshComponent* On, const FVector& From, const FVector& To, double Width, double T0, double T1, int32 What)
	{
		const FVector Along = To - From;
		const float Data[] = {(float)T0, (float)T1, (float)What, (float)(Along.Size() / 100), (float)Width};
		const int32 I = On->AddInstance(FTransform(FRotationMatrix::MakeFromXZ(Along.GetSafeNormal(), FVector::UpVector).ToQuat(), (From + To) / 2, FVector(Along.Size() / 100, Width, 1)));
		On->SetCustomData(I, Data, true);
	}

	/** A square sign. Size in metres. */
	void Sign(UInstancedStaticMeshComponent* On, const FVector& At, double Yaw, double Size, int32 What)
	{
		const FVector Half = FRotator(0, Yaw, 0).Vector() * (Size * 50);
		Put(On, At - Half, At + Half, Size, 0, 0, What);
	}

	const TCHAR* Title(EStage S)
	{
		switch (S)
		{
		case EStage::Turning: case EStage::TurningIn: return TEXT("TURN");
		case EStage::Burning: return TEXT("MAIN DRIVE");
		case EStage::Arriving: return TEXT("DRIVE OFF");
		case EStage::Grabbing: return TEXT("ARM");
		case EStage::Trading: return TEXT("DOCKED");
		case EStage::Away: return TEXT("OUT OF SIGHT");
		default: return nullptr;
		}
	}
}

AMercatorPath::AMercatorPath()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

void AMercatorPath::Draw()
{
	Way->ClearInstances();
	for (const FPiece& P : Pieces)
		Put(Way, P.From, P.To, P.Kind < 5 ? Fat : FVector::Dist(P.From, P.To) / 100, P.T0, P.T1, P.Kind);
}

void AMercatorPath::Show(const TArray<FPathPoint>& Points, double Length, double Width)
{
	if (!Way)
	{
		Look = MakeLook(this);
		Way = Make(this, Look);
		Mark = Make(this, Look);
		Height = Make(this, Look);
		const double Ring = FMath::Max(Length, Width) * 1.5;
		Put(Mark, FVector(-Ring * 50, 0, 0), FVector(Ring * 50, 0, 0), Ring, 0, 0, 10);
		Put(Height, FVector(-50, 0, 0), FVector(50, 0, 0), 1, 0, 0, 17);
	}
	Pieces.Reset();
	Fat = 0;  // Move draws it
	Events.Reset();
	Wide = Width + 8;
	SetActorHiddenInGame(Points.Num() < 2);
	if (Points.Num() < 2)
		return;

	int32 From = 0;
	for (int32 I = 1; I < Points.Num(); ++I)
	{
		const bool bNext = Points[I].Stage != Points[I - 1].Stage;
		const FVector A = OnPlane(Points[From].At), B = OnPlane(Points[I].At);
		// long pieces where the way is straight and the speed nearly the same
		const double Long = FVector::Dist(A, B) / 100;
		if (Long > 60 || bNext || I == Points.Num() - 1)
		{
			if (Long > 0.5)
				Pieces.Add({A, B, Points[From].Time, Points[I].Time, Kind(Points[I - 1].Stage)});
			From = I;
		}
		if (bNext && Title(Points[I].Stage))
		{
			// along the way that comes before it, or after it at the beginning
			FVector Along = FVector::ForwardVector;
			for (int32 K = I; K > 0; --K)
				if (const FVector D = B - OnPlane(Points[K].At); D.Size() > 1000)
				{
					Along = D.GetSafeNormal();
					break;
				}
			const FColor Colors[] = {FColor(110, 235, 215), FColor(255, 150, 95), FColor(200, 225, 255)};
			Events.Add({Title(Points[I].Stage), B, Points[I].Time, Along, Colors[Kind(Points[I].Stage)]});
			const bool bTurns = Points[I].Stage == EStage::Turning || Points[I].Stage == EStage::TurningIn;
			const double Ring = bTurns ? Length * 1.25 : Wide * 0.7;
			Events.Last().Aside = (bTurns ? Ring : Wide) * 50;
			if (Kind(Points[I].Stage) != 2 && Points[I].Stage != EStage::Trading)  // the harbour is full enough
				Pieces.Add({B - FVector(Ring * 50, 0, 0), B + FVector(Ring * 50, 0, 0), 0, 0, 5 + Kind(Points[I].Stage)});
		}
	}
	while (Texts.Num() < Events.Num())
	{
		UTextRenderComponent* T = MakeText(this);
		Texts.Add(T);
	}
}

void AMercatorPath::Move(double Now, bool bChosen, const FVector& Ship, double Yaw, const FStrategyCamera& View)
{
	const double Need = FMath::Max(6.0, 10 * View.Pixel());
	if (Fat < Need || Fat > Need * 2.5)
	{
		Fat = Need * 1.5;
		Draw();
	}
	Look->SetScalarParameterValue(TEXT("Now"), Now);
	Look->SetScalarParameterValue(TEXT("Strong"), bChosen ? 1.0f : 0.5f);
	Look->SetScalarParameterValue(TEXT("Near"), 1 - AMercatorMap::Part(View));
	const FVector Foot(Ship.X, Ship.Y, PlaneZ + 20);
	Mark->SetRelativeLocationAndRotation(Foot, FRotator(0, Yaw, 0));
	// a ship that comes flies higher than the plane
	const double High = (Ship.Z - Foot.Z) / 100;
	Height->SetVisibility(High > 40);
	if (High > 40)
	{
		const FVector Side = View.Rotation().Vector().GetSafeNormal2D();
		Height->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(FVector::UpVector, Side).ToQuat(), (Foot + Ship) / 2, FVector(High, 6, 1)));
		const float Data[] = {0, 0, 17, (float)High, 6};
		Height->SetCustomData(0, Data, true);
	}
	const FVector Right = FRotationMatrix(FRotator(0, View.Yaw, 0)).GetScaledAxis(EAxis::Y);
	double LastTime = -1e9;
	for (int32 I = 0; I < Texts.Num(); ++I)
	{
		UTextRenderComponent* T = Texts[I];
		const bool bSeen = bChosen && Events.IsValidIndex(I) && Events[I].Time > Now
			&& (View.Distance < FStrategyCamera::Map || Events[I].At.Size2D() > 10 * AMercatorMap::Letters(View, false));  // else it is on top of the name of the station
		T->SetVisibility(bSeen);
		if (!bSeen)
			continue;
		const FEvent& E = Events[I];
		// it lies on the plane beside the way and can always be read from where the camera is
		const double Size = FMath::Min(FMath::Max(View.Distance * 0.02, 500.0), AMercatorMap::Letters(View, false));
		const bool bBack = (E.Along | Right) < 0;
		const FVector Read = bBack ? -E.Along : E.Along, Up = FVector::CrossProduct(Read, FVector::UpVector);  // up in the text
		const int32 Left = FMath::CeilToInt(E.Time - Now);
		T->SetText(FText::FromString(FString::Printf(TEXT("%s<br>%d:%02d"), *E.Name, Left / 60, Left % 60)));
		T->SetWorldSize(Size);
		T->SetTextRenderColor(FMath::Lerp(FLinearColor(E.Color), FLinearColor(0.75f, 0.85f, 0.9f), float(AMercatorMap::Part(View))).ToFColor(true));
		T->SetWorldLocationAndRotation(E.At - Up * (E.Aside + Size * 1.4) + FVector(0, 0, 30), FRotationMatrix::MakeFromXZ(FVector::UpVector, Up).ToQuat());
	}
}

AMercatorMap::AMercatorMap()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

double AMercatorMap::Part(const FStrategyCamera& View) { return FMath::SmoothStep(FStrategyCamera::Map * 0.85, FStrategyCamera::Map * 1.1, View.Distance); }

double AMercatorMap::Letters(const FStrategyCamera& View, bool bStation)
{
	return FMath::Max((bStation ? 9000.0 : 6000.0) * FMath::Sqrt(View.Distance / FStrategyCamera::Map), (bStation ? 1700 : 1400) * View.Pixel());
}

double AMercatorMap::Square(const FStrategyCamera& View)
{
	for (const double Metres : {500.0, 1000.0, 2000.0, 5000.0, 10000.0})
		if (Metres > 45 * View.Pixel())
			return Metres;
	return 20000;
}

void AMercatorMap::Show(const TArray<FThing>& Things, const FStrategyCamera& View)
{
	if (!Signs)
	{
		Look = MakeLook(this);
		Ground = Make(this, Look);
		Ground->SetTranslucentSortPriority(-10);
		Signs = Make(this, Look);
		Signs->SetTranslucentSortPriority(5);
	}
	const double Seen = Part(View);
	SetActorHiddenInGame(Seen <= 0.01);
	if (Seen <= 0.01)
		return;
	Look->SetScalarParameterValue(TEXT("Strong"), Seen);
	Signs->ClearInstances();
	Ground->ClearInstances();
	const double Wide = 500000;
	Put(Ground, FVector(-Wide * 50, 0, PlaneZ - 100), FVector(Wide * 50, 0, PlaneZ - 100), Wide, Square(View), 0, 30);

	const double Pixel = View.Pixel();
	const FVector Forward = FRotator(0, View.Yaw, 0).Vector(), Right(-Forward.Y, Forward.X, 0);
	int32 Next = 0;
	auto Write = [&](const FString& What, const FVector& At, const FVector& Up, double Size, const FColor& Colour, EHorizTextAligment Side)
	{
		if (Next == Texts.Num())
		{
			Texts.Add(MakeText(this, TEXT("/Game/Materials/M_MapText")));
			Texts.Last()->SetTranslucentSortPriority(10);
			Written.AddDefaulted();
		}
		UTextRenderComponent* T = Texts[Next];
		if (Written[Next] != What)
		{
			Written[Next] = What;
			T->SetText(FText::FromString(What));
		}
		T->SetVisibility(true);
		T->SetHorizontalAlignment(Side);
		T->SetWorldSize(Size);
		T->SetTextRenderColor(Colour.WithAlpha(uint8(Colour.A * Seen)));
		T->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromXZ(FVector::UpVector, Up).ToQuat());
		++Next;
	};

	// no name covers another name or a sign. Places are measured to the right and forward as the camera sees them.
	TArray<FBox2D> Taken;
	auto Seat = [&](const FVector& At) { return FVector2D(At | Right, At | Forward); };
	auto Block = [&](const FVector2D& Middle, const FVector2D& Half) { Taken.Add(FBox2D(Middle - Half, Middle + Half)); };
	auto Advance = [](TCHAR C) { return C == 'I' || C == ' ' || C == '1' ? 0.4 : C == 'M' || C == 'W' ? 0.92 : 0.7; };
	auto Name = [&](const FThing& T, const FVector& At, double Beside, double Size, const FColor& Colour)
	{
		const FString Text = T.Name.ToUpper();
		double Long = 0;
		for (const TCHAR C : Text)
			Long += Advance(C) * Size;
		const FVector2D Half(Long / 2, Size * 0.5);
		const FVector2D Ways[] = {{1, 0}, {-1, 0}, {0, -1}, {0, 1}, {1, -1}, {-1, -1}, {1, 1}, {-1, 1}};
		const int32 Last = Sides.FindRef(T.Name);
		for (int32 I = 0; I < 8; ++I)
		{
			const int32 K = (I + Last) % 8;
			const FVector2D Off = Ways[K] * (FVector2D(Beside, Beside) + Half);
			const FVector2D Middle = Seat(At) + Off;
			const FBox2D Box(Middle - Half, Middle + Half);
			if (Taken.ContainsByPredicate([&](const FBox2D& B) { return B.Intersect(Box); }))
				continue;
			Taken.Add(Box);
			Sides.Add(T.Name, K);
			Write(Text, At + Right * Off.X + Forward * Off.Y, Forward, Size, Colour, EHTA_Center);
			return;
		}
	};
	for (const FThing& T : Things)
	{
		const double Half = T.bStation ? FMath::Max(350.0, 9 * Pixel) * 100 : Pixel * 900;
		Block(Seat(T.At), FVector2D(Half, Half));
	}
	// the chosen thing first, then stations, then ships
	for (int32 Rank = 0; Rank < 3; ++Rank)
		for (const FThing& T : Things)
		{
			if ((T.bChosen ? 0 : T.bStation ? 1 : 2) != Rank)
				continue;
			const double Size = Letters(View, T.bStation);
			const FVector At(T.At.X, T.At.Y, PlaneZ);
			if (!T.bStation)
			{
				const double Arrow = Pixel * (T.bChosen ? 24 : 17);
				Sign(Signs, At, T.Yaw, Arrow, T.bChosen ? 22 : 20);
				Name(T, At, Pixel * 1000, Size, T.bChosen ? FColor(255, 255, 255) : FColor(165, 190, 200, 225));
				continue;
			}
			const double Ring = FMath::Max(700.0, 34 * Pixel);
			Sign(Signs, At, 0, Ring, T.bChosen ? 27 : 25);
			const FColor Colour(205, 220, 225);
			if (Ring < 90 * Pixel)
			{
				Name(T, At, FMath::Max(350.0, 9 * Pixel) * 115, Size, Colour);
				continue;
			}
			// around the ring, below it
			const double Radius = Ring * 50 + Size * 0.75;
			const FString Text = T.Name.ToUpper();
			double Angle = 0;
			for (const TCHAR C : Text)
				Angle -= Advance(C) * 1.6 * Size / Radius / 2;
			for (const TCHAR C : Text)
			{
				const double Step = Advance(C) * 1.6 * Size / Radius;
				const FVector Out = Forward * -FMath::Cos(Angle + Step / 2) + Right * FMath::Sin(Angle + Step / 2);
				Write(FString::Chr(C), At + Out * Radius, -Out, Size, Colour, EHTA_Center);
				Block(Seat(At + Out * Radius), FVector2D(Size, Size) * 0.5);
				Angle += Step;
			}
			if (!T.Below.IsEmpty())
				Write(T.Below, At - Forward * (Radius + Size * 1.1), Forward, Size * 0.5, FColor(170, 190, 215, 220), EHTA_Center);
		}
	for (int32 I = Next; I < Texts.Num(); ++I)
		Texts[I]->SetVisibility(false);
}
