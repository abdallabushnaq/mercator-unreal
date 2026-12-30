#include "MercatorYard.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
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
		if (P.Behind != INDEX_NONE)
		{
			const FString& Room = Catalogue.Types[P.Behind].Id;
			// the lamps of the plants are almost as bright as the sun out here, and a little pink
			if (Room == TEXT("greenhouse"))
				return FLinearColor(1.0f, 0.62f, 0.85f, 1.1f);
			// in a third of the homes people sleep or are out
			const uint32 Dice = MurmurFinalize32(Number + 1) % 100;
			if (Room == TEXT("quarters") && Dice < 35)
				return T.Color.CopyWithNewOpacity(0);
			return Dice % 4 ? FLinearColor(1.0f, 0.62f, 0.28f, 1.2f) : FLinearColor(0.75f, 0.85f, 1.0f, 1.0f);
		}
		if (T.Id == TEXT("flood_light"))
			return FLinearColor(1.0f, 0.9f, 0.75f, 12.0f);
		if (T.Id == TEXT("position_lamp"))  // like ships at sea: right is green, left is red
			return A.bStation ? FLinearColor(1, 1, 1, 8) : P.At.Y > 0 ? FLinearColor(0.05f, 1.0f, 0.2f, 12.0f) : FLinearColor(1.0f, 0.04f, 0.02f, 12.0f);
		return T.Color.CopyWithNewOpacity(0);
	}

	const FLinearColor LineColors[] = {FLinearColor(1.0f, 0.75f, 0.05f), FLinearColor(0.03f, 0.25f, 1.0f), FLinearColor(0.35f, 0.95f, 0.75f), FLinearColor(1.0f, 0.28f, 0.02f), FLinearColor(0.7f, 0.3f, 1.0f), FLinearColor(0.1f, 0.8f, 1.0f)};
	static_assert(UE_ARRAY_COUNT(LineColors) == MercatorLines::Num);

	/** One line: bright where it comes from, darker where it runs and where it is used. Red has to have it and does not. */
	FLinearColor LineLook(const FComponentType& T, uint8 Served, int32 Line)
	{
		const uint8 Bit = 1 << Line;
		if ((T.Needs | T.Gives) & ~Served & Bit)
			return FLinearColor(1, 0, 0, 6);
		if (T.Gives & Bit)
			return LineColors[Line].CopyWithNewOpacity(3.0f);
		if (T.Needs & Bit)
			return LineColors[Line].CopyWithNewOpacity(0.45f);
		if (T.Leads & Served & Bit)
			return (LineColors[Line] * 0.3f).CopyWithNewOpacity(0.4f);
		return FLinearColor(0.02f, 0.02f, 0.025f, 0);
	}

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
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	for (int32 F = 0; F < Assembly.Frames.Num(); ++F)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Cube);
		C->SetMaterial(0, BlockMaterial());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetNumCustomDataFloats(4);
		C->SetRelativeLocation(FVector(Assembly.Frames[F].X * Unit, 0, 0));
		C->RegisterComponent();
		AddInstanceComponent(C);
		Drawn.Add(C);

		TArray<FTransform> Places;
		TArray<FLinearColor> Colors;
		for (const FPart& P : Assembly.Parts)
			if (P.Frame == F)
			{
				FTransform T = Assembly.Place(P);
				T.SetLocation(T.GetLocation() * Unit);
				// a small gap shows where one block ends; the cube of the engine is 1 m
				T.SetScale3D(T.GetScale3D() * MercatorGrid::Metres - FVector(0.22));
				Places.Add(T);
				Colors.Add(Look(Catalogue, Assembly, P, Places.Num()));
				if (Catalogue.Types[P.Type].Id == TEXT("flood_light"))
				{
					// the ones on cranes and piers are high and have to reach a ship
					const bool bPier = FMath::Abs(P.At.Y) > 4;
					UPointLightComponent* L = NewObject<UPointLightComponent>(this);
					L->SetupAttachment(RootComponent);
					L->SetMobility(EComponentMobility::Movable);
					L->SetIntensityUnits(ELightUnits::Candelas);
					L->SetIntensity(bPier ? 700.0f : 160.0f);
					L->SetAttenuationRadius(bPier ? 9000.0f : 5000.0f);
					L->SetLightColor(FLinearColor(1.0f, 0.88f, 0.7f));
					L->SetCastShadows(true);  // cheap with MegaLights, see Tools/build_yard.py
					// the ones above the stores shine from the side, the others from above
					L->SetRelativeLocation((FVector(P.At) + (P.At.Z < 0 ? FVector(0.5, P.At.Y > 0 ? 3.5 : -2.5, 0.0) : FVector(0.5, 0.5, 3.0))) * Unit);
					L->RegisterComponent();
					AddInstanceComponent(L);
				}
			}
		C->AddInstances(Places, false);
		for (int32 I = 0; I < Colors.Num(); ++I)
			C->SetCustomData(I, MakeArrayView(&Colors[I].R, 4), false);
		C->MarkRenderStateDirty();
	}
}

void AMercatorBlocks::ShowLine(const FCatalogue& Catalogue, int32 Line)
{
	TArray<int32> Next;
	Next.SetNumZeroed(Drawn.Num());
	for (int32 I = 0; I < Assembly.Parts.Num(); ++I)
	{
		const FPart& P = Assembly.Parts[I];
		const int32 Number = Next[P.Frame]++;  // the order of Build
		const FLinearColor Color = Line == INDEX_NONE ? Look(Catalogue, Assembly, P, Number + 1) : LineLook(Catalogue.Types[P.Type], Served[I], Line);
		Drawn[P.Frame]->SetCustomData(Number, MakeArrayView(&Color.R, 4), false);
	}
	for (UInstancedStaticMeshComponent* C : Drawn)
		C->MarkRenderStateDirty();
}

void AMercatorBlocks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 F = 1; F < Drawn.Num(); ++F)
	{
		Angles[F] = FMath::Fmod(Angles[F] + Assembly.Frames[F].TurnsPerMinute * 6.0 * DeltaSeconds, 360.0);
		Drawn[F]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Angles[F])));
	}
}

void AMercatorBlocks::SetRingAngle(double Degrees)
{
	for (int32 F = 1; F < Drawn.Num(); ++F)
	{
		Angles[F] = Degrees;
		Drawn[F]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Degrees)));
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
		Put(A, At, 0, FString::Printf(TEXT("%d people   %d blocks   %s, one turn in %.0f seconds   makes %s"), Plan.People, A.Parts.Num(),
			A.Frames.Num() == 2 ? TEXT("1 ring") : *FString::Printf(TEXT("%d rings"), A.Frames.Num() - 1), 60.0 / FMath::Abs(Ring.TurnsPerMinute), *FString::Join(Plan.Makes, TEXT(", "))));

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
	return TEXT("W A S D move    wheel zoom    right button turn    middle button drag    mouse shows the component    click lists all of them    Pause stops time    L shows the lines    Home start    H hide");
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
				Write(Catalogue.Types[I].Name, Small, At + FVector2D(62 * Scale, 0), FLinearColor(0.8f, 0.85f, 0.9f));
				At.Y += Row;
				for (int32 G = 0; I == Container && G < Goods.Num(); ++G)  // what is in them
					if (Goods[G] > 0)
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
			Text = Catalogue.Types[P.Type].Name;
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
		{TEXT("y8b-ring"), FVector::ZeroVector, 17000, 200, 26, TEXT("Town"), TEXT("Pause")},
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
			if (B->Assembly.bStation)
				UE_LOG(LogMercatorYard, Display, TEXT("RING %s at %.1f degrees after %.2f seconds"), *B->Assembly.Name, B->RingAngle(), GetWorld()->GetTimeSeconds());
		}
}
