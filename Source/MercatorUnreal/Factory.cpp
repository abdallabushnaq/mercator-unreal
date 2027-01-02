#include "Factory.h"
#include "RingKeeper.h"

#include "Algo/AnyOf.h"
#include "Algo/StableSort.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

using namespace MercatorGrid;

namespace
{
	/** A list of components with their numbers. */
	struct FBill
	{
		struct FItem { const TCHAR* Id; int32 Count; };
		TArray<FItem> Items;
		void Add(const TCHAR* Id, int32 Count) { if (Count > 0) Items.Add({Id, Count}); }
	};

	/** The space of one container, with a big component, two flat ones, or up to eight small ones. */
	struct FRoom
	{
		TArray<const TCHAR*> Inside;
		int32 Height = 4;
	};

	int32 PerPeople(int32 People, double Each, int32 Least = 1) { return FMath::Max(Least, FMath::CeilToInt(People / Each)); }

	/** What people need, on a ship and on a station. Passengers and people of a station share a block, four in each. A crew that lives on board for weeks has a deck of 30 m² for everybody. */
	FBill Living(int32 People, int32 Crew = 0, bool bShip = false)
	{
		FBill B;
		B.Add(TEXT("sickbay"), PerPeople(People, 100));
		B.Add(TEXT("workshop"), PerPeople(People, 100));
		B.Add(TEXT("galley"), PerPeople(People, bShip ? 20 : 40));
		B.Add(TEXT("shelter"), PerPeople(People, 40));
		B.Add(TEXT("airlock"), PerPeople(People, 100));
		B.Add(TEXT("rescue_capsule"), PerPeople(People, 20));
		B.Add(TEXT("quarters"), PerPeople(People - Crew, 4, 0) + PerPeople(Crew, 2, 0));
		return B;
	}

	/** The machines for air, water and warmth. The vital ones exist twice. */
	FBill LifeSupport(int32 People)
	{
		FBill B;
		B.Add(TEXT("air_cleaner"), PerPeople(People, 20, 2));
		B.Add(TEXT("water_recycler"), PerPeople(People, 20, 2));
		B.Add(TEXT("climate"), PerPeople(People, 20, 2));
		B.Add(TEXT("fire_protection"), PerPeople(People, 50, 2));
		B.Add(TEXT("water_splitter"), PerPeople(People, 50));
		B.Add(TEXT("computer"), PerPeople(People, 200, 2));
		return B;
	}

	/** Fills rooms in the order of the bill. Every size gets its own rooms, so that everything can be reached. */
	TArray<FRoom> Pack(const FCatalogue& Catalogue, const FBill& Bill)
	{
		TArray<FRoom> Rooms;
		int32 Open[5] = {-1, -1, -1, -1, -1};
		for (const FBill::FItem& Item : Bill.Items)
		{
			if (!Catalogue.Builds(Catalogue.Find(Item.Id)))
				continue;
			const FIntVector Size = Catalogue.Types[Catalogue.Find(Item.Id)].Size;
			const int32 Height = Size.Z, Fit = Size == FIntVector(4) ? 1 : Size == FIntVector(4, 4, 2) ? 2 : Size == FIntVector(2) ? 8 : 0;
			checkf(Fit > 0, TEXT("%s does not fit into a room"), Item.Id);
			const int32 Kind = Fit == 1 ? 0 : Fit == 2 ? 1 : 2;
			for (int32 I = 0; I < Item.Count; ++I)
			{
				if (Open[Kind] < 0 || Rooms[Open[Kind]].Inside.Num() >= Fit)
				{
					Open[Kind] = Rooms.AddDefaulted();
					Rooms.Last().Height = Height;
				}
				Rooms[Open[Kind]].Inside.Add(Item.Id);
			}
		}
		return Rooms;
	}

	/** Puts a room at a place. Up and Out say on which side the first small component has to be, so that it touches what holds it. */
	void PutRoom(FAssembly& A, const FCatalogue& Catalogue, const FRoom& Room, const FIntVector& At, bool bFarY, bool bFarZ, int32 Frame = 0, bool bInRing = false)
	{
		const int32 Number = A.Parts.Num();
		for (int32 I = 0; I < Room.Inside.Num(); ++I)
		{
			FIntVector Off = FIntVector::ZeroValue;
			const int32 S = Room.Height;
			if (S == 2 && Catalogue.Types[Catalogue.Find(Room.Inside[I])].Size.X == 4)
				Off.Z = I * 2;
			else if (S == 2)
				Off = FIntVector(I & 1, I >> 1 & 1, I >> 2 & 1) * 2;
			if (bFarY && Catalogue.Types[Catalogue.Find(Room.Inside[I])].Size.Y == 2)
				Off.Y = 2 - Off.Y;
			if (bFarZ && S == 2)
				Off.Z = 2 - Off.Z;
			A.Add(Catalogue, Room.Inside[I], At + Off, Frame, bInRing).Room = Number;
		}
	}

	/**
	 * Places for rooms around a row of beams, in opposite pairs. Side is how many beams lie left and right of the one in the middle.
	 * Every room touches a beam, because all lines run through the beams. A slice has 4 * Side + 4 places.
	 */
	TArray<FIntVector> Around(int32 Side)
	{
		TArray<FIntVector> Places;
		auto Pair = [&](int32 Y, int32 Z)
		{
			Places.Add(FIntVector(0, Y * Cell - 2, Z * Cell - 2));
			Places.Add(FIntVector(0, -Y * Cell - 2, -Z * Cell - 2));
		};
		Pair(Side + 1, 0);
		for (int32 K = 0; K <= Side; ++K)
		{
			Pair(K, 1);
			if (K > 0)
				Pair(-K, 1);
		}
		return Places;
	}

	/** The rods that hold a shield, before and behind it. Edge is where the side of the beams is, X the place of the shield. */
	void ShieldRods(FAssembly& A, const FCatalogue& Catalogue, int32 X, int32 Edge)
	{
		for (const int32 At : {X + 2 - Cell, X + 3})  // they touch the shield, which is a quarter as thick as a block
			for (const FIntVector& Place : {FIntVector(At, Edge, -2), FIntVector(At, -Edge - Cell, -2), FIntVector(At, -2, 2), FIntVector(At, -2, -6)})
				A.Add(Catalogue, TEXT("shield_rods"), Place).bTurned = At > X;
	}

	/** Slices of rooms around the axis. Centre is the component in the middle, with Side more of them left and right. Sign: +1 builds to +X. Returns the new end. */
	int32 Slices(FAssembly& A, const FCatalogue& Catalogue, const TArray<FRoom>& Rooms, const TCHAR* Centre, int32 X, int32 Sign, int32 Side)
	{
		const TArray<FIntVector> Places = Around(Side);
		for (int32 First = 0; First < Rooms.Num(); First += Places.Num())
		{
			const int32 At = Sign > 0 ? X : X - Cell;
			for (int32 K = -Side; K <= Side; ++K)
				A.Add(Catalogue, Centre, FIntVector(At, K * Cell - 2, -2));
			for (int32 I = First; I < FMath::Min(Rooms.Num(), First + Places.Num()); ++I)
			{
				const FIntVector P = Places[I - First];
				PutRoom(A, Catalogue, Rooms[I], P + FIntVector(At, 0, 0), P.Y < -2, P.Z < -2);
			}
			X += Sign * Cell;
		}
		return X;
	}

	/** Engines sit in a square: Side in a row, without the middle or without the corners. */
	struct FEnginePattern
	{
		int32 Count, Side;
		bool Has(int32 Y, int32 Z) const
		{
			const bool bCorner = (Y == 0 || Y == Side - 1) && (Z == 0 || Z == Side - 1);
			const bool bMiddle = Side % 2 == 1 && Y == Side / 2 && Z == Side / 2;
			if (Count == 2)
				return Z == 0;
			return Count == Side * Side || (Count == Side * Side - 1 && !bMiddle) || (Count == Side * Side - 4 && !bCorner);
		}
	};
	const FEnginePattern EnginePatterns[] = {{2, 2}, {4, 2}, {8, 3}, {12, 4}, {16, 4}, {24, 5}, {32, 6}};

	/** The rules place everything, then the categories that wait are taken out. Rooms and wings leave them out before, so there are no gaps. */
	void LeaveOut(FAssembly& A, const FCatalogue& Catalogue)
	{
		A.Parts.RemoveAll([&](const FPart& P) { return !Catalogue.Builds(P.Type); });
		const int32 Tank = Catalogue.Find(TEXT("container_tank"));
		for (FPart& P : A.Parts)  // water and gas need a container that holds pressure
			if (P.Good != INDEX_NONE && Catalogue.Goods[P.Good].bTank)
				P.Type = Tank;
	}

	/** A place left and right where the arm of a station can hold the ship: on the passages, as far back as possible, and nothing may be in the way of the arm. */
	void Grapples(FAssembly& A, const FCatalogue& Catalogue)
	{
		const int32 Passage = Catalogue.Find(TEXT("passage"));
		for (const int32 Way : {1, -1})
		{
			const FPart* Best = nullptr;
			for (const FPart& P : A.Parts)
				if (P.Type == Passage && P.At.Z == -2 && (!Best || P.At.X < Best->At.X)
					&& !A.Parts.ContainsByPredicate([&](const FPart& O) { return O.At.X < P.At.X + 4 && O.At.X + O.Size.X > P.At.X && O.At.Z < 2 && O.At.Z + O.Size.Z > -2 && (Way > 0 ? O.At.Y >= P.At.Y + 4 : O.At.Y + O.Size.Y <= P.At.Y); }))
					Best = &P;
			if (!Best)
				continue;  // no free place, and the check of the least numbers says so
			const FIntVector At(Best->At.X + 1, Way > 0 ? Best->At.Y + 4 : Best->At.Y - 1, -1);
			A.Add(Catalogue, TEXT("grapple_fixture"), At, FIntVector(2, 1, 2));
		}
	}

	int32 Even(int32 N) { return N + N % 2; }

	/** The part of number I when All are shared by Num. */
	int32 Share(int32 All, int32 Num, int32 I) { return All * (I + 1) / Num - All * I / Num; }

	/** One number for every container: 2 of the first good and 1 of the second give 0 0 1. */
	TArray<int32> Goods(const TArray<int32>& Counts)
	{
		TArray<int32> Result;
		for (int32 G = 0; G < Counts.Num(); ++G)
			for (int32 I = 0; I < Counts[G]; ++I)
				Result.Add(G);
		return Result;
	}

	TArray<int32> Numbers(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<int32> N;
		for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(Field))
			N.Add((int32)V->AsNumber());
		return N;
	}
}

FDesigns FDesigns::Load()
{
	FDesigns D;
	FString Text;
	TSharedPtr<FJsonObject> Data;
	FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/designs.json")));
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) || !Data)
		return D;
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("ships")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FShipPlan& P = D.Ships.AddDefaulted_GetRef();
		P.Name = O->GetStringField(TEXT("name"));
		P.Containers = (int32)O->GetNumberField(TEXT("containers"));
		P.Crew = (int32)O->GetNumberField(TEXT("crew"));
		P.Passengers = (int32)O->GetNumberField(TEXT("passengers"));
		O->TryGetNumberField(TEXT("thrusters"), P.Thrusters);
		P.Cargo = Numbers(O, TEXT("cargo"));
	}
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("stations")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FStationPlan& P = D.Stations.AddDefaulted_GetRef();
		P.Name = O->GetStringField(TEXT("name"));
		P.People = (int32)O->GetNumberField(TEXT("people"));
		P.Food = O->GetNumberField(TEXT("food"));
		P.Berths = (int32)O->GetNumberField(TEXT("berths"));
		P.Pier = (int32)O->GetNumberField(TEXT("pier"));
		P.bIce = O->GetBoolField(TEXT("ice"));
		const TArray<TSharedPtr<FJsonValue>>& Dust = O->GetArrayField(TEXT("dust"));
		P.Dust = FLinearColor(Dust[0]->AsNumber(), Dust[1]->AsNumber(), Dust[2]->AsNumber());
		P.Thick = O->GetNumberField(TEXT("thick"));
		const TSharedPtr<FJsonObject> Stone = O->GetObjectField(TEXT("asteroid"));
		P.AsteroidName = Stone->GetStringField(TEXT("name"));
		P.AsteroidSize = Stone->GetNumberField(TEXT("size"));
		const TArray<TSharedPtr<FJsonValue>>& Colour = Stone->GetArrayField(TEXT("color"));
		P.AsteroidColour = FLinearColor(Colour[0]->AsNumber(), Colour[1]->AsNumber(), Colour[2]->AsNumber());
		for (const TSharedPtr<FJsonValue>& M : O->GetArrayField(TEXT("makes")))
			P.Makes.Add(M->AsString());
		for (const TSharedPtr<FJsonValue>& S : O->GetArrayField(TEXT("docked")))
			P.Docked.Add(S->AsString());
	}
	return D;
}

double FFactory::Acceleration(const FAssembly& Ship) const
{
	return Ship.Count(Catalogue, TEXT("drive_engine")) * ThrustPerEngine / Ship.Mass(Catalogue, true);
}

FFactory::FEnergy FFactory::Energy(const FAssembly& A) const
{
	return {A.Count(Catalogue, TEXT("reactor")) * ReactorKilowatts, A.Count(Catalogue, TEXT("solar_panel")) * PanelKilowatts, A.Count(Catalogue, TEXT("battery")) * BatteryMegawattHours};
}

FAssembly FFactory::Ship(const FShipPlan& Plan) const
{
	const int32 People = Plan.Crew + Plan.Passengers;
	const bool bWide = Plan.Containers > 24;
	// containers lie directly on the beam, or on clamps between them
	const int32 Clamped = Catalogue.Builds(Catalogue.Find(TEXT("container_clamp"))) ? 1 : 0;
	const int32 PerSlice = bWide ? 8 : 4, CargoEdge = (bWide ? 10 : 6) + Clamped;

	// more engines and tanks make the ship heavier, so this goes around until nothing changes
	const FEnginePattern* Engines = &EnginePatterns[0];
	int32 Tanks = 1;
	FAssembly A;
	for (int32 Try = 0; Try < 20; ++Try)
	{
		A = FAssembly();
		A.Name = Plan.Name;
		const TArray<int32> Cargo = Goods(Plan.Cargo);
		int32 X = 0;  // the nose; everything is built backwards from here

		A.Add(Catalogue, TEXT("docking_port"), FIntVector(X -= 2, -2, -2));

		// the crew: one hull from the bridge to the tail, on a passage
		FBill Rooms;
		Rooms.Items.Append(Living(People, Plan.Crew, true).Items);
		Rooms.Items.Append(LifeSupport(People).Items);
		Rooms.Add(TEXT("sensors"), 2);
		Rooms.Add(TEXT("battery"), 2);
		Rooms.Add(TEXT("power_distributor"), 2);
		Rooms.Add(TEXT("repair_robot"), 1);
		TArray<FRoom> Crew = Pack(Catalogue, Rooms);
		// The bridge is alone in front, so it sees everything. Behind it come the quarters, then the galley, then all other rooms for people.
		// Machines and the bottles for the thrusters never lie between them: in a small ship they are below, in a large one behind.
		auto Order = [&](const FRoom& R)
		{
			const FComponentType& T = Catalogue.Types[Catalogue.Find(R.Inside[0])];
			return T.Id == TEXT("quarters") ? 0 : T.Look == TEXT("home") ? 1 : T.bWalk ? 2 : 3;
		};
		Algo::StableSort(Crew, [&](const FRoom& L, const FRoom& R) { return Order(L) < Order(R); });
		TArray<FRoom> Machinery;
		for (int32 I = 0; I < (Plan.Thrusters > 4 ? 4 : 2); ++I)
			Machinery.Add({{TEXT("gas_bottles")}});
		const int32 CrewSide = Crew.Num() > 40 ? 2 : Crew.Num() > 8 ? 1 : 0;
		for (int32 I = 0; I < Crew.Num();)
			if (Order(Crew[I]) == 3)
			{
				Machinery.Add(Crew[I]);
				Crew.RemoveAt(I);
			}
			else
				++I;
		const int32 Front = X - Cell;
		A.Add(Catalogue, TEXT("passage"), FIntVector(X -= Cell, -2, -2));
		A.Add(Catalogue, TEXT("bridge"), FIntVector(X, -2, 2));
		auto Take = [&](TArray<FRoom>& From, int32 Row, bool bBelow)
		{
			if (From.IsEmpty())
				return;
			if (Row != 0 && !A.Parts.ContainsByPredicate([&](const FPart& P) { return P.At == FIntVector(X, Row * Cell - 2, -2); }))
				A.Add(Catalogue, TEXT("passage"), FIntVector(X, Row * Cell - 2, -2));
			PutRoom(A, Catalogue, From[0], FIntVector(X, Row * Cell - 2, bBelow ? -6 : 2), false, bBelow);
			From.RemoveAt(0);
		};
		Take(Machinery, 0, true);
		while (!Crew.IsEmpty() || !Machinery.IsEmpty())
		{
			A.Add(Catalogue, TEXT("passage"), FIntVector(X -= Cell, -2, -2));
			for (int32 N = 0; N < 2 * CrewSide + 1; ++N)  // from the middle to the sides, above and below
			{
				const int32 Row = (N + 1) / 2 * (N % 2 ? 1 : -1);
				Take(Crew.IsEmpty() ? Machinery : Crew, Row, false);
				Take(CrewSide == 0 || Crew.IsEmpty() ? Machinery : Crew, Row, true);
			}
		}

		// Thrusters turn the ship, so they are as far from the middle as possible: two at the nose and two at the engines, left and right, where the player sees them.
		// Their arms reach past everything, no jet may hit the ship.
		auto Thrusters = [&](int32 AtX, int32 From, int32 Past, bool bNose)
		{
			int32 Arm = From;
			for (; Arm < Past; Arm += Cell)
				for (const int32 At : {Arm, -Arm - Cell})
					A.Add(Catalogue, TEXT("beam"), FIntVector(AtX, At, -2));
			for (const int32 At : {Arm, -Arm - Cell})
			{
				A.Add(Catalogue, TEXT("thruster_block"), FIntVector(AtX, At, -2));
				A.Add(Catalogue, TEXT("position_lamp"), FIntVector(AtX + 1, At > 0 ? Arm - 2 : 1 - Arm, 2));
				if (bNose)  // it lights the port when the ship docks
					A.Add(Catalogue, TEXT("searchlight"), FIntVector(AtX + 3, At > 0 ? Arm - 2 : 1 - Arm, 2));
			}
			return Arm;
		};
		// A heavy ship has four more, above and below, so at each end they form a cross. No jet hits another block: every block is alone in its direction, and none blows inwards.
		const bool bCross = Plan.Thrusters > 4;
		auto Upright = [&](int32 AtX, int32 Past)
		{
			int32 High = 2;
			for (; High < Past; High += Cell)
				for (const int32 At : {High, -High - Cell})
					A.Add(Catalogue, TEXT("beam"), FIntVector(AtX, -2, At));
			for (const int32 At : {High, -High - Cell})
				A.Add(Catalogue, TEXT("thruster_block"), FIntVector(AtX, -2, At));
		};
		const int32 Arm = Thrusters(Front, 2, FMath::Max(CargoEdge, 2 + CrewSide * Cell) + 1, true);
		A.Add(Catalogue, TEXT("antenna"), FIntVector(Front + 1, -5, 2));  // beside the bridge, on the arm of the thrusters

		if (bCross)
		{
			A.Add(Catalogue, TEXT("beam"), FIntVector(X -= Cell, -2, -2));  // behind the crew, the bridge is in the way at the nose
			Upright(X, Arm);
		}

		// Solar panels in front of the cargo, far from the hot radiators. They reach as far as the arms of the thrusters, no jet hits them.
		// Two rows on each side share a mast, that is more than enough for the crew.
		const int32 Reach = (Arm - 2) / Cell;
		for (int32 Panels = FMath::CeilToInt(People * AliveKilowatts / PanelKilowatts); Panels > 0; Panels -= 4 * Reach)
			for (int32 Row = 0; Row < 2; ++Row)
			{
				A.Add(Catalogue, TEXT("beam"), FIntVector(X -= Cell, -2, -2));
				for (int32 I = 0; I < Reach; ++I)
				{
					A.Add(Catalogue, TEXT("solar_panel"), FIntVector(X, 2 + I * Cell, 0));
					A.Add(Catalogue, TEXT("solar_panel"), FIntVector(X, -2 - (I + 1) * Cell, 0));
				}
			}

		for (int32 I = 0; I < Plan.Containers; ++I)
		{
			if (I % PerSlice == 0)
			{
				X -= Cell;
				for (int32 K = bWide ? -1 : 0; K <= (bWide ? 1 : 0); ++K)
					A.Add(Catalogue, TEXT("beam"), FIntVector(X, K * Cell - 2, -2));
			}
			// left, right, then above and below, always in opposite pairs
			const int32 K = I % PerSlice, Side = K % 2 ? -1 : 1;
			FIntVector At, Clamp, Flat;
			if (K < 2)
			{
				Flat = FIntVector(4, 1, 4);
				Clamp = FIntVector(X, Side > 0 ? CargoEdge - 5 : 4 - CargoEdge, -2);
				At = FIntVector(X, Side > 0 ? CargoEdge - 4 : -CargoEdge, -2);
			}
			else
			{
				const int32 Row = !bWide ? 0 : (K / 2 - 2) * Side;
				Flat = FIntVector(4, 4, 1);
				Clamp = FIntVector(X, Row * Cell - 2, Side > 0 ? 2 : -3);
				At = FIntVector(X, Row * Cell - 2, Side > 0 ? 2 + Clamped : -6 - Clamped);
			}
			A.Add(Catalogue, TEXT("container_clamp"), Clamp, Flat);
			if (Cargo.IsValidIndex(I))
				A.Add(Catalogue, TEXT("container"), At).Good = Cargo[I];
		}

		// beside the beam, so there are always two that balance each other
		const int32 Reactors = Even(1 + People / 40 + Engines->Count / 24);
		const int32 PerSide = (Even(FMath::CeilToInt(Engines->Count * 0.65) + Reactors * 2)) / 2;
		const int32 InRow = (Arm - 2) / Cell;  // the wings end before the jets of the thrusters
		for (int32 Done = 0; Done < PerSide; Done += InRow)
		{
			X -= Cell;
			A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
			for (int32 I = 0; I < FMath::Min(InRow, PerSide - Done); ++I)
			{
				A.Add(Catalogue, TEXT("radiator"), FIntVector(X, 2 + I * Cell, 0));
				A.Add(Catalogue, TEXT("radiator"), FIntVector(X, -2 - (I + 1) * Cell, 0));
			}
		}

		FBill Water;
		Water.Add(TEXT("water_tank"), Tanks);
		X = Slices(A, Catalogue, Pack(Catalogue, Water), TEXT("beam"), X, -1, Tanks > 8 ? 1 : 0);

		FBill Machines;
		Machines.Add(TEXT("reactor"), Reactors);
		Machines.Add(TEXT("gas_bottles"), bCross ? 4 : 2);  // for the thrusters at the engines
		Machines.Add(TEXT("pump"), FMath::Max(2, Engines->Count / 2));
		Machines.Add(TEXT("fuel_tank"), FMath::Max(2, Even(Engines->Count / 8)));
		Machines.Add(TEXT("power_distributor"), 2);
		Machines.Add(TEXT("battery"), 2);
		const TArray<FRoom> Behind = Pack(Catalogue, Machines);
		const int32 Broad = Behind.Num() > 8 ? 1 : 0;

		// Crew and cargo are in the shadow of the shield, only the beam with its lines goes through.
		// It stands alone in the middle of a bare piece of the beam, rods hold it: distance is the best shield after mass.
		for (int32 I = 0; I < 3; ++I)
			A.Add(Catalogue, TEXT("beam"), FIntVector(X -= Cell, -2, -2));
		ShieldRods(A, Catalogue, X + Cell, 2);
		const int32 Wide = Engines->Side > 3 || Broad ? 2 : 1;
		for (int32 Y = -Wide; Y <= Wide; ++Y)
			for (int32 Z = -Wide; Z <= Wide; ++Z)
				if (Y != 0 || Z != 0)
					A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X + Cell + 2, Y * Cell - 2, Z * Cell - 2));
		X = Slices(A, Catalogue, Behind, TEXT("beam"), X, -1, Broad);

		// the other two thrusters, wider than shield, cargo and engines, and as wide as those at the nose, so their jets pass the radiators
		X -= Cell;
		A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
		const int32 Last = Thrusters(X, 2, FMath::Max(Arm, FMath::Max3(Wide * Cell + 2, CargoEdge, Engines->Side * Cell / 2) - 1), false);
		if (bCross)
			Upright(X, Last);
		else
			A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X + 1, 0, 2));

		X -= Cell;
		const int32 Side = Engines->Side, Corner = -Side * Cell / 2, High = Engines->Count == 2 ? 1 : Side;
		for (int32 Y = 0; Y < Side; ++Y)
			for (int32 Z = 0; Z < High; ++Z)
			{
				const FIntVector At(X, Corner + Y * Cell, High == 1 ? -2 : Corner + Z * Cell);
				A.Add(Catalogue, TEXT("beam"), At);
				if (Engines->Has(Y, Z))
					A.Add(Catalogue, TEXT("drive_engine"), At - FIntVector(6, 0, 0));
			}
		Grapples(A, Catalogue);
		LeaveOut(A, Catalogue);

		// is it enough?
		const double Arrives = A.Mass(Catalogue, true);
		A.Water = Arrives * WaterPerTon();
		const int32 NeedTanks = Even(FMath::CeilToInt(A.Water / WaterInTank));
		const int32 NeedEngines = FMath::CeilToInt((Arrives + A.Water) / TonsPerEngine);
		const FEnginePattern* Better = Algo::FindByPredicate(EnginePatterns, [&](const FEnginePattern& P) { return P.Count >= NeedEngines; });
		if (!Better)
			Better = &EnginePatterns[UE_ARRAY_COUNT(EnginePatterns) - 1];
		if (NeedTanks <= Tanks && Better->Count <= Engines->Count)
			break;
		Tanks = FMath::Max(Tanks, NeedTanks);
		if (Better->Count > Engines->Count)
			Engines = Better;
	}
	return A;
}

namespace
{
	/** Blocks from one side of a ring to the other. */
	constexpr int32 RingWide = 5;

	/** Rings come in two sizes: cells from the hub to the ceiling, and how many straight parts go around, so that in both only a thin joint of 0.1 m is left between two parts. */
	struct FRingSize { int32 Spoke, Straight; };
	const FRingSize RingSizes[] = {{26, 172}, {34, 220}};

	FAssemblyFrame MakeRing(FRingSize Size)
	{
		FAssemblyFrame F;
		F.Ceiling = 7 + Size.Spoke * Cell;
		F.Straight = Size.Straight;
		F.Cells = FFactory::RingCells;
		const double Floor = (F.Ceiling + FFactory::RingFloors * Cell) * Metres;
		const double PerMinute = 60.0 / UE_DOUBLE_TWO_PI;
		F.TurnsPerMinute = FMath::Min(FFactory::FastestRing, FMath::Sqrt(FFactory::RingWeight * 9.81 / Floor) * PerMinute);
		F.Gravity = FMath::Square(F.TurnsPerMinute / PerMinute) * Floor / 9.81;
		return F;
	}
}

int32 FFactory::Refineries(const FStationPlan& Plan) { return Even(PerPeople(Plan.People, 60, 2)); }

int32 FFactory::Factories(const FStationPlan& Plan) const
{
	// a station that sells only food, water or raw material still has a small one for its own repairs
	const bool bSells = Plan.Makes.ContainsByPredicate([&](const FString& M) { return !Catalogue.Goods[Catalogue.FindGood(M)].From.IsEmpty(); });
	return bSells ? Even(PerPeople(Plan.People, 40, 2)) : 2;
}

FStores FFactory::Stores(const FStationPlan& Plan) const
{
	FStores S;
	S.Sale.SetNumZeroed(Catalogue.Goods.Num());
	S.Own.SetNumZeroed(Catalogue.Goods.Num());
	S.Work.SetNumZeroed(Catalogue.Goods.Num());
	for (int32 I = 0; I < Plan.Makes.Num(); ++I)
		S.Sale[Catalogue.FindGood(Plan.Makes[I])] += Share(SalePerBerth * Plan.Berths, Plan.Makes.Num(), I);
	// what people use until the next harvest or the next ship; what is made here comes anyway, except food, because a harvest can fail
	const int32 Food = Catalogue.FindGood(TEXT("Food"));
	for (int32 G = 0; G < Catalogue.Goods.Num(); ++G)
		if (Catalogue.Goods[G].People > 0 && (G == Food || !Plan.Makes.Contains(Catalogue.Goods[G].Name)))
			S.Own[G] += PerPeople(Plan.People, Catalogue.Goods[G].People);
	// one container of material for every refinery and factory
	S.Work[Catalogue.FindGood(TEXT("Ore"))] += Refineries(Plan);
	TArray<int32> Material;
	for (const FString& M : Plan.Makes)
		Material.Append(Catalogue.Goods[Catalogue.FindGood(M)].From);
	if (Material.IsEmpty())
		Material.Add(Catalogue.FindGood(TEXT("Metal")));
	for (int32 I = 0; I < Material.Num(); ++I)
		S.Work[Material[I]] += Share(Factories(Plan), Material.Num(), I);
	S.PeopleTanks = Even(PerPeople(Plan.People, 50));
	S.ShipTanks = TanksPerBerth * Plan.Berths;
	return S;
}

FAssembly FFactory::Station(const FStationPlan& Plan) const
{
	const FStores Stores = this->Stores(Plan);
	FAssembly A;
	A.Name = Plan.Name;
	A.bStation = true;
	int32 X = 0;  // the asteroid; everything is built away from it
	// the spine is a bundle of the same beams that ships have; Edge is where its side is
	const int32 Bundle = Plan.People > 300 ? 1 : 0, Edge = 2 + Bundle * Cell;

	auto Section = [&](const FBill& Bill)
	{
		const TArray<FRoom> Rooms = Pack(Catalogue, Bill);
		const int32 Side = FMath::Max(Bundle, Rooms.Num() <= 8 ? 0 : Rooms.Num() <= 32 ? 1 : Rooms.Num() <= 100 ? 2 : 3);
		X = Slices(A, Catalogue, Rooms, TEXT("beam"), X, 1, Side);
		return Side;
	};
	int32 Beams = 0;
	// from the docks to the rings people go through the middle of the spine, so there it is a passage
	const TCHAR* Core = TEXT("beam");
	auto Spine = [&](int32 Units, bool bLights = true, bool bThin = false)
	{
		for (const int32 End = X + Units; X < End; X += Cell)
		{
			for (int32 K = bThin ? 0 : -Bundle; K <= (bThin ? 0 : Bundle); ++K)
				A.Add(Catalogue, K == 0 ? Core : TEXT("beam"), FIntVector(X, K * Cell - 2, -2));
			// sunlight leaves deep shadows, a station needs its own light
			if (bLights && Beams++ % 8 == 4)
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(X + 1, 0, 2)).Aim = FVector(1, 0, -0.07);  // along the spine
		}
	};

	// what the asteroid gives, and what is made of it
	FBill Work;
	Work.Add(TEXT("mine"), Even(PerPeople(Plan.People, 150, 2)));
	Work.Add(TEXT("ice_melter"), !Plan.bIce ? 0 : Even(PerPeople(Plan.People, Plan.Makes.Contains(TEXT("Water")) ? 40 : 150, 2)));
	Work.Add(TEXT("refinery"), Refineries(Plan));
	Work.Add(TEXT("factory"), Factories(Plan));
	Section(Work);
	TArray<int32> Products;
	for (const FString& M : Plan.Makes)
		if (const int32 G = Catalogue.FindGood(M); !Catalogue.Goods[G].From.IsEmpty())
			Products.Add(G);
	if (Products.IsEmpty())
		Products.Add(Catalogue.FindGood(TEXT("Machines")));  // spare parts for itself
	const int32 FactoryType = Catalogue.Find(TEXT("factory"));
	int32 Made = 0;
	for (FPart& P : A.Parts)
		if (P.Type == FactoryType)
			P.Makes = Products[Made++ * Products.Num() / Factories(Plan)];

	// energy: 2 kW for everybody, and 8 kW for the lamps over the plants
	const double Kilowatts = Plan.People * (LifeKilowatts + 8.0 * Plan.Food);
	const int32 Reactors = 1 + FMath::CeilToInt(Kilowatts / ReactorKilowatts);
	FBill Machines;
	Machines.Add(TEXT("reactor"), Reactors);
	Machines.Add(TEXT("gas_bottles"), 2 + Plan.Berths);
	Machines.Add(TEXT("pump"), 2 + Reactors);
	Machines.Add(TEXT("fuel_tank"), 2);
	Machines.Add(TEXT("air_tank"), 2);  // for docks and bridge, the rings have their own
	// enough to keep everybody alive for three days, or to run everything for an hour: so long it takes to start another reactor
	Machines.Add(TEXT("battery"), FMath::Max(4, Even(FMath::CeilToInt(FMath::Max(Plan.People * AliveKilowatts * AliveHours, Kilowatts) / 1000 / BatteryMegawattHours))));
	Machines.Add(TEXT("power_distributor"), 2 + Reactors);
	Machines.Add(TEXT("repair_robot"), 2);
	const int32 Wide = FMath::Max(2, Section(Machines) + 1);
	Spine(3 * Cell, false);
	ShieldRods(A, Catalogue, X - 2 * Cell, Edge);
	for (int32 Y = -Wide; Y <= Wide; ++Y)
		for (int32 Z = -2; Z <= 2; ++Z)
			if (Z != 0 || FMath::Abs(Y) > Bundle)  // the spine with its lines goes through
				A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X - 2 * Cell + 2, Y * Cell - 2, Z * Cell - 2));

	// Wings left and right of the spine, so many rows of panels in each. Between two wings is a gap.
	auto Wings = [&](const TCHAR* Id, int32 Count, int32 Rows, int32 Least, int32 Most, int32 Gap)
	{
		const int32 PerSide = Catalogue.Builds(Catalogue.Find(Id)) ? FMath::DivideAndRoundUp(Count, 2) : 0, Longest = FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(PerSide * 1.0)), Least, Most);
		const int32 Number = FMath::DivideAndRoundUp(PerSide, Longest * Rows);
		for (int32 Done = 0; Done < PerSide; Done += Longest * Rows)
		{
			if (Done > 0 && Gap > 0)
				Spine(Gap * Cell);
			Spine(Rows * Cell);
			// single wings are all equally long; rows without a gap are one large area, there the last one may be shorter
			const int32 Long = Gap > 0 ? FMath::DivideAndRoundUp(PerSide, Number * Rows) : FMath::Min(Longest, FMath::DivideAndRoundUp(PerSide - Done, Rows));
			for (int32 Row = 1; Row <= Rows; ++Row)
				for (int32 I = 0; I < Long; ++I)
				{
					A.Add(Catalogue, Id, FIntVector(X - Row * Cell, Edge + I * Cell, 0));
					A.Add(Catalogue, Id, FIntVector(X - Row * Cell, -Edge - (I + 1) * Cell, 0));
				}
		}
	};
	// The sun cannot replace a reactor out here, but it keeps everybody alive. The thin panels are far from the jets of the ships, so the radiators come after them.
	Spine(Cell);
	Wings(TEXT("solar_panel"), FMath::CeilToInt(Plan.People * AliveKilowatts / PanelKilowatts), 2, 5, 14, 1);
	Spine(2 * Cell);
	Wings(TEXT("radiator"), Even(FMath::CeilToInt(Kilowatts / 120.0) + 2 * Reactors), 1, 4, 12, 0);
	Spine(Cell);

	// Docks: ships lie at right angles to the spine, the nose to it and the drive away from it. Every ship has a pier on its right.
	const TArray<int32> Stock = Goods(Stores.Sale);
	int32 Stored = 0;
	const int32 Clamped = Catalogue.Builds(Catalogue.Find(TEXT("container_clamp"))) ? 1 : 0, Railed = Catalogue.Builds(Catalogue.Find(TEXT("cargo_rail"))) ? 1 : 0;
	const int32 PierCells = FMath::Max(14, Plan.Pier), Pairs = (Plan.Berths + 1) / 2;
	Spine(2 * Cell);
	const int32 Docks = X;
	Core = TEXT("passage");
	Spine(Pairs * BerthPitch);
	for (int32 B = 0; B < Plan.Berths; ++B)
	{
		const int32 Side = B % 2 ? -1 : 1;
		// all of it fits on the cells of the spine, otherwise the passages would not meet: Ship - 2 and Pier - 2 are cells
		const int32 Ship = Docks + HalfShip + 4 + B / 2 * BerthPitch, Pier = Ship + 24;
		// mirrors a box to the other side of the spine
		auto Put = [&](const TCHAR* Id, int32 AtX, int32 Y, int32 Z, const FIntVector& Size) -> FPart&
		{
			return A.Add(Catalogue, Id, FIntVector(AtX, Side > 0 ? Y : -Y - Size.Y, Z), Size);
		};
		// a way for people from the port through the spine, it takes the place of the beams there
		for (FPart& P : A.Parts)
			if (P.Type == Catalogue.Find(TEXT("beam")) && P.At.Z == -2 && P.At.Y + 2 == Side * Cell && P.At.X == Ship - 2)
				P.Type = Catalogue.Find(TEXT("passage"));
		Put(TEXT("passage"), Ship - 2, Edge, -2, FIntVector(4));
		Put(TEXT("docking_port"), Ship - 2, Edge + Cell, -2, FIntVector(4, 2, 4));
		A.Berths.Add({FIntVector(Ship, Side * (Edge + 6), 0), Side, FVector(Pier, Side * (Edge + (PierCells - 0.5) * Cell), 2 + Railed)});
		// tugs stand on the pier between the crane and the lamps, not too near to each other: four, so that every side of a ship can have one
		const int32 Lit[] = {2, PierCells / 2 + 1, PierCells - 2};
		TArray<int32> Possible, Nests;
		for (int32 I = 4; I < PierCells - 2; ++I)
			if (FMath::Abs(I - 7) > 1 && !Algo::AnyOf(Lit, [&](int32 L) { return FMath::Abs(I - L) <= 1; }) && (Possible.IsEmpty() || I - Possible.Last() >= 2))
				Possible.Add(I);
		const int32 Tugs = FMath::Min(Possible.Num(), 4);
		for (int32 I = 0; I < Tugs; ++I)
			Nests.Add(Possible[I]);  // near the station, there the ships have their cargo
		for (int32 I = 0; I < PierCells; ++I)
		{
			const int32 Y = Edge + I * Cell;
			Put(TEXT("beam"), Pier - 2, Y, -2, FIntVector(4));
			const bool bNest = Nests.Contains(I) && Catalogue.Builds(Catalogue.Find(TEXT("cargo_tug")));
			Put(bNest ? TEXT("tug_dock") : TEXT("cargo_rail"), Pier - 2, Y, 2, FIntVector(4, 4, 1));
			if (bNest)
				Put(TEXT("cargo_tug"), Pier - 3, Y - 1, 3, FIntVector(6, 6, 2));
			// containers beside and below the pier; the first places stay free as a way to the spine
			for (int32 Low = 0; Low < 2; ++Low)
				if (I >= 2)
				{
					const bool bFull = Stored < Stock.Num() && Stored * Plan.Berths < Stock.Num() * (B + 1);  // the others are free for what ships bring
					Put(TEXT("container_clamp"), Low ? Pier - 2 : Pier + 2, Y, Low ? -3 : -2, Low ? FIntVector(4, 4, 1) : FIntVector(1, 4, 4));
					Put(TEXT("container"), Low ? Pier - 2 : Pier + 2 + Clamped, Y, Low ? -6 - Clamped : -2, FIntVector(4));
					A.Parts.Last().Berth = B;
					A.Parts.Last().bGone = !bFull;
					A.Parts.Last().Good = bFull ? Stock[Stored++] : INDEX_NONE;
				}
		}
		Put(TEXT("crane"), Pier - 2, Edge + 7 * Cell, 3, FIntVector(4));
		// folded against the pier, so that the widest ship can come in
		Put(TEXT("berthing_arm"), Pier - 4, Edge + 9 * Cell, -1, FIntVector(2, 14, 2));
		// lamps along the pier, all of them shine on the ship
		for (const int32 I : Lit)
			Put(TEXT("flood_light"), Pier - 1, Edge + I * Cell + 1, 2 + Railed, FIntVector(1, 1, 3)).Aim = FVector(Ship - Pier, 0, -5);
		Put(TEXT("position_lamp"), Pier + 1, Edge + PierCells * Cell - 1, 2 + Railed, FIntVector(1));  // in the corner, beside the number of the dock
	}

	// the bridge is a control tower: on the first free place above the way to the docks, from there one sees every ship
	for (int32 At = Docks; At < X; At += Cell)
		if (!A.Parts.ContainsByPredicate([&](const FPart& P) { return P.At.X < At + Cell && P.At.X + P.Size.X > At && P.At.Y < 2 && P.At.Y + P.Size.Y > -2 && P.At.Z < 6 && P.At.Z + P.Size.Z > 2; }))
		{
			A.Add(Catalogue, TEXT("bridge"), FIntVector(At, -2, 2));
			break;
		}

	// What the industry and the ships need hangs below the spine, like the cargo of a ship around its beam. They stand still too, and nothing has weight here.
	const TArray<int32> Own = Goods(Stores.Work);
	const int32 Racks = X;
	int32 Tooth = X + 3 * Cell, Kept = 0, Watered = 0, Places = FMath::CeilToInt(Own.Num() / RackFilled);
	A.Add(Catalogue, TEXT("crane"), FIntVector(Racks, -2, -7));
	TSet<int32> Teeth;
	for (int32 N = 0; Places > 0 || Watered < Stores.ShipTanks; ++N, Tooth += 4 * Cell)
	{
		const bool bWater = Watered < Stores.ShipTanks && (N % 3 == 1 || Places <= 0);
		const int32 Lengths[] = {8, 5, 10, 6, 9, 4, 7};
		const int32 Long = bWater ? FMath::Min(5, FMath::DivideAndRoundUp(Stores.ShipTanks - Watered, 4)) : FMath::Min(Lengths[N % UE_ARRAY_COUNT(Lengths)], FMath::DivideAndRoundUp(Places, 4));
		// the free places are at the lower end; the last rack takes the rest
		const int32 Here = bWater ? 0 : FMath::Min(Places - Long * 4 <= 0 ? Long * 4 : FMath::CeilToInt(Long * 4 * RackFilled), Own.Num() - Kept);
		Teeth.Add(Tooth);
		for (int32 Level = 0; Level <= Long; ++Level)
		{
			const int32 Z = -2 - (Level + 1) * Cell;
			A.Add(Catalogue, TEXT("beam"), FIntVector(Tooth, -2, Z));
			if (Level == 0)  // space for the rail, and for lamps that shine down on the stores
			{
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(Tooth + 1, 2, Z + 1), FIntVector(1, 3, 1)).Aim = FVector(0, 0.15, -1);
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(Tooth + 1, -5, Z + 1), FIntVector(1, 3, 1)).Aim = FVector(0, -0.15, -1);
				continue;
			}
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 Way = Side % 2 ? -1 : 1, Off = Way > 0 ? 2 : -2;
				const bool bAlong = Side >= 2;
				auto Put = [&](const TCHAR* Id, int32 From, int32 Thick) -> FPart&
				{
					const int32 At = Way > 0 ? Off + From : Off - From - Thick;
					return bAlong ? A.Add(Catalogue, Id, FIntVector(Tooth + 2 + At, -2, Z), FIntVector(Thick, 4, 4)) : A.Add(Catalogue, Id, FIntVector(Tooth, At, Z), FIntVector(4, Thick, 4));
				};
				const int32 Number = (Level - 1) * 4 + Side;
				if (bWater)
				{
					if (Watered < Stores.ShipTanks)
					{
						Put(TEXT("water_tank"), 0, 4);
						++Watered;
					}
					continue;
				}
				Put(TEXT("container_clamp"), 0, 1);
				if (Number < Here)
					Put(TEXT("container"), Clamped, 4).Good = Own[Kept++];
			}
		}
		if (!bWater)
			Places -= Long * 4;
	}
	for (int32 At = Docks; At < Tooth - 2 * Cell; At += Cell)  // a rail below the spine, from the docks to the last rack
		if (!Teeth.Contains(At))
			A.Add(Catalogue, TEXT("cargo_rail"), FIntVector(At, -2, -3));

	// The rings. What people need decides how many rooms. The small ring is for outposts, very large stations get more rings.
	FBill Homes = LifeSupport(Plan.People);  // first, so it is near the lift
	Homes.Add(TEXT("common_room"), PerPeople(Plan.People, 40));
	Homes.Items.Append(Living(Plan.People).Items);
	Homes.Add(TEXT("greenhouse"), PerPeople(FMath::CeilToInt(Plan.People * Plan.Food), 3));
	const TArray<FRoom> Rooms = Pack(Catalogue, Homes);
	// homes need a window, so they are at the side walls; everything else can be in the middle, between the two streets
	auto IsHome = [&](const FRoom& R) { return Catalogue.Types[Catalogue.Find(R.Inside[0])].Look == TEXT("home"); };
	TArray<FRoom> Homely, Others;
	for (const FRoom& R : Rooms)
		(IsHome(R) ? Homely : Others).Add(R);
	// An arc is a village around its spoke, two floors high, and low farms on both sides of it.
	struct FArc { int32 Village = 1, Farms = 0; int32 Parts() const { return Village + Farms; } };
	constexpr int32 ShortestArc = 9;  // below it there must be space for stores and thrusters, also on the smallest station
	constexpr int32 InFarm = 3;  // greenhouses in one part of a farm, the other two blocks are the streets
	auto Needs = [&](int32 Arcs)
	{
		const int32 H = FMath::DivideAndRoundUp(Homely.Num(), Arcs), O = FMath::DivideAndRoundUp(Others.Num(), Arcs);
		FArc Result;
		Result.Village = FMath::DivideAndRoundUp(H, 2 * RingFloors) | 1;  // odd, so that the spoke is in the middle
		Result.Farms = Even(FMath::DivideAndRoundUp(FMath::Max(0, O - RingFloors * (Result.Village - 1)), InFarm));
		Result.Farms = FMath::Max(Result.Farms, Even(FMath::Max(0, ShortestArc - Result.Village)));
		return Result;
	};
	FAssemblyFrame Kind;
	int32 Spoke = 0, Rings = 0, Spokes = 0;
	FArc Arc;
	for (const FRingSize& Size : RingSizes)
	{
		Kind = MakeRing(Size);
		Spoke = Size.Spoke;
		for (Rings = 1; ; ++Rings)
		{
			Spokes = Needs(2 * Rings).Parts() * 2 <= Kind.Straight * 0.25 ? 2 : 4;
			Arc = Needs(Spokes * Rings);
			if (Arc.Parts() * Spokes <= Kind.Straight * RingFilled)
				break;
		}
		if (Rings == 1 && Spokes == 2)
			break;
	}
	const int32 Arcs = Rings * Spokes;
	for (int32 S = 0; S < Spokes; ++S)
		Kind.Spokes.Add(S * Kind.Slots() / Spokes + 1 + RingCells / 2);  // the cell in the middle of a part, its ceiling is at right angles to the spoke

	// far enough that the wheel never hides the docks, seen from above at 52 degrees
	Spine(FMath::Max(Tooth - Racks, FMath::CeilToInt((Kind.Ceiling + RingFloors * Cell) * 0.8 / Cell) * Cell));

	for (int32 R = 0; R < Rings; ++R)
	{
		if (R > 0)
			Spine(BetweenRings * Cell);
		FAssemblyFrame F = Kind;
		F.X = X + 12;
		// neighbours turn against each other, so the station itself stays still
		F.TurnsPerMinute *= R % 2 ? -1 : 1;
		const int32 Frame = A.Frames.Add(F);
		for (const int32 At : {F.X - 7, F.X + 3})
		{
			A.Add(Catalogue, TEXT("transfer_cabin"), FIntVector(At, -2, 2));
			A.Add(Catalogue, TEXT("transfer_cabin"), FIntVector(At, -2, -6));
		}
		Spine(24, false, true);  // the axle
		// four pieces around the spine, they do not touch it
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -7, 3), FIntVector(4, 10, 4), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, 3, -3), FIntVector(4, 4, 10), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -3, -7), FIntVector(4, 10, 4), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -7, -7), FIntVector(4, 4, 10), Frame);
		for (int32 S = 0; S < Spokes; ++S)
			for (int32 I = 0; I < Spoke; ++I)
			{
				const int32 Near = 7 + I * Cell, Direction = S * 4 / Spokes;
				const FIntVector At[] = {FIntVector(-2, Near, -2), FIntVector(-2, -2, Near), FIntVector(-2, -Near - Cell, -2), FIntVector(-2, -2, -Near - Cell)};
				A.Add(Catalogue, TEXT("spoke_lift"), At[Direction], Frame);
				for (int32 K = -Bundle; K <= Bundle; ++K)
					if (K != 0)
						A.Add(Catalogue, TEXT("beam"), At[Direction] + FIntVector(K * Cell, 0, 0), Frame);
			}
	}

	// the cells of an arc, the ones at the spoke first. The spoke stands on the middle of a part, and both ends are closed by a connector.
	TArray<int32> Ways;
	const int32 Step = Kind.Cells + 1, Reach = Arc.Parts() / 2 * Step + RingCells / 2;
	for (int32 Way = -Reach; Way <= Reach; ++Way)
		if ((Way + Reach + 1) % Step != 0)
			Ways.Add(Way);
	Algo::StableSort(Ways, [](int32 L, int32 R) { return FMath::Abs(L) < FMath::Abs(R); });
	auto Turned = [&](int32 InArc, int32 Way) { return (Kind.Spokes[InArc] + Way + Kind.Slots()) % Kind.Slots(); };
	// a floor is home, street, garden, street, home; in a farm there are greenhouses instead of homes
	const int32 HomesAt[] = {-10, 6}, Streets[] = {-6, 2};
	constexpr int32 Garden = -2;
	auto InVillage = [&](int32 Way) { return FMath::Abs(Way) <= Arc.Village / 2 * Step; };
	auto Highest = [&](int32 Way) { return InVillage(Way) ? 0 : RingFloors - 1; };  // floors are counted from the ceiling
	for (int32 C = 0; C < Arcs; ++C)
	{
		const int32 Frame = 1 + C % Rings;
		for (int32 I = 0; I <= Arc.Parts(); ++I)
		{
			const int32 Way = I * Step - Reach - 1;
			for (int32 Floor = FMath::Min(Highest(Way - 1), Highest(Way + 1)); Floor < RingFloors; ++Floor)
				A.Add(Catalogue, TEXT("ring_connector"), FIntVector(-10, Turned(C / Rings, Way) * Cell, Floor * Cell), Frame, true);
		}
		for (const int32 Way : Ways)
		{
			const int32 Y = Turned(C / Rings, Way) * Cell;
			for (int32 AtX = -10; AtX < 10; AtX += Cell)
				A.Add(Catalogue, TEXT("ring_floor"), FIntVector(AtX, Y, RingFloors * Cell), Frame, true);
			for (int32 Floor = Highest(Way); Floor < RingFloors; ++Floor)
			{
				for (const int32 AtX : Streets)  // with the lines for the rooms on both sides
					A.Add(Catalogue, TEXT("passage"), FIntVector(AtX, Y, Floor * Cell), Frame, true);
				if (Way == 0)
					A.Add(Catalogue, TEXT("passage"), FIntVector(Garden, Y, Floor * Cell), Frame, true);
			}
		}
	}
	// A ring must be in balance: the heaviest rooms first, always to the arc that is the lightest. So all arcs get almost the same mix.
	TArray<double> Load;
	Load.SetNumZeroed(Arcs);
	auto Deal = [&](const TArray<FRoom>& From, const TArray<int32>& Most)
	{
		TArray<double> Tons;
		TArray<int32> Order;
		for (int32 I = 0; I < From.Num(); ++I)
		{
			double Sum = 0;
			for (const TCHAR* Id : From[I].Inside)
				Sum += Catalogue.Types[Catalogue.Find(Id)].Mass;
			Tons.Add(Sum);
			Order.Add(I);
		}
		Algo::StableSort(Order, [&](int32 L, int32 R) { return Tons[L] > Tons[R]; });
		TArray<TArray<int32>> Mine;
		Mine.SetNum(Arcs);
		for (const int32 I : Order)
		{
			int32 To = INDEX_NONE;
			for (int32 C = 0; C < Arcs; ++C)
				if (Mine[C].Num() < Most[C] && (To == INDEX_NONE || Load[C] < Load[To] - 1e-6))
					To = C;
			checkf(To != INDEX_NONE, TEXT("%s: the rings are too small"), *Plan.Name);
			Mine[To].Add(I);
			Load[To] += Tons[I];
		}
		// inside of an arc the order of the bill counts: what everybody needs is near the lift
		for (TArray<int32>& M : Mine)
			M.Sort();
		return Mine;
	};
	const int32 AtSides = 2 * RingFloors * Arc.Village, Everything = AtSides + RingFloors * (Arc.Village - 1) + InFarm * Arc.Farms;
	TArray<int32> Most;
	Most.Init(AtSides, Arcs);
	const TArray<TArray<int32>> HomesIn = Deal(Homely, Most);
	for (int32 C = 0; C < Arcs; ++C)
		Most[C] = Everything - AtSides;
	const TArray<TArray<int32>> OthersIn = Deal(Others, Most);
	// a part is always built whole: the places that nobody needs yet are free rooms
	const FRoom Free{{TEXT("free_room")}};
	for (int32 C = 0; C < Arcs; ++C)
		Load[C] += (Everything - HomesIn[C].Num() - OthersIn[C].Num()) * Catalogue.Types[Catalogue.Find(TEXT("free_room"))].Mass;
	for (int32 C = 0; C < Arcs; ++C)
	{
		TArray<FIntVector> Sides, Middle;  // the lowest floor first
		for (const int32 Way : Ways)
			for (int32 Floor = RingFloors - 1; Floor >= Highest(Way); --Floor)
			{
				const int32 Y = Turned(C / Rings, Way) * Cell;
				for (const int32 AtX : HomesAt)
					(InVillage(Way) ? Sides : Middle).Add(FIntVector(AtX, Y, Floor * Cell));
				if (Way != 0)
					Middle.Add(FIntVector(Garden, Y, Floor * Cell));
			}
		const int32 Frame = 1 + C % Rings;
		for (int32 I = 0; I < HomesIn[C].Num(); ++I)
			PutRoom(A, Catalogue, Homely[HomesIn[C][I]], Sides[I], false, true, Frame, true);
		for (int32 I = HomesIn[C].Num(); I < Sides.Num(); ++I)
			PutRoom(A, Catalogue, Free, Sides[I], false, true, Frame, true);
		for (int32 I = 0; I < Middle.Num(); ++I)
			PutRoom(A, Catalogue, I < OthersIn[C].Num() ? Others[OthersIn[C][I]] : Free, Middle[I], false, true, Frame, true);
	}

	// Below the floor of every ring, on its outer rim: all that people need, evenly spread, and at the end of every spoke a thruster with its gas.
	const TArray<int32> Provisions = Goods(Stores.Own);
	const int32 Below = RingFloors * Cell + 1, Half = Arc.Parts() / 2;
	const int32 TanksPerSide = FMath::DivideAndRoundUp(Stores.PeopleTanks, 2 * Arcs);
	const int32 AirPerSide = FMath::DivideAndRoundUp(PerPeople(Plan.People, PeoplePerAirTank), 2 * Arcs);
	// batteries, because the bearing is the only way for power into a ring; up to four stand in one place
	const int32 CellsPerSide = FMath::DivideAndRoundUp(FMath::CeilToInt32(Plan.People * LifeKilowatts * RingHours / 1000 / BatteryMegawattHours), 2 * Arcs);
	const int32 PlacesPerSide = FMath::DivideAndRoundUp(FMath::CeilToInt32(Provisions.Num() / RackFilled), 2 * Arcs);
	// the lamps and the people warm the ring, and no cooling gets over the bearing
	const int32 WarmRows = FMath::DivideAndRoundUp(FMath::CeilToInt32(Kilowatts / 120.0), 2 * Arcs * RingWide);
	const TArray<int32> Across[] = {{}, {-2}, {-6, 2}, {-6, -2, 2}, {-10, -6, 2, 6}, {-10, -6, -2, 2, 6}};
	for (int32 R = 0; R < Rings; ++R)
	{
		const int32 Frame = 1 + R;
		const FAssemblyFrame& F = A.Frames[Frame];
		// enough gas to stop the ring once and to start it again
		const double Rim = (F.Ceiling + RingFloors * Cell) * Metres * FMath::Abs(F.TurnsPerMinute) * UE_DOUBLE_TWO_PI / 60;
		double Tons = 2 * Spokes * (TanksPerSide * (WaterInTank * RingFill + 4) + CellsPerSide * Catalogue.Types[Catalogue.Find(TEXT("battery"))].Mass + AirPerSide * Catalogue.Types[Catalogue.Find(TEXT("air_tank"))].Mass + PlacesPerSide * FAssembly::CargoTons + WaterInTank / 2 + 4);
		for (const FPart& P : A.Parts)
			Tons += P.Frame == Frame ? Catalogue.Types[P.Type].Mass : 0;
		const int32 Bottles = FMath::Max(2, Even(FMath::CeilToInt32(2 * Tons * 1.03 * Rim / FRingKeeper::Exhaust / GasInBottles / Spokes)));
		for (int32 S = 0; S < Spokes; ++S)
		{
			auto At = [&](int32 AtX, int32 Row, int32 Z) { return FIntVector(AtX, Turned(S, Row * Step) * Cell, Z); };
			A.Add(Catalogue, TEXT("thruster_mast"), At(-2, 0, Below), Frame, true);
			A.Add(Catalogue, TEXT("thruster_block"), At(-2, 0, Below + Cell), Frame, true);
			int32 Row = 0, Left = Bottles;
			for (; Left > 0; ++Row)
				for (const int32 AtX : {-6, 2, -10, 6})
					for (const int32 Side : {1, -1})
						if (Left > 0 && (Row > 0 || Side > 0))
						{
							A.Add(Catalogue, TEXT("gas_bottles"), At(AtX, Side * Row, Below), Frame, true);
							--Left;
						}
			const int32 Buffer = FMath::Max(1, Row - 1);
			// what is stored, the same on both sides of the spoke: tanks and containers in turn
			enum class EStored { Water, Box, Air, Power };
			struct FStored { EStored What; int32 Number; };
			TArray<FStored> List;
			for (int32 W = 0, K = 0, L = 0; W < TanksPerSide || K < PlacesPerSide || L < AirPerSide;)
			{
				for (int32 N = 0; N < 2 && W < TanksPerSide; ++N)
					List.Add({EStored::Water, W++});
				for (int32 N = 0; N < 3 && K < PlacesPerSide; ++N)
					List.Add({EStored::Box, K++});
				if (L < AirPerSide)
					List.Add({EStored::Air, L++});
			}
			for (int32 N = 0; N < CellsPerSide; N += 4)  // the first ones are near the spoke, where the power arrives
				List.Insert({EStored::Power, FMath::Min(4, CellsPerSide - N)}, 0);
			const int32 Open = Half - WarmRows - Buffer, Rows = FMath::Min(Open, FMath::DivideAndRoundUp(List.Num(), 3));
			checkf(Rows > 0 && List.Num() <= Rows * RingWide, TEXT("%s: no space for the stores below the rings"), *Plan.Name);
			for (const int32 Side : {1, -1})
			{
				A.Add(Catalogue, TEXT("balance_tank"), At(-2, Side * Buffer, Below), Frame, true).Ballast = WaterInTank / 2;
				for (int32 N = 0; N < Rows; ++N)
				{
					const int32 First = List.Num() * N / Rows, Last = List.Num() * (N + 1) / Rows, Where = Side * (Buffer + 1 + (2 * N + 1) * Open / (2 * Rows));
					for (int32 I = First; I < Last; ++I)
					{
						const FIntVector Place = At(Across[Last - First][I - First], Where, Below);
						if (List[I].What == EStored::Air)
						{
							A.Add(Catalogue, TEXT("air_tank"), Place, Frame, true);
							continue;
						}
						if (List[I].What == EStored::Power)
						{
							FRoom Cells;
							Cells.Height = 2;
							for (int32 K = 0; K < List[I].Number; ++K)
								Cells.Inside.Add(TEXT("battery"));
							PutRoom(A, Catalogue, Cells, Place, false, false, Frame, true);
							continue;
						}
						if (List[I].What == EStored::Water)
						{
							A.Add(Catalogue, TEXT("water_tank"), Place, Frame, true).Ballast = WaterInTank * RingFill;
							continue;
						}
						if (Clamped)
							A.Add(Catalogue, TEXT("container_clamp"), Place, Frame, true).Size = FIntVector(4, 4, 1);
						// one after the other to the opposite side, then to the next spoke, then to the next ring
						const int32 Turn = S < Spokes / 2 ? S * 2 : (S - Spokes / 2) * 2 + 1;
						const int32 Number = (((List[I].Number * 2 + (Side < 0)) * Rings) + R) * Spokes + Turn;
						if (Number < Provisions.Num())
							A.Add(Catalogue, TEXT("container"), Place + FIntVector(0, 0, Clamped), Frame, true).Good = Provisions[Number];
					}
				}
				for (int32 N = 0; N < WarmRows; ++N)
					for (const int32 AtX : Across[RingWide])
						A.Add(Catalogue, TEXT("radiator"), At(AtX, Side * (Half - N), Below), Frame, true);
			}
		}
		// the same pumps as in the game bring the ring into balance
		FRingBalance Balance = FRingBalance::Make(Catalogue, A, Frame);
		Balance.Pump(1e6);
		for (const FRingTank& T : Balance.Tanks)
			A.Parts[T.Part].Ballast = T.Water;
	}

	// the free end of the spine sees and hears best
	Core = TEXT("beam");
	Spine(Cell, false, true);
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, 2, -2));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -6, -2));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -2, 2));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -2, -6));
	A.Add(Catalogue, TEXT("sensors"), FIntVector(X, -2, -2));
	A.Add(Catalogue, TEXT("sensors"), FIntVector(X, 0, -2));
	A.Add(Catalogue, TEXT("antenna"), FIntVector(X, -1, 0), FIntVector(9, 2, 2));  // on the end of the spine
	A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X, -2, 1));
	A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X, 1, 1));
	LeaveOut(A, Catalogue);
	return A;
}
