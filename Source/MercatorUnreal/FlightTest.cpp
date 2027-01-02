#include "Misc/AutomationTest.h"
#include "Async/ParallelFor.h"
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

/** The world of the level Yard. */
FTraffic World(const FCatalogue& Catalogue)
{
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
		const int32 Port = Traffic.AddPort(Plan, Station, FTraffic::Place(Traffic.Ports.Num(), Station), Longest);
		for (int32 I = 0; I < Plan.Docked.Num(); ++I)
			Traffic.AddShip(Ships[Plan.Docked[I]], Port, I, 5 + I * 10);
	}
	return Traffic;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPushTest, "Mercator.Push", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPushTest::RunTest(const FString&)
{
	// something hits a ship: it has no plan that breaks, it sees where it is and flies on from there
	const FCatalogue Catalogue = FCatalogue::Load();
	const FTraffic Yard = World(Catalogue);
	{
		// after many pushes the line still begins where the ship began, and has no gap
		FTraffic Often = Yard;
		const int32 I = Often.Ships.IndexOfByPredicate([](const FVoyage& V) { return V.Name == TEXT("Courier Swift"); });
		Often.Skip(I, EStage::Backing, 5);
		for (int32 K = 0; K < 8; ++K)
		{
			Often.Hit(I, FVector(K % 2 ? 1.5 : -1.5, K % 3 - 1, 0.3), 0.01);
			Often.Advance(12.3);
		}
		const TArray<FPathPoint> Way = FTraffic::Whole(Often.Ships[I], Often.Predict(I));
		double Gap = 0, Wait = 0;
		for (int32 K = 1; K < Way.Num(); ++K)
			if (Way[K].Time < Often.Ships[I].Flown + 5)
			{
				Gap = FMath::Max(Gap, FVector::Dist(Way[K - 1].At, Way[K].At));
				Wait = FMath::Max(Wait, Way[K].Time - Way[K - 1].Time);
			}
		TestTrue(FString::Printf(TEXT("the flown line stays after 8 pushes: it begins after %.1f s, the largest gap is %.1f m and %.1f s"), Way[0].Time, Gap, Wait), Way[0].Time < 1 && Gap < 25 && Wait < 1.1 && Way.Last().Stage == EStage::Away);
	}
	struct FMoment { EStage Stage; double After; FString Name, Lost; double Longer = 0; };
	TArray<FMoment> Moments;
	for (const TCHAR* Name : {TEXT("Hauler Heron"), TEXT("Heavy hauler Albatross"), TEXT("Courier Swift")})
		for (const TPair<EStage, double>& M : TArray<TPair<EStage, double>>{{EStage::Backing, 5}, {EStage::Backing, 40}, {EStage::Leaving, 20}, {EStage::Burning, 20}, {EStage::Braking, 60}, {EStage::Arriving, 40}, {EStage::Berthing, 10}, {EStage::Berthing, 70}, {EStage::Pulling, 5}, {EStage::Pushing, 6}, {EStage::Letting, 1}, {EStage::Grabbing, 0}})
			Moments.Add({M.Key, M.Value, Name});
	ParallelFor(Moments.Num(), [&](int32 N)
	{
		FMoment& M = Moments[N];
		FTraffic Now = Yard;
		const int32 I = Now.Ships.IndexOfByPredicate([&](const FVoyage& V) { return V.Name == M.Name; });
		Now.Skip(I, M.Stage, M.After);
		const double Usual = Now.Predict(I).Last().Time;
		for (const FVector& Hit : {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0), FVector(0, 0, 1), FVector(1, -1, -1), FVector(2, 2, 1), FVector(-2, -2, 1)})
		{
			FTraffic Pushed = Now;
			Pushed.Hit(I, Hit, 0.03);
			const FPathPoint End = Pushed.Predict(I).Last();
			if (End.Stage != (M.Stage >= EStage::Braking ? EStage::Trading : EStage::Away))
				M.Lost += FString::Printf(TEXT(" %s ends in stage %d at %s;"), *Hit.ToCompactString(), int32(End.Stage), *End.At.ToCompactString());
			M.Longer = FMath::Max(M.Longer, End.Time - Usual);
		}
	}, EParallelForFlags::Unbalanced);
	for (const FMoment& M : Moments)
	{
		UE_LOG(LogTemp, Display, TEXT("PUSH: %s in stage %d after %.0f s, pushed by 1 to 3 m/s and turned: at most %.0f s later%s"), *M.Name, int32(M.Stage), M.After, M.Longer, *M.Lost);
		TestTrue(FString::Printf(TEXT("%s finds its way after a push in stage %d after %.0f s:%s"), *M.Name, int32(M.Stage), M.After, *M.Lost), M.Lost.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrafficTest, "Mercator.Traffic", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTrafficTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	FTraffic Traffic = World(Catalogue);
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
	double Gap = 1e9, Aside = 0, Caught = 0;
	FString Tight;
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
				const bool bJump = S.Stage != Before[I] && (S.Stage == EStage::Trading || S.Stage == EStage::Braking || S.Stage == EStage::Waiting);  // docked or far away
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
				// a ship that turns or flies sideways has nothing of itself between the piers and the ships at the docks
				if ((S.Stage == EStage::Backing || S.Stage == EStage::Berthing) && T % 15 == 0)
				{
					const FPortBerth& O = Port.Berths[S.Berth];
					const double Off = FMath::Abs(S.Flight.Nose(S.Body).X - O.Nose.X), Turned = FMath::Abs(FMath::FindDeltaAngleRadians(S.Flight.Yaw, O.Yaw()));
					const FBox Hull = S.Assembly.Bounds();
					if (Off > 1.5 || Turned > 0.04)
						for (const double Long : {Hull.Min.X, Hull.Max.X})
							for (const double Wide : {Hull.Min.Y, Hull.Max.Y})
							{
								const FVector P = S.Flight.Nose(S.Body) + S.Flight.Turned(FVector(Long, Wide, 0) * MercatorGrid::Metres);
								if (const double Way = (P.Y - Port.At.Y) * O.Side - Port.Clear; Way < Gap)
								{
									Gap = Way;
									Tight = FString::Printf(TEXT("%s of %s in stage %d after %.0f s, %.1f m aside, turned %.2f"), *S.Name, *Port.Name, int32(S.Stage), S.Time, Off, Turned);
								}
							}
				}
				if (S.Stage == EStage::Pulling && Before[I] == EStage::Grabbing)
				{
					Aside = FMath::Max(Aside, FMath::Abs(S.Flight.Nose(S.Body).X - Port.Berths[S.Berth].Nose.X));
					Caught = FMath::Max(Caught, FVector::Dist2D(S.Flight.Nose(S.Body), Port.Berths[S.Berth].Nose));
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
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: a ship in its curve is always %.1f m outside of the piers and docked ships: %s"), Gap, *Tight);
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: the arm catches ships at most %.2f m aside and between %.1f and %.1f m, and its carriage uses %.2f of the pier"), Aside, FTraffic::ArmWay, Caught, Carriage);
	TestTrue("the curves are free", Gap > 2);
	TestTrue("the arm catches the ship where it waits", Aside < 1.5 && Caught < FTraffic::ArmWay + 2);
	TestTrue("ships touch the port softly", Hardest <= FTraffic::Touch);
	TestFalse("only jets change the speed of a ship", bLate);
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: %d ways were predicted, the worst mistake was %.3f m"), Predicted, Wrong);
	TestTrue("ships fly where the prediction said", Predicted > 10 && Wrong < 1);
	TestFalse("no thruster burns at the dock, the arm does everything there", bAtDock);
	TestTrue("the carriage of an arm stays on its pier", Carriage <= 1);
	TestFalse("the main drive burns only far from the station", bBurnsNear);
	// seen from above no way out comes near another way out, and no way in near another way in, whenever the ships fly
	double Between = 1e9, Near = 1e9;
	FString Whose;
	auto OnWay = [](const FPathPoint& P) { return P.Stage >= EStage::Leaving && P.Stage <= EStage::Arriving; };
	for (int32 I = 0; I < Ways[0].Num(); ++I)
		for (int32 K = 0; K < Ways[0].Num(); ++K)
			if (I != K)  // a way out and the way in of another ship, with the heights
				for (const FPathPoint& P : Ways[0][I])
					for (const FPathPoint& O : Ways[1][K])
						if (OnWay(P) && OnWay(O))
							if (const double Way = FVector::Dist(P.At, O.At); Way < Near)
							{
								Near = Way;
								Whose = FString::Printf(TEXT("%s comes in stage %d at %s and %s goes in stage %d at %s"), *Traffic.Ships[I].Name, int32(P.Stage), *P.At.ToCompactString(), *Traffic.Ships[K].Name, int32(O.Stage), *O.At.ToCompactString());
							}
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: ships that come and ships that go are never nearer than %.0f m: %s"), Near, *Whose);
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
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
	{
		auto Begins = [&](const TArray<FPathPoint>& W, EStage Stage) { const FPathPoint* P = W.FindByPredicate([&](const FPathPoint& O) { return O.Stage == Stage; }); return P ? P->Time : 0.0; };
		UE_LOG(LogTemp, Display, TEXT("TIMES: %s, %.0f s from the dock to the drive (arm until %.0f, curve until %.0f), %.0f s from the drive to the dock (the curve in begins after %.0f)"), *Traffic.Ships[I].Name, Begins(Ways[1][I], EStage::Burning),
			Begins(Ways[1][I], EStage::Backing), Begins(Ways[1][I], EStage::Leaving), Ways[0][I].Last().Time - Begins(Ways[0][I], EStage::Arriving), Begins(Ways[0][I], EStage::Berthing) - Begins(Ways[0][I], EStage::Arriving));
		double Slow = 1e9;
		for (int32 K = 1; K < Ways[0][I].Num(); ++K)
			if (const FPathPoint& A = Ways[0][I][K - 1], &B = Ways[0][I][K]; A.Stage == EStage::Berthing && B.Stage == EStage::Berthing && B.Time - A.Time > 0.5
				&& FMath::Abs(B.At.X - Ways[0][I].Last().At.X) + FMath::Abs(B.At.Y - Ways[0][I].Last().At.Y) > FTraffic::ArmWay + 30)
				Slow = FMath::Min(Slow, FVector::Dist2D(A.At, B.At) / (B.Time - A.Time));
		double SlowOut = 1e9;
		for (int32 K = 1; K < Ways[1][I].Num(); ++K)
			if (const FPathPoint& A = Ways[1][I][K - 1], &B = Ways[1][I][K]; A.Stage == EStage::Backing && B.Stage == EStage::Backing && B.Time - A.Time > 0.5 && B.Time > Begins(Ways[1][I], EStage::Backing) + 15)
				SlowOut = FMath::Min(SlowOut, FVector::Dist2D(A.At, B.At) / (B.Time - A.Time));
		UE_LOG(LogTemp, Display, TEXT("SLOWEST: %s flies %.1f|%.1f m/s in the curves out and in"), *Traffic.Ships[I].Name, SlowOut, Slow);
		TestTrue(Traffic.Ships[I].Name + TEXT(" keeps its momentum in both curves"), SlowOut > 2 && Slow > 2);
		const FVector Push = Traffic.Ships[I].Body.Push(), Can = Push / Traffic.Ships[I].Body.Mass;
		UE_LOG(LogTemp, Display, TEXT("TIMES: %s pushes %.0f %.0f %.0f kN, that is %.3f %.3f %.3f m/s2"), *Traffic.Ships[I].Name, Push.X, Push.Y, Push.Z, Can.X, Can.Y, Can.Z);
	}
	UE_LOG(LogTemp, Display, TEXT("TRAFFIC: the lanes are never nearer than %.0f m: %s"), Between, *Who);
	TestTrue("every ship has its own lane", Between > 70);
	TestTrue("ships keep their distance", Closest > 50);
	return true;
}

#endif
