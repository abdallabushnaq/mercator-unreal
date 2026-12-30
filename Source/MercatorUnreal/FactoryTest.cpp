#include "Factory.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFactoryTest, "Mercator.Factory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFactoryTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	if (!TestTrue("there are components and designs", Catalogue.Types.Num() > 40 && Designs.Ships.Num() > 0 && Designs.Stations.Num() > 0))
		return false;

	auto Good = [&](const FAssembly& A)
	{
		const TArray<FString> Problems = A.Check(Catalogue);
		for (int32 I = 0; I < FMath::Min(5, Problems.Num()); ++I)
			AddError(A.Name + TEXT(": ") + Problems[I]);
		TestEqual(A.Name + TEXT(" has no problems"), Problems.Num(), 0);
	};
	auto Kinds = [&](const FAssembly& A) { int32 N = 0; for (int32 C : A.Counts(Catalogue)) N += C > 0; return N; };

	TMap<FString, FAssembly> Ships;
	for (const FShipPlan& Plan : Designs.Ships)
	{
		const FAssembly A = Factory.Ship(Plan);
		Good(A);
		const FVector Size = A.Bounds().GetSize() * MercatorGrid::Metres;
		AddInfo(FString::Printf(TEXT("SHEET %s: %d blocks of %d kinds, %.0f x %.0f x %.0f m, empty %.0f t, water %.0f t in %d tanks, start %.0f t, %d engines, %.3f g"), *A.Name, A.Parts.Num(), Kinds(A),
			Size.X, Size.Y, Size.Z, A.Mass(Catalogue, false), A.Water, A.Count(Catalogue, TEXT("water_tank")), A.Mass(Catalogue, true), A.Count(Catalogue, TEXT("drive_engine")), Factory.Acceleration(A) / 9.81));
		TestEqual("a place for every container", A.Count(Catalogue, TEXT("container_clamp")), Plan.Containers);
		TestTrue("the water fits into the tanks", A.Water <= A.Count(Catalogue, TEXT("water_tank")) * FFactory::WaterInTank);
		TestTrue("it is strong enough", Factory.Acceleration(A) > 0.13);
		TestTrue("not wider than a berth", A.Bounds().GetSize().Y <= 2 * FFactory::HalfShip);
		Ships.Add(Plan.Name, A);
	}

	for (const FStationPlan& Plan : Designs.Stations)
	{
		const FAssembly A = Factory.Station(Plan);
		Good(A);
		const FAssemblyFrame& Ring = A.Frames[1];
		const double Radius = (Ring.Ceiling + FFactory::RingFloors * MercatorGrid::Cell) * MercatorGrid::Metres;
		AddInfo(FString::Printf(TEXT("SHEET %s: %d people, %d blocks of %d kinds, %.0f m long, %d rings with %.0f m radius and %d spokes, %.0f%% filled, %.1f turns per minute, %.2f g"), *A.Name, Plan.People, A.Parts.Num(), Kinds(A),
			A.Bounds().GetSize().X * MercatorGrid::Metres, A.Frames.Num() - 1, Radius, Ring.Spokes.Num(),
			100.0 * A.Count(Catalogue, TEXT("passage")) / FFactory::RingFloors / (Ring.Slots * (A.Frames.Num() - 1)), Ring.TurnsPerMinute, Ring.Gravity));
		TestTrue("a bed for everybody", A.Count(Catalogue, TEXT("quarters")) * 4 >= Plan.People);
		TestTrue("every home has a window", A.Count(Catalogue, TEXT("window")) >= A.Count(Catalogue, TEXT("quarters")) + A.Count(Catalogue, TEXT("greenhouse")));
		TestTrue("there is space to grow", A.Count(Catalogue, TEXT("passage")) <= FFactory::RingFloors * FFactory::RingFilled * Ring.Slots * (A.Frames.Num() - 1));
		TestEqual("all berths", A.Berths.Num(), Plan.Berths);
		const FStores Stores = Factory.Stores(Plan);
		FString List;
		for (int32 G = 0; G < Catalogue.Goods.Num(); ++G)
			if (Stores.Sale[G] + Stores.Own[G] > 0)
				List += FString::Printf(TEXT("  %s %d + %d"), *Catalogue.Goods[G].Name, Stores.Sale[G], Stores.Own[G]);
		AddInfo(FString::Printf(TEXT("STORES %s: %d containers (for sale + own):%s; %d + %d water tanks, %d places"), *A.Name, Stores.Containers(), *List, Stores.PeopleTanks, Stores.ShipTanks, A.Count(Catalogue, TEXT("container_clamp"))));
		TestEqual("every container of the stores is there", A.Count(Catalogue, TEXT("container")), Stores.Containers());
		TestEqual("all water tanks", A.Count(Catalogue, TEXT("water_tank")), Stores.PeopleTanks + Stores.ShipTanks);
		TestTrue("food for 90 days at 2 kg a day", Stores.Own[0] * 45000.0 >= Plan.People * 2.0 * FFactory::Reserve);
		TestTrue("a hauler can fill its tanks at every berth", FFactory::TanksPerBerth * FFactory::WaterInTank >= Ships.FindChecked(TEXT("Hauler")).Water);
		TestTrue("space for deliveries", A.Count(Catalogue, TEXT("container_clamp")) >= Stores.Containers() + 1);
		for (int32 F = 1; F < A.Frames.Num(); ++F)
			TestTrue("not too fast, and the right weight", FMath::Abs(A.Frames[F].TurnsPerMinute) <= FFactory::FastestRing + 0.001 && FMath::IsNearlyEqual(A.Frames[F].Gravity, FFactory::RingWeight, 0.01));

		// neighbours in the ring do not cut into each other: the ceiling is the narrowest place
		TestTrue("slots are wide enough", 2 * Ring.Ceiling * FMath::Tan(UE_DOUBLE_PI / Ring.Slots) >= 4.0);

		// every ship fits into every berth, without touching station or neighbour
		TSet<FIntVector> Taken;
		auto Fill = [&](const FIntVector& At, const FIntVector& Size, bool bShip)
		{
			for (int32 X = 0; X < Size.X; ++X)
				for (int32 Y = 0; Y < Size.Y; ++Y)
					for (int32 Z = 0; Z < Size.Z; ++Z)
					{
						bool bAlready = false;
						Taken.Add(At + FIntVector(X, Y, Z), &bAlready);
						if (bAlready && bShip)
							return false;
					}
			return true;
		};
		for (const FPart& P : A.Parts)
			if (P.Frame == 0)
				Fill(P.At, P.Size, false);
		const FAssembly& Widest = Ships.FindChecked(TEXT("Heavy hauler"));
		bool bFree = true;
		for (const FAssembly::FBerth& B : A.Berths)
			for (const FPart& P : Widest.Parts)
			{
				// the nose looks to the spine: X of the ship is -Y of the station on the right side
				const FIntVector At(B.Side > 0 ? P.At.Y : -P.At.Y - P.Size.Y, B.Side > 0 ? -P.At.X - P.Size.X : P.At.X, P.At.Z);
				bFree &= Fill(B.Nose + At, FIntVector(P.Size.Y, P.Size.X, P.Size.Z), true);
			}
		TestTrue("the largest ship fits into all berths", bFree);
	}

	// more to do needs more components
	FShipPlan Small{TEXT("Small"), 8, 2, 0, {8}}, Large{TEXT("Large"), 40, 2, 0, {40}};
	TestTrue("more cargo, more engines", Factory.Ship(Large).Count(Catalogue, TEXT("drive_engine")) > Factory.Ship(Small).Count(Catalogue, TEXT("drive_engine")));

	// many different plans, not only the ones that are shown
	for (int32 I = 0; I < 40; ++I)
	{
		FShipPlan P;
		P.Containers = 4 + I * 3 / 2 * 2;
		P.Crew = 1 + I % 7;
		P.Passengers = I % 5 * 25;
		P.Cargo = {P.Containers};
		P.Name = FString::Printf(TEXT("Ship %d containers, %d people"), P.Containers, P.Crew + P.Passengers);
		Good(Factory.Ship(P));
	}
	for (int32 I = 0; I < 12; ++I)
	{
		FStationPlan P;
		P.People = 60 + I * I * 45;
		P.Food = I % 4 * 0.5;
		P.Berths = 1 + I % 9;
		P.bIce = I % 2 == 0;
		P.Makes = {Catalogue.Goods[I % Catalogue.Goods.Num()].Name};
		P.Name = FString::Printf(TEXT("Station for %d"), P.People);
		Good(Factory.Station(P));
	}

	// the check finds mistakes
	const FAssembly Right = Factory.Ship(Designs.Ships[0]);
	FAssembly Wrong = Right;
	Wrong.Add(Catalogue, TEXT("beam"), Wrong.Parts[0].At);
	TestTrue("one inside of another", Wrong.Check(Catalogue).Num() > 0);
	Wrong = Right;
	Wrong.Add(Catalogue, TEXT("beam"), FIntVector(50, 50, 50));
	TestTrue("one that touches nothing", Wrong.Check(Catalogue).ContainsByPredicate([](const FString& S) { return S.Contains(TEXT("touches nothing")); }));
	Wrong = Right;
	const int32 Bridge = Catalogue.Find(TEXT("bridge"));
	Wrong.Parts.RemoveAll([&](const FPart& P) { return P.Type == Bridge; });
	TestTrue("a ship without a bridge", Wrong.Check(Catalogue).ContainsByPredicate([](const FString& S) { return S.StartsWith(TEXT("Bridge")); }));

	// the lines run through the beams: without the beam in the shield the engines get no water, but the ship still hangs together
	Wrong = Right;
	const int32 Shield = Catalogue.Find(TEXT("radiation_shield")), Beam = Catalogue.Find(TEXT("beam"));
	const int32 Before = Wrong.Parts.FindByPredicate([&](const FPart& P) { return P.Type == Shield; })->At.X;
	Wrong.Parts.RemoveAll([&](const FPart& P) { return P.Type == Beam && P.At.X <= Before && P.At.X + P.Size.X > Before; });
	TestTrue("a cut line", Wrong.Check(Catalogue).ContainsByPredicate([](const FString& S) { return S.StartsWith(TEXT("Drive engine")) && S.Contains(TEXT("has no line for")) && S.Contains(TEXT("water")); }));

	// the mouse finds the component under it, also in a ring that has turned
	const int32 First = Right.Hit(FVector(100, 0, 0), FVector(-1, 0, 0), {});
	TestEqual("from the front it is the docking port", First, 0);
	const FAssembly Town = Factory.Station(Designs.Stations[0]);
	const int32 InRing = Town.Parts.IndexOfByPredicate([](const FPart& P) { return P.bInRing; });
	const FTransform At = Town.Place(Town.Parts[InRing]);
	const FQuat Quarter(FVector::ForwardVector, UE_DOUBLE_HALF_PI);
	const FVector Outside = Quarter.RotateVector(At.GetLocation() + At.GetLocation().GetSafeNormal() * 0 + FVector(0, At.GetLocation().Y, At.GetLocation().Z).GetSafeNormal() * 400) + FVector(Town.Frames[1].X, 0, 0);
	const FVector Inwards = -FVector(0, Outside.Y, Outside.Z).GetSafeNormal();
	TestEqual("a turned ring", Town.Hit(Outside, Inwards, {0.0, 90.0}), InRing);
	return true;
}

#endif
