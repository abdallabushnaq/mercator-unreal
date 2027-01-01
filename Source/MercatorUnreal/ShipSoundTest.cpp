#include "Misc/AutomationTest.h"
#include "ShipSound.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShipSoundTest, "Mercator.ShipSound", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The world of the level Yard. */
FTraffic World(const FCatalogue& Catalogue);

bool FShipSoundTest::RunTest(const FString&)
{
	FShipBody Body;
	const FVector Crew(-10, 0, 0);
	auto Jet = [&](double X, double Force, bool bMain) { FJet J; J.At = FVector(X, 0, 0); J.Force = Force; J.bMain = bMain; Body.Jets.Add(J); };
	Jet(-5, FShipBody::ThrusterForce, false);
	Jet(-120, FShipBody::ThrusterForce, false);
	Jet(-130, 400, true);
	Jet(-130, 400, true);

	FShipSound S;
	const double Step = 1.0 / 60;
	auto Run = [&](std::initializer_list<double> Power, double Seconds, int32& Clicks, int32& Creaks)
	{
		Clicks = Creaks = 0;
		for (double T = 0; T < Seconds; T += Step)
		{
			S.Listen(Body, TArray<double>(Power), 0.5, Crew, Step);
			Clicks += S.Click > 0;
			Creaks += S.Creak > 0;
		}
	};
	int32 Clicks, Creaks;
	Run({0, 0, 0, 0}, 2, Clicks, Creaks);
	TestTrue("a ship that drifts is silent, apart from its reactor", S.Hiss == 0 && S.Drive == 0 && Clicks == 0 && Creaks == 0 && S.Reactor == 0.5);

	Run({1, 0, 0, 0}, 2, Clicks, Creaks);
	const double Near = S.Hiss, NearTone = S.Bright;
	TestEqual("a valve clicks once when it opens", Clicks, 1);
	Run({0, 1, 0, 0}, 2, Clicks, Creaks);
	TestTrue("far thrusters are quieter and duller", S.Hiss < Near * 0.5 && S.Hiss > 0 && S.Bright < NearTone * 0.3);

	Clicks = 0;
	for (int32 I = 0; I < 120; ++I)
	{
		S.Listen(Body, TArray<double>{I % 2 ? 1.0 : 0.0, 0, 0, 0}, 0, Crew, Step);
		Clicks += S.Click > 0;
	}
	TestTrue("a fluttering valve does not rattle", Clicks > 5 && Clicks <= FMath::CeilToInt(2 / FShipSound::ClickPause));

	Run({0, 0, 0, 0}, 1, Clicks, Creaks);
	int32 Up = 0;
	for (int32 I = 0; I <= 300; ++I)
	{
		S.Listen(Body, TArray<double>{0, 0, I / 300.0, I / 300.0}, 1, Crew, Step, FVector(0.3 * I / 300.0, 0, 0));
		Up += S.Creak > 0;
	}
	TestTrue("the hull creaks some times while the drive starts", Up >= 1 && Up <= 2);
	Creaks = 0;
	for (double T = 0; T < 10; T += Step)
	{
		S.Listen(Body, TArray<double>{0, 0, 1, 1}, 1, Crew, Step, FVector(0.3, 0, 0));
		Creaks += S.Creak > 0;
	}
	TestTrue("and once more at most when it has reached its full push", Creaks <= 1);
	TestTrue("and the drive is heard through the whole ship", S.Drive > 0.3 && S.Drive <= 1);
	S.Forget();
	Run({0, 0, 1, 1}, 10, Clicks, Creaks);
	TestEqual("a steady push is quiet", Creaks, 0);

	TestTrue("the vents give way to the drive, but one still hears them", S.Vents() < 0.5 && S.Vents() > 0.1);

	S.Hit(2);
	S.Listen(Body, TArray<double>{0, 0, 1, 1}, 1, Crew, Step);
	TestTrue("a hit is heard", S.Bang > 0.5);
	S.Listen(Body, TArray<double>{0, 0, 1, 1}, 1, Crew, Step);
	TestTrue("once", S.Bang == 0);
	Run({0, 0, 1, 1}, 2, Clicks, Creaks);
	TestEqual("and the hull creaks after it", Creaks, 1);

	S.Forget();
	S.Listen(Body, TArray<double>{1, 1, 1, 1}, 1, Crew, Step);
	TestTrue("selecting a ship that burns is no click and no creak", S.Click == 0 && S.Creak == 0 && S.Drive > 0);

	TestTrue("far away the camera hears less, and on the map nothing", FShipSound::Zoomed(150, 4000) == 1 && FShipSound::Zoomed(1000, 4000) < 0.5 && FShipSound::Zoomed(1000, 4000) > 0.05 && FShipSound::Zoomed(4000, 4000) == 0);

	FFlight Lies;
	Lies.Yaw = UE_DOUBLE_HALF_PI;  // its nose is at 0 and its tail at Y -120
	TestTrue("beside its tail one is near", FMath::IsNearlyEqual(FShipSound::Away(FVector(30, -120, 40), Lies, FShipBody(), 120), 50, 1e-6));
	TestTrue("and far when the camera moves to the side at the same height", FMath::IsNearlyEqual(FShipSound::Away(FVector(300, -60, 400), Lies, FShipBody(), 120), 500, 1e-6));

	// a tug comes to ship 3, takes its container away, and another time brings one
	TArray<FTug> Tugs;
	FTug& T = Tugs.AddDefaulted_GetRef();
	auto Watch = [&] { S.Watch(Tugs, 3, [](int32) { return 40.0; }); return S.Loudest(); };
	auto Fly = [&](int32 Good) { T.Does = FTug::EDoes::Flies; T.bHome = false; T.Good = Good; };
	S.Forget();
	T.Ship = 3; T.Hold = 5; T.bOrder = true;
	TestEqual("a tug at home is silent", Watch(), 0.0);
	Fly(INDEX_NONE);
	TestEqual("so is its start from home", Watch(), 0.0);
	T.Does = FTug::EDoes::Rests;
	const double Lands = Watch();
	TestTrue("it clamps itself to the container", Lands > 0 && S.Blows[FShipSound::Box] == 0);
	TestEqual("once", Watch(), 0.0);
	Fly(7);
	const double Leaves = Watch();
	TestTrue("the container leaves, heavier", Leaves > Lands && S.Blows[FShipSound::Tug] == 0);
	T.Does = FTug::EDoes::Rests; T.Good = INDEX_NONE; T.bOrder = false;
	TestEqual("its arrival at the pier is not heard in the ship", Watch(), 0.0);
	T.bOrder = T.bToShip = true;
	Fly(7);
	Watch();
	T.Does = FTug::EDoes::Rests; T.Good = INDEX_NONE; T.bOrder = false; T.bOnShip = true;
	TestTrue("a container that comes is the loudest", Watch() > Leaves && S.Blows[FShipSound::Tug] == 0);
	Fly(INDEX_NONE);
	TestTrue("and the tug lets go", Watch() > 0 && S.Blows[FShipSound::Box] == 0);

	// docking and undocking
	S.Forget();
	FVoyage V;
	V.Grip = FVector(-60, 10, 0);
	int32 Blows = 0;
	double Strongest = 0;
	auto Dock = [&](EStage Stage, double Seconds)
	{
		V.Stage = Stage;
		Blows = 0;
		Strongest = 0;
		for (double Gone = 0; Gone < Seconds; Gone += Step)
		{
			S.Watch({}, 3, [](int32) { return 40.0; });
			S.Dock(V, Crew, Step);
			Blows += S.Loudest() > 0;
			Strongest = FMath::Max(Strongest, S.Loudest());
		}
	};
	Dock(EStage::Berthing, 2);
	TestEqual("a ship that comes is not touched yet", Blows, 0);
	Dock(EStage::Pulling, 3);
	TestEqual("the claws close once", Blows, 1);
	const double Claws = Strongest;
	Dock(EStage::Trading, 7);
	TestTrue("the latches of the port", Blows == 3 && Strongest > Claws);
	Dock(EStage::Held, 2);
	TestTrue("the arm unfolds, nothing touches", Blows == 0);
	Dock(EStage::Pushing, 3);
	TestEqual("claws, and three latches open", Blows, 4);
	Dock(EStage::Letting, 2);
	TestEqual("the claws open", Blows, 1);
	S.Forget();
	Dock(EStage::Pulling, 1);
	TestEqual("selecting a ship in the arm makes no blow", Blows, 0);

	// a whole voyage: the hull groans when the g shifts, and not in between
	const FCatalogue Catalogue = FCatalogue::Load();
	FTraffic Traffic = World(Catalogue);
	TMap<EStage, int32> Groans;
	for (int32 I = 0; I < FMath::Min(2, Traffic.Ships.Num()); ++I)
	{
		if (!Traffic.Skip(I, EStage::Pushing, 0))
			continue;
		S.Forget();
		const FVoyage& Ship = Traffic.Ships[I];
		double Before = Ship.Flight.Spin, Sum = 0, Gone = 0;
		FVector Most = FVector::ZeroVector;
		EStage Stage = Ship.Stage;
		int32 Count = 0;
		for (double Clock = 0; Clock < 4000 && !(Ship.Stage == EStage::Trading && Clock > 100); Clock += FTraffic::Tick)
		{
			Traffic.Advance(FTraffic::Tick);
			if (Ship.Stage != Stage)
			{
				UE_LOG(LogTemp, Display, TEXT("LOAD %s, stage %d, %.0f s: along %.3f, side %.3f, turn %.3f m/s2, %d groans, mean %.2f"), *Ship.Name, int32(Stage), Gone, Most.X, Most.Y, Most.Z, Count, Sum / FMath::Max(1, Count));
				Groans.FindOrAdd(Stage) += Count;
				Stage = Ship.Stage;
				Most = FVector::ZeroVector;
				Count = 0;
				Sum = Gone = 0;
			}
			const FVector Load = FShipSound::Load(Ship.Flight, Before, 60, FTraffic::Tick);
			Before = Ship.Flight.Spin;
			Gone += FTraffic::Tick;
			if (Ship.Stage == EStage::Away)
				S.Forget();
			else
				S.Listen(Ship.Body, Ship.Flight.Power, Ship.Reactor, Crew, FTraffic::Tick, Load);
			Most = Most.ComponentMax(Load.GetAbs());
			Count += S.Creak > 0;
			Sum += S.Creak;
		}
	}
	TestTrue("the hull groans when the drive starts", Groans.FindRef(EStage::Burning) > 0);
	TestTrue("and in the curves of its way out and in", Groans.FindRef(EStage::Leaving) > 0 && Groans.FindRef(EStage::Arriving) > 0);
	return true;
}

#endif
