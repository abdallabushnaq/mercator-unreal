#include "RingKeeper.h"

#include "Factory.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRingKeeperTest, "Mercator.RingKeeper", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRingKeeperTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	for (const FStationPlan& Plan : Designs.Stations)
	{
		const FAssembly A = Factory.Station(Plan);
		const FStationKeeper New = FStationKeeper::Make(Catalogue, A, Plan.People);
		for (int32 R = 0; R < New.Rings.Num(); ++R)
		{
			const FRingKeeper& K = New.Rings[R];
			const FAssemblyFrame& F = A.Frames[R + 1];
			double Water = 0;
			for (const FRingTank& T : K.Balance.Tanks)
				Water += T.Water;
			TestTrue(Plan.Name + TEXT(": a new ring is in balance"), K.Balance.Offset().Size() < FRingKeeper::Good);
			TestEqual(Plan.Name + TEXT(": a thruster at every spoke"), K.Jets.Num(), F.Spokes.Num() * 5);
			// opposite and neighbouring parts of the ring carry the same stores
			TArray<double> Load;
			Load.SetNumZeroed(F.Spokes.Num());
			for (const FPart& P : A.Parts)
				if (P.Frame == R + 1 && P.bInRing && P.At.Z > FFactory::RingFloors * MercatorGrid::Cell)
				{
					int32 Best = 0;
					double Least = 1e9;
					for (int32 S = 0; S < F.Spokes.Num(); ++S)
						if (const double Far = FMath::Abs(FMath::FindDeltaAngleRadians(UE_DOUBLE_TWO_PI * F.Spokes[S] / F.Slots(), UE_DOUBLE_TWO_PI * P.At.Y / MercatorGrid::Cell / F.Slots())); Far < Least)
						{
							Least = Far;
							Best = S;
						}
					Load[Best] += P.Good != INDEX_NONE ? FAssembly::CargoTons : Catalogue.Types[P.Type].Mass + P.Ballast;
				}
			TestTrue(Plan.Name + TEXT(": the stores are evenly spread"), FMath::Max(Load) < 1.35 * FMath::Min(Load));

			// no jet hits anything of its ring; after 55 m the gas is so thin that it does nothing
			int32 Hits = 0;
			TArray<FBox> Boxes;
			TArray<FTransform> Places;
			for (const FPart& P : A.Parts)
				if (P.Frame == R + 1 && P.Type != Catalogue.Find(TEXT("thruster_block")))
					Places.Add(A.Place(P));
			for (const FJet& J : K.Jets)
				for (double Away = 1; Away < 55; Away += 1)
					for (const FTransform& T : Places)
					{
						const FVector In = T.GetRotation().UnrotateVector((J.At + J.Out * Away) / MercatorGrid::Metres - T.GetLocation()).GetAbs() - T.GetScale3D() / 2;
						Hits += In.GetMax() < J.Radius / MercatorGrid::Metres;
					}
			TestEqual(Plan.Name + TEXT(": parts that are hit by a jet"), Hits, 0);

			// people drink half of the water, and the ring stays in balance without a pump
			FRingBalance Used = K.Balance;
			double Worst = 0, Got = 0;
			for (int32 I = 0; I < 100; ++I)
			{
				Got += Used.Use(Water / 200);
				Worst = FMath::Max(Worst, Used.Offset().Size());
			}
			TestTrue(Plan.Name + TEXT(": half of the water can be used"), FMath::IsNearlyEqual(Got, Water / 2, 0.01));
			TestTrue(Plan.Name + TEXT(": using it keeps the balance"), Worst < 0.05);

			// A tank breaks. The sensors find the side, the thrusters brake, the pumps repair the balance, and the ring turns again
			FRingKeeper Hurt = K;
			Hurt.Break();
			const FVector2D Lost = Hurt.Balance.Tanks[Hurt.Leak].At;
			double Slowest = 1, Far = 0, Time = 0;
			FVector2D Side = FVector2D::ZeroVector;
			bool bBraked = false;
			for (; Time < 6 * 3600 && (Time < 60 || Hurt.State != ERing::Turning || Hurt.bPumping); Time += 0.25)
			{
				Hurt.Step(0.25);
				for (int32 I = 0; I < Hurt.Jets.Num(); ++I)
					Hurt.Gas -= Hurt.Power[I] * Hurt.Jets[I].Force / FRingKeeper::Exhaust * 0.25;
				if (const FVector2D Off = Hurt.Balance.Offset(); Off.Size() > Far)
				{
					Far = Off.Size();
					Side = Off;
				}
				Slowest = FMath::Min(Slowest, Hurt.Speed);
				bBraked |= Hurt.State == ERing::Braking;
			}
			TestTrue(Plan.Name + TEXT(": the heavy side is opposite of the lost water"), (Side.GetSafeNormal() | Lost.GetSafeNormal()) < -0.9);
			TestTrue(Plan.Name + TEXT(": the thrusters brake"), bBraked && Slowest < 1);
			TestTrue(Plan.Name + TEXT(": it turns again and is in balance"), Hurt.State == ERing::Turning && Hurt.Speed == 1 && Hurt.Balance.Offset().Size() < FRingKeeper::Good);

			// the gas is enough for one full stop and a new start
			FRingKeeper Stop = K;
			Stop.Speed = 1;
			double Seconds = 0;
			for (Stop.State = ERing::Braking; Stop.State == ERing::Braking && Seconds < 36000; Seconds += 0.25)
			{
				Stop.Balance.Moment = FVector2D(1e6, 0);  // so far out of balance that no pump helps
				Stop.Step(0.25);
				for (int32 I = 0; I < Stop.Jets.Num(); ++I)
					Stop.Gas -= Stop.Power[I] * Stop.Jets[I].Force / FRingKeeper::Exhaust * 0.25;
			}
			TestTrue(Plan.Name + TEXT(": the thrusters can stop it"), Stop.State == ERing::Still && Stop.Speed == 0);
			TestTrue(Plan.Name + TEXT(": and there is as much gas left to start again"), Stop.Gas > K.FullGas / 2 - 1);
			UE_LOG(LogTemp, Display, TEXT("RINGKEEPER: %s ring %d: %.0f t, %.0f t of water in %d tanks, %.0f t of gas, a full stop takes %.0f minutes and %.0f t; a broken tank: %.2f m beside the axis, slowest %.0f %%, normal after %.0f minutes"),
				*Plan.Name, R + 1, K.Balance.Total(), Water, K.Balance.Tanks.Num(), K.FullGas, Seconds / 60, K.FullGas - Stop.Gas, Far, Slowest * 100, Time / 60);
		}

		// an arm pushes a hauler away with 1 m/s: the station drifts, and the thrusters stop that while the rings turn
		FStationKeeper Pushed = New;
		TArray<double> Angles;
		Angles.SetNumZeroed(New.Rings.Num());
		double Most = 0, Time = 0;
		bool bFired = false;
		for (; Time < 1200; Time += 0.1)
		{
			Pushed.Step(0.1, FVector(0, Time < 30 ? 2900.0 / 30 : 0.0, 0), Angles);
			for (int32 R = 0; R < Angles.Num(); ++R)
				Angles[R] += New.Rings[R].Normal * 0.1;
			Most = FMath::Max(Most, Pushed.Drift.Size());
			bFired |= Pushed.bCorrecting;
			if (Time > 31 && !Pushed.bCorrecting)
				break;
		}
		TestTrue(Plan.Name + TEXT(": thrusters stop the drift"), bFired && Pushed.Drift.Size() < FStationKeeper::Slow && Time < 1190);
		TestTrue(Plan.Name + TEXT(": and nothing pushes a ring out of its speed"), Pushed.Rings[0].Speed == 1);
		UE_LOG(LogTemp, Display, TEXT("RINGKEEPER: %s weighs %.0f t, after a hauler has left it drifts with %.1f cm/s, stopped after %.0f s"), *Plan.Name, New.Mass, Most * 100, Time);
	}
	return true;
}

#endif
