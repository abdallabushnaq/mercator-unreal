#include "Misc/AutomationTest.h"
#include "Traffic.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlightTest, "Mercator.Flight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlightTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	for (const FShipPlan& Plan : Designs.Ships)
	{
		const FAssembly Ship = Factory.Ship(Plan);
		for (const FPart& P : Ship.Parts)
			if (P.Type == Catalogue.Find(TEXT("grapple_fixture")))
				TestFalse(Plan.Name + " has nothing in the way of the arm", Ship.Parts.ContainsByPredicate([&](const FPart& O)
					{ return &O != &P && O.At.X < P.At.X + 3 && O.At.X + O.Size.X > P.At.X - 1 && O.At.Z < 2 && O.At.Z + O.Size.Z > -2 && (P.At.Y > 0 ? O.At.Y > P.At.Y : O.At.Y + O.Size.Y <= P.At.Y); }));
		TestEqual(Plan.Name + " can be held on both sides", Ship.Count(Catalogue, TEXT("grapple_fixture")), 2);
		TArray<int32> Holds, Goods;
		for (int32 I = 0; I < Ship.Parts.Num(); ++I)
			if (Ship.Parts[I].Good != INDEX_NONE)
			{
				Holds.Add(I);
				Goods.Add(Ship.Parts[I].Good);
			}
		const FShipBody Full = FShipBody::Make(Catalogue, Ship, Holds, Goods, Ship.Water);
		TestTrue(Plan.Name + " weighs what the factory says", FMath::Abs(Full.Mass - Ship.Mass(Catalogue, true)) < 0.5);
		TestTrue(Plan.Name + " has the centre that the factory says", Full.Centre.Equals(Ship.Balance(Catalogue, 0, true) * MercatorGrid::Metres, 0.01));
		TArray<int32> Nothing;
		Nothing.Init(INDEX_NONE, Goods.Num());
		const FShipBody Light = FShipBody::Make(Catalogue, Ship, Holds, Nothing, 0);
		TestTrue(Plan.Name + " is lighter without cargo and water", Light.Mass < Full.Mass - Goods.Num() * 49);
		UE_LOG(LogTemp, Display, TEXT("SHIP %s: %.0f to %.0f t, thrusters %s kN, turns with %.3f degrees/s2, main drive %.3f m/s2"), *Plan.Name, Light.Mass, Full.Mass,
			*Full.Push().ToCompactString(), FMath::RadiansToDegrees(Full.Twist() / Full.Inertia), Full.MainForce() / Full.Mass);

		// every wish is fulfilled, without rolling or pitching
		for (const FShipBody* B : {&Full, &Light})
			for (int32 K = 0; K < 8; ++K)
			{
				FVector Force = FVector::ZeroVector, Got, Torque;
				if (K < 6)
					Force[K / 2] = B->Push()[K / 2] * (K % 2 ? 0.7 : -0.7);
				const double Turn = K < 6 ? 0 : B->Twist() * (K % 2 ? 0.7 : -0.7);
				B->Sum(B->Mix(Force, Turn), Got, Torque);
				const TArray<double> Power = B->Mix(Force, Turn);
				for (int32 J = 0; J < Power.Num(); J += 5)  // the five bells of a block: X, -X, Y, -Y and outwards
					TestTrue("no bell burns against the other side of its block", B->Jets[J].bMain || (FMath::Min(Power[J], Power[J + 1]) == 0 && FMath::Min(Power[J + 2], Power[J + 3]) == 0));
				TestTrue(FString::Printf(TEXT("%s, wish %d: push"), *Plan.Name, K), Got.Equals(Force, 12));
				TestTrue(FString::Printf(TEXT("%s, wish %d: no tilt and the right turn"), *Plan.Name, K), Torque.Equals(FVector(0, 0, Turn), 400));
			}

		// Newton: without jets it just goes on
		FFlight Drift;
		Drift.Velocity = FVector(3, -2, 1);
		Drift.Spin = 0.01;
		for (int32 I = 0; I < 300; ++I)
			Drift.Step(Full, {}, 0.1);
		TestTrue(Plan.Name + " drifts for ever", Drift.Velocity == FVector(3, -2, 1) && Drift.Spin == 0.01 && Drift.Position.Equals(FVector(90, -60, 30), 0.01));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrafficTest, "Mercator.Traffic", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTrafficTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	TMap<FString, FAssembly> Ships;
	double Longest = 0;
	for (const FShipPlan& Plan : Designs.Ships)
		Longest = FMath::Max(Longest, Ships.Add(Plan.Name, Factory.Ship(Plan)).Bounds().GetSize().X * MercatorGrid::Metres);
	FTraffic Traffic;
	Traffic.Catalogue = &Catalogue;
	for (const FStationPlan& Plan : Designs.Stations)
	{
		const FAssembly Station = Factory.Station(Plan);
		const int32 Port = Traffic.AddPort(Plan, Station, FTraffic::Place(Traffic.Ports.Num(), Station), Longest, FTraffic::Rock(Plan));
		for (int32 I = 0; I < Plan.Docked.Num(); ++I)
			Traffic.AddShip(Ships[Plan.Docked[I]], Port, I, 5 + I * 10);
	}
	TArray<int32> Visits, Most;
	TArray<EStage> Before;
	Visits.SetNumZeroed(Traffic.Ships.Num());
	for (const FVoyage& S : Traffic.Ships)
		Before.Add(S.Stage);
	TArray<FVector> Momentum;
	Momentum.SetNumZeroed(Traffic.Ships.Num());
	TArray<int32> Leg;
	Leg.SetNumZeroed(Traffic.Ships.Num());
	TArray<TArray<FPathPoint>> Path;
	Path.SetNum(Traffic.Ships.Num());
	TArray<TArray<FPathPoint>> Ways[2];  // the first way in and the first way out of every ship
	Ways[0].SetNum(Traffic.Ships.Num());
	Ways[1].SetNum(Traffic.Ships.Num());
	int32 Predicted = 0;
	double Wrong = 0;
	double Hardest = 0, Closest = 1e9;
	double Carriage = 0;  // 1 is the end of the shortest pier
	bool bAtDock = false, bLate = false, bBurnsNear = false, bTwo = false;
	int32 Minutes = 0;
	FString Pair;
	for (; Minutes < 240 && Visits.Contains(0); ++Minutes)
		for (int32 T = 0; T < 60 * 30; ++T)
		{
			TArray<FFlight, TInlineAllocator<16>> Old;
			for (const FVoyage& S : Traffic.Ships)
				Old.Add(S.Flight);
			Traffic.Advance(FTraffic::Tick);
			for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
			{
				const FVoyage& S = Traffic.Ships[I];
				const FPort& Port = Traffic.Ports[S.Port];
				const bool bJump = S.Stage != Before[I] && (S.Stage == EStage::Trading || S.Stage == EStage::Braking || S.Stage == EStage::Waiting || S.Stage == EStage::Letting);  // docked, far away, or the arm has stopped it
				if (S.Stage == EStage::Trading && Before[I] == EStage::Pulling)
				{
					++Visits[I];
					Hardest = FMath::Max(Hardest, Old[I].Velocity.Size());
				}
				if (!bJump && !S.IsAway() && S.Stage != EStage::Trading && S.Stage != EStage::Waiting)
				{
					// the speed changes exactly as the jets push
					FVector Force, Torque;
					S.Body.Sum(S.Flight.Power, Force, Torque);
					bLate |= !(S.Flight.Velocity - Old[I].Velocity).Equals((S.Flight.Turned(Force) + S.Flight.Outside) / S.Body.Mass * FTraffic::Tick, 1e-3);
					bAtDock |= S.Flight.Power.ContainsByPredicate([](double P) { return P > 0; }) 
						&& FVector::Dist2D(S.Flight.Nose(S.Body), Port.Berths[S.Berth].Nose) < FTraffic::ArmWay - 1.5;
				}
				Carriage = FMath::Max(Carriage, FMath::Abs(Port.Berths[S.Berth].ArmBase - Port.At.Y) / (14 * MercatorGrid::Cell * MercatorGrid::Metres));
				for (int32 J = 0; J < S.Body.Jets.Num(); ++J)
					bBurnsNear |= S.Body.Jets[J].bMain && S.Flight.Power[J] > 0.2 && S.Flight.Position.X > Port.Safe + 20;
				// nobody comes near another ship
				for (int32 K = 0; K < I; ++K)
					if (const FVoyage& O = Traffic.Ships[K]; !O.IsAway() && !S.IsAway() && T % 30 == 0)
						if (const double Way = FVector::Dist(O.Flight.Position, S.Flight.Position); Way < Closest)
						{
							Closest = Way;
							Pair = FString::Printf(TEXT("%s of %s in stage %d and %s of %s in stage %d"), *S.Name, *Port.Name, int32(S.Stage), *O.Name, *Traffic.Ports[O.Port].Name, int32(O.Stage));
						}
				// what was predicted at the start of a way has to happen
				if (S.Leg != Leg[I])
				{
					Leg[I] = S.Leg;
					Path[I] = Traffic.Predict(I);
					++Predicted;
					if (Ways[S.Leg % 2][I].IsEmpty())
						Ways[S.Leg % 2][I] = Path[I];
				}
				if (S.Stage != EStage::Waiting && S.Stage != EStage::Trading && !S.IsAway() && T % 30 == 0)
					for (const FPathPoint& P : Path[I])
						if (FMath::Abs(P.Time - S.Flown) < FTraffic::Tick / 2)
							Wrong = FMath::Max(Wrong, FVector::Dist(P.At, S.Flight.Position));
				Before[I] = S.Stage;
			}
		}
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: every ship was away and back after %d minutes, docked with %.2f m/s at most, two ships were never closer than %.0f m: %s"), Minutes, Hardest, Closest, *Pair);
	for (int32 I = 0; I < Visits.Num(); ++I)
	{
		const FVoyage& S = Traffic.Ships[I];
		TestTrue(FString::Printf(TEXT("%s %d of %s came back, it is in stage %d at %s with %.2f m/s, %d containers"), *S.Name, I, *Traffic.Ports[S.Port].Name, int32(S.Stage), *S.Flight.Position.ToCompactString(), S.Flight.Velocity.Size(), S.Containers()), Visits[I] > 0);
	}
	TestTrue("ships touch the port softly", Hardest <= FTraffic::Touch);
	TestFalse("only jets change the speed of a ship", bLate);
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: %d ways were predicted, the worst mistake was %.3f m"), Predicted, Wrong);
	TestTrue("ships fly where the prediction said", Predicted > 10 && Wrong < 1);
	TestFalse("no thruster burns at the dock, the arm does everything there", bAtDock);
	TestTrue("the carriage of an arm stays on its pier", Carriage <= 1);
	TestFalse("the main drive burns only far from the station", bBurnsNear);
	// seen from above no way out comes near another way out, and no way in near another way in, whenever the ships fly
	double Between = 1e9, Near = 1e9;
	auto OnWay = [](const FPathPoint& P) { return P.Stage >= EStage::Leaving && P.Stage <= EStage::Arriving; };
	for (int32 I = 0; I < Ways[0].Num(); ++I)
		for (int32 K = 0; K < Ways[0].Num(); ++K)
			if (I != K)  // a way out and the way in of another ship, with the heights
				for (const FPathPoint& P : Ways[0][I])
					for (const FPathPoint& O : Ways[1][K])
						if (OnWay(P) && OnWay(O))
							Near = FMath::Min(Near, FVector::Dist(P.At, O.At));
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: ships that come and ships that go are never nearer than %.0f m"), Near);
	TestTrue("ships that come have other heights than ships that go", Near > 90);
	FString Who;
	for (const TArray<TArray<FPathPoint>>& W : Ways)
		for (int32 I = 0; I < W.Num(); ++I)
			for (int32 K = 0; K < I; ++K)
				for (const FPathPoint& P : W[I])
					for (const FPathPoint& O : W[K])
						if (OnWay(P) && OnWay(O))
							if (const double Way = FVector::Dist2D(P.At, O.At); Way < Between)
							{
								Between = Way;
								Who = FString::Printf(TEXT("%s and %s at %s"), *Traffic.Ships[I].Name, *Traffic.Ships[K].Name, *P.At.ToCompactString());
							}
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
	{
		const FVoyage& V = Traffic.Ships[I];
		const FPortBerth& B = Traffic.Ports[V.Port].Berths[V.Berth];
		FString Line;
		double Next = 1e9;
		for (const FPathPoint& P : Ways[1][I])
			if (P.Stage >= EStage::Leaving && P.At.X < Next && P.At.X > -4000)
			{
				Line += FString::Printf(TEXT(" %.0f,%.0f(%d)"), P.At.X, P.At.Y, int32(P.Stage));
				Next = P.At.X - 200;
			}
		UE_LOG(LogTemp, Display, TEXT("TRAFFIC: %s berth at X %.0f, lane %.0f, course %.0f, gate at X %.0f, side push %.3f m/s2:%s"), *V.Name, B.Nose.X, B.Lane, 180 - FMath::RadiansToDegrees(V.Course), Traffic.Ports[V.Port].Safe, V.Body.Push().Y / V.Body.Mass, *Line);
	}
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: the lanes are never nearer than %.0f m: %s"), Between, *Who);
	TestTrue("every ship has its own lane", Between > 70);
	TestTrue("ships keep their distance", Closest > 50);
	return true;
}

#endif
