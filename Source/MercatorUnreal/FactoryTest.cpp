#include "Factory.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFactoryTest, "Mercator.Factory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFactoryTest::RunTest(const FString&)
{
	{
		TSet<int32> Numbers;
		for (const FComponentType& T : FCatalogue::Load().Types)
		{
			bool bAlready = false;
			Numbers.Add(T.Number, &bAlready);
			TestTrue(T.Name + TEXT(" has its own number"), T.Number > 0 && !bAlready);
			TestTrue(T.Name + TEXT(" is an eighth of a block if it joins"), !T.bJoins || T.Size == FIntVector(2));
			TestTrue(T.Name + TEXT(" has a category"), T.Category == TEXT("A") || T.Category == TEXT("B") || T.Category == TEXT("C"));
		}
	}
	// what the game builds now, and everything: the components that wait must still work when they come back
	for (const TCHAR* Build : {TEXT(""), TEXT("ABC")})
	{
		FCatalogue Catalogue = FCatalogue::Load();
		if (*Build)
			Catalogue.Build = Build;
		AddInfo(TEXT("BUILD ") + Catalogue.Build);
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
			TestFalse("nothing that waits", A.Parts.ContainsByPredicate([&](const FPart& P) { return !Catalogue.Builds(P.Type); }));
		};
		auto Kinds = [&](const FAssembly& A) { int32 N = 0; for (int32 C : A.Counts(Catalogue)) N += C > 0; return N; };

		const bool bClamps = Catalogue.Builds(Catalogue.Find(TEXT("container_clamp")));
		auto RingCells = [&](const FAssembly& A) { return A.Count(Catalogue, TEXT("ring_floor")) / 5; };
		// how many groups of passages and ports there are in the part that stands still, where nobody can walk from one to the other
		auto People = [&](const FAssembly& A)
		{
			TArray<const FPart*> Open;
			for (const FPart& P : A.Parts)
				if (P.Frame == 0 && (Catalogue.Types[P.Type].Id == TEXT("passage") || Catalogue.Types[P.Type].Id == TEXT("docking_port")))
					Open.Add(&P);
			int32 Groups = 0;
			while (!Open.IsEmpty())
			{
				++Groups;
				TArray<const FPart*> Next = {Open.Pop()};
				while (!Next.IsEmpty())
				{
					const FPart* P = Next.Pop();
					for (int32 I = Open.Num() - 1; I >= 0; --I)
					{
						// they are beside each other without a step, so that one tube goes on in the other
						int32 Beside = 0, Over = 0;
						for (int32 K = 0; K < 3; ++K)
						{
							Beside += P->At[K] + P->Size[K] == Open[I]->At[K] || Open[I]->At[K] + Open[I]->Size[K] == P->At[K];
							Over += P->At[K] == Open[I]->At[K] && P->Size[K] == Open[I]->Size[K];
						}
						if (Beside == 1 && Over == 2)
						{
							Next.Add(Open[I]);
							Open.RemoveAtSwap(I);
						}
					}
				}
			}
			return Groups;
		};

		TMap<FString, FAssembly> Ships;
		for (const FShipPlan& Plan : Designs.Ships)
		{
			const FAssembly A = Factory.Ship(Plan);
			Good(A);
			const FVector Size = A.Bounds().GetSize() * MercatorGrid::Metres;
			AddInfo(FString::Printf(TEXT("SHEET %s: %d blocks of %d kinds, %.0f x %.0f x %.0f m, empty %.0f t, water %.0f t in %d tanks, start %.0f t, %d engines, %.3f g"), *A.Name, A.Parts.Num(), Kinds(A),
				Size.X, Size.Y, Size.Z, A.Mass(Catalogue, false), A.Water, A.Count(Catalogue, TEXT("water_tank")), A.Mass(Catalogue, true), A.Count(Catalogue, TEXT("drive_engine")), Factory.Acceleration(A) / 9.81));
			TestEqual("as many thrusters as planned", A.Count(Catalogue, TEXT("thruster_block")), Plan.Thrusters);
			TestEqual("a place for every container", A.Count(Catalogue, TEXT("container")) + A.Count(Catalogue, TEXT("container_tank")), Plan.Containers);
			TestTrue("a deck for everybody in the crew", A.Count(Catalogue, TEXT("quarters")) * 4 >= Plan.Crew * 2 + Plan.Passengers);
			if (bClamps)
				TestEqual("a clamp for every container", A.Count(Catalogue, TEXT("container_clamp")), Plan.Containers);
			TestTrue("the port leads into a passage", People(A) == 1);
			TestTrue("the sun keeps the crew alive", Factory.Energy(A).Sun >= (Plan.Crew + Plan.Passengers) * FFactory::AliveKilowatts);
			AddInfo(FString::Printf(TEXT("ENERGY %s: reactors %.0f MW, sun %.0f kW, batteries %.0f MWh"), *A.Name, Factory.Energy(A).Reactors / 1000, Factory.Energy(A).Sun, Factory.Energy(A).Stored));
			TestTrue("the water fits into the tanks", A.Water <= A.Count(Catalogue, TEXT("water_tank")) * FFactory::WaterInTank);
			TestTrue("it is strong enough", Factory.Acceleration(A) > 0.13);
			TestTrue("not wider than a berth", A.Bounds().GetSize().Y <= 2 * FFactory::HalfShip);
			// thrusters turn the ship best far from its middle, and no jet hits the ship
			{
				const FString Thruster = TEXT("thruster_block");
				const FBox All = A.Bounds();
				double Front = -1e9, Rear = 1e9;
				int32 Hits = 0;
				for (const FPart& P : A.Parts)
				{
					if (Catalogue.Types[P.Type].Id != Thruster)
						continue;
					Front = FMath::Max(Front, P.At.X + 2.0);
					Rear = FMath::Min(Rear, P.At.X + 2.0);
					for (int32 S = 0; S < 6; ++S)
					{
						const int32 K = S / 2, Way = S % 2 ? 1 : -1;
						if (!A.IsFree(&P - A.Parts.GetData(), K, Way))  // here it is held
							continue;
						FIntVector Low = P.At + FIntVector(1), High = P.At + FIntVector(3);
						(Way > 0 ? Low : High)[K] = Way > 0 ? P.At[K] + 4 : P.At[K];
						(Way > 0 ? High : Low)[K] = (Way > 0 ? P.At[K] + 4 : P.At[K]) + Way * 40;  // after 55 m the gas is so thin that it does nothing
						for (const FPart& O : A.Parts)
							Hits += O.At.X < High.X && O.At.X + O.Size.X > Low.X && O.At.Y < High.Y && O.At.Y + O.Size.Y > Low.Y && O.At.Z < High.Z && O.At.Z + O.Size.Z > Low.Z;
					}
				}
				TestEqual(A.Name + TEXT(": parts that are hit by a jet"), Hits, 0);
				// all rooms for people touch each other through at most the passage: two houses, one above and one below
				TArray<const FPart*> Homes;
				for (const FPart& P : A.Parts)
					if (const FString& Look = Catalogue.Types[P.Type].Look; Look == TEXT("home") || Look == TEXT("dark") || Look == TEXT("bridge"))
						Homes.Add(&P);
				int32 Houses = 0;
				while (!Homes.IsEmpty())
				{
					++Houses;
					TArray<const FPart*> Open = {Homes.Pop()};
					while (!Open.IsEmpty())
					{
						const FPart* P = Open.Pop();
						for (int32 I = Homes.Num() - 1; I >= 0; --I)
							if (const FPart& H = *Homes[I]; H.At.X <= P->At.X + P->Size.X && P->At.X <= H.At.X + H.Size.X && H.At.Y <= P->At.Y + P->Size.Y && P->At.Y <= H.At.Y + H.Size.Y && H.At.Z <= P->At.Z + P->Size.Z && P->At.Z <= H.At.Z + H.Size.Z)
							{
								Open.Add(Homes[I]);
								Homes.RemoveAt(I);
							}
					}
				}
				TestTrue(A.Name + TEXT(": people live together"), Houses <= 2);
				TestTrue(A.Name + TEXT(": thrusters near the nose and at the engines"), All.Max.X - Front < 9 && Rear - All.Min.X < 13);
				AddInfo(FString::Printf(TEXT("THRUSTERS %s: %.0f m between front and rear, the ship is %.0f m long"), *A.Name, (Front - Rear) * MercatorGrid::Metres, Size.X));
			}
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
				100.0 * RingCells(A) / (Ring.Straight * Ring.Cells * (A.Frames.Num() - 1)), Ring.TurnsPerMinute, Ring.Gravity));
			TestTrue("a bed for everybody", A.Count(Catalogue, TEXT("quarters")) * 4 >= Plan.People);
			{
				TSet<int32> Bright, Dressed;
				for (const FAssembly::FPiece& P : A.Pieces(Catalogue))
				{
					Dressed.Add(P.Part);
					if (P.Shape.StartsWith(TEXT("window_")))
						Bright.Add(P.Part);
				}
				int32 Blind = 0, Seen = 0, Bare = 0, Lamps = 0;
				for (int32 I = 0; I < A.Parts.Num(); ++I)
				{
					const FString& Look = Catalogue.Types[A.Parts[I].Type].Look;
					Blind += Look == TEXT("home") && !Bright.Contains(I);
					Seen += Look == TEXT("grow") && Bright.Contains(I);
					Bare += !Look.IsEmpty() && Look != TEXT("bridge") && !Dressed.Contains(I);
					Lamps += Catalogue.Types[A.Parts[I].Type].Id == TEXT("flood_light") && A.Parts[I].Aim.IsZero();
				}
				TestEqual("every home has a window", Blind, 0);
				TestEqual("greenhouses have none", Seen, 0);
				TestEqual("nothing is without a shape", Bare, 0);
				TestEqual("every lamp shines at something", Lamps, 0);
				TestEqual("people can walk from every port to every ring", People(A), 1);
			}
			TestTrue("there is space to grow", RingCells(A) <= FFactory::RingFilled * Ring.Straight * Ring.Cells * (A.Frames.Num() - 1));
			TestEqual("all berths", A.Berths.Num(), Plan.Berths);
			const FStores Stores = Factory.Stores(Plan);
			FString List;
			for (int32 G = 0; G < Catalogue.Goods.Num(); ++G)
				if (Stores.Sale[G] + Stores.Own[G] + Stores.Work[G] > 0)
					List += FString::Printf(TEXT("  %s %d + %d + %d"), *Catalogue.Goods[G].Name, Stores.Sale[G], Stores.Own[G], Stores.Work[G]);
			AddInfo(FString::Printf(TEXT("STORES %s: %d containers (for sale + people + industry):%s; %d + %d water tanks, %d places"), *A.Name, Stores.Containers(), *List, Stores.PeopleTanks, Stores.ShipTanks, A.Count(Catalogue, TEXT("container_clamp"))));
			TestEqual("every container of the stores is there", A.Count(Catalogue, TEXT("container")) + A.Count(Catalogue, TEXT("container_tank")), Stores.Containers());
			{
				int32 Up = 0, OnSpine = 0, Fed = 0, Industry = 0;
				for (const FPart& P : A.Parts)
				{
					const bool bTank = P.Type == Catalogue.Find(TEXT("water_tank"));
					Up += bTank && P.Frame > 0;
					OnSpine += bTank && P.Frame == 0;
					Fed += P.Good != INDEX_NONE && P.Frame > 0;
					Industry += P.Good != INDEX_NONE && P.Frame == 0 && P.Berth == INDEX_NONE;
				}
				int32 Own = 0, Work = 0;
				for (int32 G = 0; G < Catalogue.Goods.Num(); ++G)
				{
					Own += Stores.Own[G];
					Work += Stores.Work[G];
				}
				TestTrue("all water for the people is on the rings", Up >= Stores.PeopleTanks);
				int32 InRings = 0, Still = 0;
				for (const FPart& P : A.Parts)
					if (P.Type == Catalogue.Find(TEXT("battery")))
						++(P.Frame > 0 ? InRings : Still);
				const FFactory::FEnergy Energy = Factory.Energy(A);
				TestTrue("the reactors are enough", Energy.Reactors >= Plan.People * (FFactory::LifeKilowatts + 8 * Plan.Food));
				TestTrue("the sun keeps everybody alive", Energy.Sun >= Plan.People * FFactory::AliveKilowatts);
				TestTrue("the batteries do that for three days", Still * FFactory::BatteryMegawattHours * 1000 >= Plan.People * FFactory::AliveKilowatts * FFactory::AliveHours);
				TestTrue("the rings live for a day when their bearings fail", InRings * FFactory::BatteryMegawattHours * 1000 >= Plan.People * FFactory::LifeKilowatts * FFactory::RingHours);
				AddInfo(FString::Printf(TEXT("ENERGY %s: reactors %.0f MW, sun %.0f kW from %d panels, batteries %d on the spine and %d in the rings, %.0f MWh"), *A.Name, Energy.Reactors / 1000, Energy.Sun,
					A.Count(Catalogue, TEXT("solar_panel")), Still, InRings, Energy.Stored));
				TestEqual("all water for the ships is on the spine", OnSpine, Stores.ShipTanks);
				TestEqual("all stores for the people are on the rings", Fed, Own);
				TestEqual("what the industry needs stands still", Industry, Work);
			}
			TestTrue("food for 90 days at 2 kg a day", Stores.Own[0] * 45000.0 >= Plan.People * 2.0 * FFactory::Reserve);
			TestTrue("a hauler can fill its tanks at every berth", FFactory::TanksPerBerth * FFactory::WaterInTank >= Ships.FindChecked(TEXT("Hauler")).Water);
			TestTrue("space for deliveries", !bClamps || A.Count(Catalogue, TEXT("container_clamp")) >= Stores.Containers() + 1);
			for (int32 F = 1; F < A.Frames.Num(); ++F)
				TestTrue("not too fast, and the right weight", FMath::Abs(A.Frames[F].TurnsPerMinute) <= FFactory::FastestRing + 0.001 && FMath::IsNearlyEqual(A.Frames[F].Gravity, FFactory::RingWeight, 0.01));

			// straight parts: the blocks inside of one touch each other, and the connector fits exactly between two of them
			{
				constexpr double M = MercatorGrid::Metres;
				const double Top = 2 * Ring.Edge(0).X * M, Bottom = 2 * Ring.Edge(FFactory::RingFloors * MercatorGrid::Cell).X * M;
				AddInfo(FString::Printf(TEXT("RING %s: %d parts of %d cells, connector %.2f m at the ceiling, %.2f m at the floor, slope %.2f degrees"), *A.Name, Ring.Straight, Ring.Cells, Top, Bottom, FMath::RadiansToDegrees(Ring.Turn() / 2)));
				TestTrue("one connector fits into all rings, and it is thin", Top > 0.05 && Top < 0.15);
				TestTrue("nobody feels the slope", FMath::RadiansToDegrees(Ring.Turn() / 2) < 4.8);
				auto Corner = [&](int32 Slot, double Side)
				{
					FPart P;
					P.Frame = 1;
					P.bInRing = true;
					P.At = FIntVector(0, Slot * MercatorGrid::Cell, 0);
					const FTransform T = A.Place(P);
					return T.TransformPositionNoScale(FVector(0, -2, Side * 2));
				};
				for (int32 Slot = 1; Slot < Ring.Cells; ++Slot)
					TestTrue("no gap inside of a part", Corner(Slot, 1).Equals(Corner(Slot + 1, -1), 1e-6));
				const FVector2D Edge = Ring.Edge(0);
				// the first connector is half a part before the first part
				const FQuat Half(FVector::ForwardVector, -Ring.Turn() / 2);
				TestTrue("no gap before a part", Half.RotateVector(FVector(2, Edge.Y, Edge.X)).Equals(Corner(1, -1), 1e-6));
				TestTrue("no gap after a part", Half.RotateVector(FVector(2, Edge.Y, -Edge.X)).Equals(Corner(Ring.Slots() - 1, 1), 1e-6));
				const int32 Lobby = Catalogue.Find(TEXT("passage"));
				int32 AtSpoke = 0;
				for (const FPart& P : A.Parts)
					AtSpoke += P.Frame == 1 && P.bInRing && P.Type == Lobby && P.At.X == -2 && P.At.Z == 0 && Ring.Spokes.Contains(P.At.Y / MercatorGrid::Cell);
				TestEqual("every spoke arrives at a lobby", AtSpoke, Ring.Spokes.Num());
				int32 Lowest = 0;
				for (const FPart& P : A.Parts)
					Lowest += P.bInRing && P.Type == Lobby && P.At.Z == (FFactory::RingFloors - 1) * MercatorGrid::Cell;
				TestEqual("two streets everywhere, and the lobbies", Lowest, 2 * RingCells(A) + (A.Frames.Num() - 1) * Ring.Spokes.Num());
			}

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

		// a beam lies in the direction of its row, so its model is turned the right way: spine, piers, racks and spokes
		{
			const FAssembly A = Factory.Station(*Designs.Stations.FindByPredicate([](const FStationPlan& P) { return P.Name == TEXT("Halden"); }));
			const TArray<int32> Runs = A.Runs(Catalogue);
			const int32 BeamType = Catalogue.Find(TEXT("beam"));
			int32 Count[3] = {0, 0, 0}, Wrong = 0;
			for (int32 I = 0; I < A.Parts.Num(); ++I)
			{
				const FPart& P = A.Parts[I];
				if (P.Type != BeamType)
				{
					Wrong += Runs[I] != INDEX_NONE;
					continue;
				}
				// The three beams of the spine run along it, far beside it only piers go sideways, only racks go down, and spokes go outwards.
				// Directly beside it are short arms to the docking ports and a wider piece of the industry: an arm has no beam before or after it.
				const int32 Beside = FMath::Abs(P.At.Y + 2);
				const bool bRow = A.Parts.ContainsByPredicate([&](const FPart& O) { return O.Type == BeamType && O.Frame == P.Frame && O.At.Y == P.At.Y && O.At.Z == P.At.Z && FMath::Abs(O.At.X - P.At.X) == MercatorGrid::Cell; });
				const int32 Before = Wrong;
				if (P.Frame > 0)
					Wrong += Runs[I] == 0;
				else if (Beside != 4 || Runs[I] != 1 || P.At.Z < -4)  // between two ways from the ports the spine is short, there a pier may go on through its side
					Wrong += Runs[I] != (P.At.Z < -4 ? 2 : Beside > 8 || (Beside == 8 && !bRow) ? 1 : 0);
				if (Wrong > Before)
					AddInfo(FString::Printf(TEXT("ACROSS frame %d at %s runs %d"), P.Frame, *P.At.ToString(), Runs[I]));
				++Count[Runs[I]];
			}
			TestEqual("beams that lie across", Wrong, 0);
			TestTrue("beams in all directions", Count[0] > 0 && Count[1] > 0 && Count[2] > 0);
			AddInfo(FString::Printf(TEXT("BEAMS Town: %d along the spine, %d sideways, %d up and down"), Count[0], Count[1], Count[2]));
			// labels need a free side: below a cargo rail there is none, and at the outer end of a pier there is
			int32 Rails = 0, Covered = 0, Ends = 0;
			for (int32 I = 0; I < A.Parts.Num(); ++I)
			{
				const FPart& P = A.Parts[I];
				if (P.Type != BeamType || P.Frame != 0 || Runs[I] != 1)
					continue;
				const bool bRail = A.Parts.ContainsByPredicate([&](const FPart& O) { return O.Type == Catalogue.Find(TEXT("cargo_rail")) && O.At == P.At + FIntVector(0, 0, 4); });
				Rails += bRail;
				Covered += bRail && !A.IsFree(I, 2, 1);
				Ends += bRail && (A.IsFree(I, 1, 1) || A.IsFree(I, 1, -1));
			}
			TestEqual("beams below a rail are covered", Covered, Rails);
			if (Catalogue.Builds(Catalogue.Find(TEXT("cargo_rail"))))
			{
				TestTrue("piers have rails", Rails > 0);
				TestEqual("every pier has one free end", Ends, 4);
			}
			TestTrue("a turned beam", FAssembly::Along(1).RotateVector(FVector(1, 0, 0)).Equals(FVector(0, 1, 0), 1e-6) && FAssembly::Along(2).RotateVector(FVector(1, 0, 0)).Equals(FVector(0, 0, 1), 1e-6));
		}

		// everything stands on what holds it and looks away from it
		auto Standing = [&](const FAssembly& A)
		{
			const TArray<FAssembly::FStand> Stands = A.Stands(Catalogue);
			TMap<FString, int32> Loose;
			for (int32 I = 0; I < A.Parts.Num(); ++I)
			{
				const FPart& P = A.Parts[I];
				const FAssembly::FStand& S = Stands[I];
				const FComponentType& T = Catalogue.Types[P.Type];
				TestTrue("two directions", S.Out != S.Run);
				if (T.Id == TEXT("ring_connector"))  // a wedge, it has its own shape
					continue;
				if (S.Holder == 0 && !P.IsCargo())
					++Loose.FindOrAdd(T.Id);
				// the shape fits into the box: turned to its place it has the size of the box
				TArray<int32> Side = {P.Size.X, P.Size.Y, P.Size.Z};
				Side.Sort();
				const FIntVector Shape = T.bEdge ? FIntVector(Side[1], Side[0], Side[2]) : T.bLong ? FIntVector(Side[2], Side[1], Side[0]) : Side[0] < Side[1] ? FIntVector(Side[1], Side[2], Side[0]) : FIntVector(Side[0], Side[1], Side[2]);
				const int32 Across = 3 - S.Out - S.Run;
				if (P.Size[S.Run] != Shape.X || P.Size[Across] != Shape.Y || P.Size[S.Out] != Shape.Z)
					AddError(FString::Printf(TEXT("%s: %s at %s does not fit into its box"), *A.Name, *T.Id, *P.At.ToString()));
				if (T.Id == TEXT("drive_engine"))
					TestTrue("engines push forwards", S.Out == 0 && S.Way == -1);
				if (T.Id == TEXT("cargo_rail") && P.At.Y != -2)
					TestTrue("a rail lies along its pier", S.Run == 1 && S.Out == 2);
			}
			for (const TPair<FString, int32>& L : Loose)
				AddError(FString::Printf(TEXT("%s: nothing holds %d of %s"), *A.Name, L.Value, *L.Key));
		};
		for (const FShipPlan& P : Designs.Ships)
			Standing(Factory.Ship(P));
		for (const FStationPlan& P : Designs.Stations)
			Standing(Factory.Station(P));

		// the neighbours decide how a block looks
		{
			auto Of = [&](const TCHAR* Id, const TArray<FIntVector>& Cells)
			{
				FAssembly A;
				A.bStation = true;
				for (const FIntVector& C : Cells)
					A.Add(Catalogue, Id, C * MercatorGrid::Cell);
				return A;
			};
			auto Has = [&](const FAssembly& A, const TCHAR* Shape, int32 Part = INDEX_NONE)
			{
				int32 N = 0;
				for (const FAssembly::FPiece& P : A.Pieces(Catalogue))
					N += P.Shape == Shape && (Part == INDEX_NONE || P.Part == Part);
				return N;
			};
			const FAssembly Line = Of(TEXT("beam"), {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}});
			TestEqual("a line has no knot", Has(Line, TEXT("frame_knot")), 0);
			TestEqual("the middle of a line is open to both ends", Has(Line, TEXT("frame_lattice"), 1), 4);
			const FAssembly Corner = Of(TEXT("beam"), {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {2, 1, 0}, {2, 2, 0}, {2, 3, 0}});
			TestEqual("one knot in a corner", Has(Corner, TEXT("frame_knot")), 1);
			const FAssembly Bundle = Of(TEXT("beam"), {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {0, 1, 0}, {1, 1, 0}, {2, 1, 0}, {0, 0, 1}, {1, 0, 1}, {2, 0, 1}, {0, 1, 1}, {1, 1, 1}, {2, 1, 1}});
			TestEqual("four lines side by side need no knot", Has(Bundle, TEXT("frame_knot")), 0);
			TestEqual("and are open between each other", Has(Bundle, TEXT("frame_lattice"), 1), 2);
			const FAssembly Way = Of(TEXT("passage"), {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {1, 1, 0}});
			TestEqual("a crossing of passages opens to three sides", Has(Way, TEXT("tube_arm"), 1), 3);
			// all pipes of a wing lead away from the spine
			{
				FAssembly Wing = Of(TEXT("beam"), {{0, 0, 0}, {1, 0, 0}});
				for (int32 X = 0; X < 2; ++X)
					for (int32 Y = 1; Y < 4; ++Y)
						Wing.Add(Catalogue, TEXT("radiator"), FIntVector(X * 4, Y * 4, 1));
				Wing.Add(Catalogue, TEXT("container"), FIntVector(-4, 4, 0));  // this one takes no heat
				int32 Wrong = 0;
				for (const FAssembly::FPiece& P : Wing.Pieces(Catalogue))
					Wrong += P.Shape == TEXT("radiator_panel") && !P.At.GetRotation().GetForwardVector().Equals(FVector(0, 1, 0), 1e-4);
				TestEqual("pipes across the wing", Wrong, 0);
				TestEqual("one pipe along the spine", Has(Wing, TEXT("radiator_root")), 2);
				TestEqual("one at the outer end", Has(Wing, TEXT("radiator_tip")), 2);
			}
			// two rows of solar panels share one mast on each side of the spine; it begins at the spine and ends at the tip
			for (const int32 Side : {1, -1})
			{
				FAssembly Wing = Of(TEXT("beam"), {{0, 0, 0}, {1, 0, 0}});
				for (int32 X = 0; X < 2; ++X)
					for (int32 Y = 1; Y < 4; ++Y)
						Wing.Add(Catalogue, TEXT("solar_panel"), FIntVector(X * 4, Side * Y * 4, 1));
				TestEqual("every panel", Has(Wing, TEXT("solar_panel")), 6);
				TestEqual("one mast", Has(Wing, TEXT("solar_mast")), 3);
				TestEqual("one foot of the mast", Has(Wing, TEXT("solar_root_a")) + Has(Wing, TEXT("solar_root_b")), 1);
				TestEqual("one tip of the mast", Has(Wing, TEXT("solar_tip_a")) + Has(Wing, TEXT("solar_tip_b")), 1);
				for (const FAssembly::FPiece& P : Wing.Pieces(Catalogue))
				{
					const double Outside = P.At.GetRotation().RotateVector(FVector(0, P.Shape.EndsWith(TEXT("_a")) ? 1 : -1, 0)).Y * Side;
					if (P.Shape.StartsWith(TEXT("solar_root")))
						TestTrue("the foot is at the spine", Outside < -0.9);
					if (P.Shape.StartsWith(TEXT("solar_tip")))
						TestTrue("the tip is outside", Outside > 0.9);
				}
			}
			// a row of homes in every direction: the band of windows ends only at the ends, on both long sides
			for (const FIntVector& Step : {FIntVector(1, 0, 0), FIntVector(0, 1, 0)})
			{
				const FAssembly Homes = Of(TEXT("quarters"), {Step * 0, Step, Step * 2});
				TestEqual("the window goes on in the middle", Has(Homes, TEXT("window_home_m"), 1), 2);
				TestEqual("one end", Has(Homes, TEXT("window_home_n")), 2);
				TestEqual("the other end", Has(Homes, TEXT("window_home_p")), 2);
				TestEqual("alone at the narrow sides", Has(Homes, TEXT("window_home_s")), 2);
				TestEqual("round only at the outer corners", Has(Homes, TEXT("skin_corner")), 8);
			}
			// a tube never ends in front of another one: whoever opens to a neighbour finds it open
			for (const FStationPlan& Plan : Designs.Stations)
			{
				const FAssembly A = Factory.Station(Plan);
				int32 Steps = 0;
				for (const FPart& P : A.Parts)
					for (const FPart& O : A.Parts)
					{
						const FString& One = Catalogue.Types[P.Type].Look, &Two = Catalogue.Types[O.Type].Look;
						if (One != TEXT("tube") || Two != TEXT("tube") || P.bInRing || O.bInRing || P.Frame != O.Frame)
							continue;
						const FIntVector Off = O.At - P.At;
						const int32 Far = FMath::Abs(Off.X) + FMath::Abs(Off.Y) + FMath::Abs(Off.Z);
						Steps += FMath::Max3(FMath::Abs(Off.X), FMath::Abs(Off.Y), FMath::Abs(Off.Z)) == MercatorGrid::Cell && Far > MercatorGrid::Cell && Far < 2 * MercatorGrid::Cell;
					}
				TestEqual(Plan.Name + TEXT(": passages that meet with a step"), Steps, 0);
			}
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

		// Small ones connect on all six sides: three in a row that turn a corner get power from a beam that touches only the first.
		for (int32 Side = 0; Side < 6; ++Side)
		{
			FAssembly Row;
			FIntVector Step = FIntVector::ZeroValue, Bend = FIntVector::ZeroValue;
			Step[Side / 2] = Side % 2 ? -1 : 1;
			Bend[(Side / 2 + 1) % 3] = 2;
			Row.Add(Catalogue, TEXT("beam"), FIntVector::ZeroValue);
			Row.Add(Catalogue, TEXT("reactor"), FIntVector(Side / 2 == 0 ? 0 : 4, Side / 2 == 0 ? -4 : 0, 0));
			FIntVector At = FIntVector::ZeroValue;
			At[Side / 2] = Side % 2 ? -2 : 4;
			Row.Add(Catalogue, TEXT("battery"), At);
			Row.Add(Catalogue, TEXT("computer"), At + Step * 2);
			Row.Add(Catalogue, TEXT("battery"), At + Step * 2 + Bend);
			const TArray<uint8> Lines = Row.Served(Catalogue);
			for (int32 I = 2; I < 5; ++I)
				TestTrue(FString::Printf(TEXT("small ones connect on side %d"), Side), (Lines[I] & 1) != 0);
			Row.Parts.RemoveAt(2);
			TestTrue("without the first one nothing arrives", (Row.Served(Catalogue)[2] & 1) == 0);
		}

		// the mouse finds the component under it, also in a ring that has turned
		const int32 First = Right.Hit(FVector(100, 0, 0), FVector(-1, 0, 0), {});
		TestEqual("from the front it is the docking port", First, 0);
		const FAssembly Town = Factory.Station(Designs.Stations[0]);
		const int32 InRing = Town.Parts.IndexOfByPredicate([&](const FPart& P) { return P.Type == Catalogue.Find(TEXT("thruster_block")) && P.bInRing; });  // the outermost
		const FTransform At = Town.Place(Town.Parts[InRing]);
		const FQuat Quarter(FVector::ForwardVector, UE_DOUBLE_HALF_PI);
		const FVector Outside = Quarter.RotateVector(At.GetLocation() + At.GetLocation().GetSafeNormal() * 0 + FVector(0, At.GetLocation().Y, At.GetLocation().Z).GetSafeNormal() * 400) + FVector(Town.Frames[1].X, 0, 0);
		const FVector Inwards = -FVector(0, Outside.Y, Outside.Z).GetSafeNormal();
		TestEqual("a turned ring", Town.Hit(Outside, Inwards, {0.0, 90.0}), InRing);
	}
	return true;
}

#endif
