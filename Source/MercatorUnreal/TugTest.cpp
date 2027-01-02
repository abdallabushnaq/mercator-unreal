#include "Misc/AutomationTest.h"
#include "Traffic.h"

#if WITH_DEV_AUTOMATION_TESTS

using MercatorGrid::Metres;

/** The world of the level Yard, in FlightTest.cpp. */
FTraffic World(const FCatalogue& Catalogue);

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTugJetTest, "Mercator.Tug.Jets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTugJetTest::RunTest(const FString&)
{
	FRandomStream Dice(7);
	for (const double Load : {0.0, 50.0})
	{
		const FTugBody B = FTugBody::Make(FTug::Full, Load);
		double Wrong = 0;
		for (int32 I = 0; I < 500; ++I)
		{
			const FVector Force = Dice.VRand() * Dice.FRandRange(0, 3), Torque = Dice.VRand() * Dice.FRandRange(0, 8);
			FVector F, T;
			B.Sum(B.Mix(Force, Torque), F, T);
			Wrong = FMath::Max3(Wrong, (F - Force).Size(), (T - Torque).Size());
		}
		TestTrue(FString::Printf(TEXT("it can push to all sides and turn around every axis, wrong by %.4f"), Wrong), Wrong < 1e-3);
		FVector F, T;
		B.Sum(B.Mix(FVector(1000, 0, 0), FVector::ZeroVector), F, T);
		TestTrue("too much is cut, but still goes straight", F.X > 5 && FMath::Abs(F.Y) + FMath::Abs(F.Z) + T.Size() < 1e-6);
	}
	// a jet that burns past the container does not touch it, and none burns at the tug itself
	for (const FJet& J : FTug::Jets())
	{
		TestTrue("jets are outside of the container", FMath::Max(FMath::Abs(J.At.X), FMath::Abs(J.At.Y)) - J.Radius > FTug::Half + 0.3);
		TestTrue("no jet looks inwards", FVector::DotProduct(J.Out, FVector(J.At.X, J.At.Y, 0)) >= 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTugFlightTest, "Mercator.Tug.Flight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTugFlightTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	FTraffic Traffic = World(Catalogue);
	double Missed = 0, Tilted = 0, Touched = 0, Wrong = 0, Least = 1e9, Fastest = 0, Off = 0, Strongest = 0;
	bool bBurnsInRow = false;
	int32 Brought = 0, Flights = 0, Hits = 0, Near = 0;
	double Loaded = 0, Used = 0;
	TMap<FString, int32> What;
	TArray<double> Trading, Took, Waited;
	Waited.SetNumZeroed(Traffic.Ships.Num());
	Trading.SetNumZeroed(Traffic.Ships.Num());
	Took.SetNumZeroed(Traffic.Ships.Num());

	// what stands around the docks
	struct FThing { FBox Box; int32 Type, Berth, Place; };
	TArray<TArray<FThing>> Around;
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	for (int32 I = 0; I < Traffic.Ports.Num(); ++I)
	{
		TArray<FThing>& Things = Around.AddDefaulted_GetRef();
		const FAssembly A = Factory.Station(Designs.Stations[I]);
		const double First = A.Berths[0].Nose.X - 60, Last = A.Berths.Last().Nose.X + 90;
		for (int32 K = 0; K < A.Parts.Num(); ++K)
			if (const FPart& P = A.Parts[K]; P.Frame == 0 && P.At.X > First && P.At.X < Last && Catalogue.Types[P.Type].Id != TEXT("cargo_tug") && Catalogue.Types[P.Type].Id != TEXT("berthing_arm"))
				Things.Add({FBox(FVector(P.At), FVector(P.At + P.Size)).TransformBy(FScaleMatrix(Metres)).ShiftBy(Traffic.Ports[I].At), P.Type, P.Berth, P.Berth == INDEX_NONE ? INDEX_NONE : Traffic.Ports[I].Berths[P.Berth].Parts.Find(K)});
	}
	// points on the outside of a tug and its container, a little inside
	TArray<FVector> Points[2];
	for (int32 X = -2; X <= 2; ++X)
		for (int32 Y = -2; Y <= 2; ++Y)
			for (int32 Z = -2; Z <= 2; ++Z)
				if (FMath::Max3(FMath::Abs(X), FMath::Abs(Y), FMath::Abs(Z)) == 2)
				{
					Points[1].Add(FVector(X, Y, Z) * 1.3 - FVector(0, 0, FTug::Half));
					// the frame, and at the ends of its arms the thrusters; between them there is nothing
					if ((Z == 2 || Z == -2) && (FMath::Abs(X) == 2) == (FMath::Abs(Y) == 2))
						Points[0].Add(FVector(X * (FMath::Abs(X) == 2 ? 2.0 : 2.4), Y * (FMath::Abs(Y) == 2 ? 2.0 : 2.4), Z > 0 ? 1.7 : 0.15));
				}

	for (int32 T = 0; T < 75 * 60 * 30; ++T)
	{
		const TArray<FTug> Old = Traffic.Tugs;
		Traffic.Advance(FTraffic::Tick);
		for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
			if (const FVoyage& V = Traffic.Ships[I]; V.Stage == EStage::Trading)
				Trading[I] += FTraffic::Tick;
			else if (Took[I] == 0)
				Took[I] = Trading[I];
		for (int32 I = 0; I < Traffic.Tugs.Num(); ++I)
		{
			const FTug& Tug = Traffic.Tugs[I];
			const FTug& Before = Old[I];
			// a tug on a container that it cannot bring away yet
			if (Tug.bOrder && !Tug.Flies() && Took[Tug.Ship] == 0)
				Waited[Tug.Ship] += FTraffic::Tick;
			Least = FMath::Min(Least, Tug.Gas);
			if (Before.Flies() && !Tug.Flies())
			{
				Missed = FMath::Max(Missed, Tug.Missed);
				Tilted = FMath::Max(Tilted, Tug.Tilted);
				Touched = FMath::Max(Touched, Tug.Touched);
				++Flights;
				if (Before.Good != INDEX_NONE)
				{
					++Brought;
					Loaded += Before.Time;
				}
			}
			if (!Tug.Flies() || !Before.Flies())
				continue;
			// Newton: the speed and the spin change exactly as the jets push
			FVector Force, Torque;
			Tug.Way.Body.Sum(Tug.Power, Force, Torque);
			const FTugBody& B = Tug.Way.Body;
			Wrong = FMath::Max(Wrong, ((Tug.Velocity - Before.Velocity) / FTraffic::Tick * B.Mass - Before.Turn.RotateVector(Force)).Size());
			Wrong = FMath::Max(Wrong, ((Tug.Spin - Before.Spin) / FTraffic::Tick * B.Inertia - Torque + FVector::CrossProduct(Before.Spin, Before.Spin * B.Inertia)).Size());
			const FTugWay::FWish W = Tug.Way.Wish(Tug.Time);
			for (double P : Tug.Power)
			{
				bBurnsInRow |= W.bQuiet && Tug.Way.Wish(Tug.Time - FTraffic::Tick).bQuiet && P > 0;
				Strongest = FMath::Max(Strongest, P);
				Used += P * FTug::Force / FTug::Exhaust * FTraffic::Tick;
			}
			Off = FMath::Max(Off, FVector::Dist(W.At, Tug.Position));
			Fastest = FMath::Max(Fastest, Tug.Velocity.Size());
			if ((T + I) % 15)
				continue;
			// nothing touches anything
			for (int32 K = 0; K < Traffic.Tugs.Num(); ++K)
				if (K != I && Traffic.Tugs[K].Port == Tug.Port && FTug::TooNear(Tug.Pose(0), Traffic.Tugs[K].Pose(0), 0.8))
					++Near;
			const FTransform Place(Tug.Facing(), Tug.Lid());
			const bool bLoaded = Tug.Good != INDEX_NONE;
			auto Inside = [&](const FBox& Box, const FTransform& Its)
			{
				const FVector Middle = Its.InverseTransformPosition(Place.TransformPosition(FVector(0, 0, bLoaded ? -1.9 : 0.9)));
				if (Box.ComputeSquaredDistanceToPoint(Middle) > FMath::Square(7.0))
					return false;
				for (int32 K = 0; K <= (bLoaded ? 1 : 0); ++K)
					for (const FVector& P : Points[K])
						if (Box.IsInside(Its.InverseTransformPosition(Place.TransformPosition(P))))
							return true;
				return false;
			};
			auto Hit = [&](const FString& Id)
			{
				++Hits;
				++What.FindOrAdd(FString::Printf(TEXT("%s, %s"), *Id, bLoaded ? TEXT("loaded") : TEXT("empty")));
			};
			for (const FThing& O : Around[Tug.Port])
				if ((O.Place == INDEX_NONE || Traffic.Ports[Tug.Port].Berths[O.Berth].Goods[O.Place] != INDEX_NONE) && Inside(O.Box, FTransform::Identity))
					Hit(Catalogue.Types[O.Type].Id);
			for (const FVoyage& V : Traffic.Ships)
				if (V.Port == Tug.Port && !V.IsAway() && FVector::Dist(V.Flight.Position, Tug.Position) < 200)
				{
					const FTransform Its(FRotator(0, FMath::RadiansToDegrees(V.Flight.Yaw), 0), V.Flight.Nose(V.Body));
					for (int32 K = 0; K < V.Assembly.Parts.Num(); ++K)
					{
						const FPart& P = V.Assembly.Parts[K];
						if (const int32 H = V.Holds.Find(K); H != INDEX_NONE && V.Goods[H] == INDEX_NONE)
							continue;
						if (Inside(FBox(FVector(P.At) * Metres, FVector(P.At + P.Size) * Metres), Its))
							Hit(V.Name + TEXT(" ") + Catalogue.Types[P.Type].Id + (V.Berth == Tug.Berth ? TEXT("") : TEXT(" (neighbour)")));
					}
					// the arm that holds the ship: a line of small boxes
					const FPortBerth& Berth = Traffic.Ports[V.Port].Berths[V.Berth];
					const double Reach = Berth.ArmX - FTraffic::GripAt(V).X, D = FMath::Lerp(1.6, Reach, Berth.ArmOut), H = FMath::Sqrt(FMath::Max(0.0, 196 - D * D / 4));
					const FVector Base(Berth.ArmX, Berth.ArmBase, Berth.Nose.Z), Elbow = Base + FVector(-D / 2, Berth.Side * H, 0), End = Base - FVector(D, 0, 0);
					for (int32 K = 0; K <= 40; ++K)
						if (const FVector At = K < 20 ? FMath::Lerp(Base, Elbow, K / 20.0) : FMath::Lerp(Elbow, End, (K - 20) / 20.0); Inside(FBox::BuildAABB(At, FVector(0.6)), FTransform::Identity))
						{
							Hit(TEXT("arm"));
							break;
						}
				}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("TUGS: %d tugs brought %d containers with %d flights, %.0f s and %.0f kg of gas for every container"), Traffic.Tugs.Num(), Brought, Flights, Loaded / FMath::Max(1, Brought), Used * 1000 / FMath::Max(1, Brought));
	UE_LOG(LogTemp, Display, TEXT("TUGS: caught at most %.3f m and %.2f degrees off with %.2f m/s, never more than %.2f m beside the plan, at most %.1f m/s, a jet burns with %.2f at most, %.2f t of gas left"), Missed, FMath::RadiansToDegrees(Tilted), Touched, Off, Fastest, Strongest, Least);
	for (int32 I = 0; I < Took.Num(); ++I)
		UE_LOG(LogTemp, Display, TEXT("TUGS: %s of %s changed its containers in %.1f minutes, its tugs waited %.0f s for each other"), *Traffic.Ships[I].Name, *Traffic.Ports[Traffic.Ships[I].Port].Name, Took[I] / 60, Waited[I]);
	for (const TPair<FString, int32>& W : What)
		UE_LOG(LogTemp, Display, TEXT("TUGS: touches %s %d times"), *W.Key, W.Value);
	TestTrue("every ship was changed", !Took.Contains(0.0));
	TestTrue("only jets change speed and spin", Wrong < 0.01);
	TestFalse("no jet burns in the rows", bBurnsInRow);
	TestTrue("clamps catch softly and exactly", Missed < 0.1 && Tilted < 0.02 && Touched < FTug::Kick + 0.05);
	TestTrue("no tug runs dry", Least > 0.05);
	TestEqual("tugs keep away from each other", Near, 0);
	TestEqual("nothing is touched", Hits, 0);
	return true;
}

#endif
