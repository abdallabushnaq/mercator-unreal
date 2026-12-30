#include "Factory.h"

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

	/** What people need, on a ship and on a station. */
	FBill Living(int32 People)
	{
		FBill B;
		B.Add(TEXT("sickbay"), PerPeople(People, 100));
		B.Add(TEXT("workshop"), PerPeople(People, 100));
		B.Add(TEXT("galley"), PerPeople(People, 20));
		B.Add(TEXT("shelter"), PerPeople(People, 40));
		B.Add(TEXT("airlock"), PerPeople(People, 100));
		B.Add(TEXT("rescue_capsule"), PerPeople(People, 20));
		B.Add(TEXT("quarters"), PerPeople(People, 4));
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
			A.Add(Catalogue, Room.Inside[I], At + Off, Frame, bInRing);
		}
	}

	/** Places for rooms around the spine, in opposite pairs, the nearest first. Layers 0 has four, 1 has eight, 2 has twenty-four. */
	TArray<FIntVector> Around(int32 Layers)
	{
		TArray<FIntVector> Places;
		const int32 R = FMath::Max(1, Layers);
		for (int32 Way = 1; Way <= (Layers == 0 ? 1 : 2 * R); ++Way)
			for (int32 Y = R; Y >= -R; --Y)
				for (int32 Z = R; Z >= -R; --Z)
					if (FMath::Abs(Y) + FMath::Abs(Z) == Way && (Y > 0 || (Y == 0 && Z > 0)))
					{
						Places.Add(FIntVector(0, Y * Cell - 2, Z * Cell - 2));
						Places.Add(FIntVector(0, -Y * Cell - 2, -Z * Cell - 2));
					}
		return Places;
	}

	/** Who lives or works here wants to look outside. The others are machines and stores. */
	bool HasWindow(const FRoom& Room)
	{
		for (const TCHAR* Id : {TEXT("bridge"), TEXT("quarters"), TEXT("common_room"), TEXT("galley"), TEXT("sickbay"), TEXT("greenhouse")})
			if (Room.Inside.ContainsByPredicate([&](const TCHAR* I) { return FCString::Strcmp(I, Id) == 0; }))
				return true;
		return false;
	}

	/** Slices of rooms around the axis. Centre is the component in the middle. Sign: +1 builds to +X. Returns the new end. */
	int32 Slices(FAssembly& A, const FCatalogue& Catalogue, const TArray<FRoom>& Rooms, const TCHAR* Centre, int32 X, int32 Sign, int32 Layers, bool bWindows = false)
	{
		const TArray<FIntVector> Places = Around(Layers);
		for (int32 First = 0; First < Rooms.Num(); First += Places.Num())
		{
			const int32 At = Sign > 0 ? X : X - Cell;
			A.Add(Catalogue, Centre, FIntVector(At, -2, -2));
			for (int32 I = First; I < FMath::Min(Rooms.Num(), First + Places.Num()); ++I)
			{
				const FIntVector P = Places[I - First];
				PutRoom(A, Catalogue, Rooms[I], P + FIntVector(At, 0, 0), P.Y < -2, P.Z < -2);
				// only the outermost rooms can have a window, to the side if possible
				const int32 Edge = FMath::Max(1, Layers) * Cell - 2;
				const bool bSide = P.Y == Edge || P.Y == -Edge - Cell, bUp = P.Z == Edge || P.Z == -Edge - Cell;
				if (!bWindows || !HasWindow(Rooms[I]) || !(bSide || bUp))
					continue;
				const FIntVector W = bSide ? FIntVector(At + 1, P.Y > 0 ? P.Y + Cell : P.Y - 1, P.Z + 1) : FIntVector(At + 1, P.Y + 1, P.Z > 0 ? P.Z + Cell : P.Z - 1);
				A.Add(Catalogue, TEXT("window"), W, bSide ? FIntVector(2, 1, 2) : FIntVector(2, 2, 1)).Behind = Catalogue.Find(Rooms[I].Inside[0]);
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

	int32 Even(int32 N) { return N + N % 2; }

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
		P.Stock = Numbers(O, TEXT("stock"));
		for (const TSharedPtr<FJsonValue>& S : O->GetArrayField(TEXT("docked")))
			P.Docked.Add(S->AsString());
	}
	return D;
}

double FFactory::Acceleration(const FAssembly& Ship) const
{
	return Ship.Count(Catalogue, TEXT("drive_engine")) * ThrustPerEngine / Ship.Mass(Catalogue, true);
}

FAssembly FFactory::Ship(const FShipPlan& Plan) const
{
	const int32 People = Plan.Crew + Plan.Passengers;
	const bool bWide = Plan.Containers > 24;
	const int32 PerSlice = bWide ? 8 : 4, CargoEdge = bWide ? 11 : 7;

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

		// the crew, around a passage
		FBill Rooms;
		Rooms.Add(TEXT("bridge"), 1);
		Rooms.Items.Append(Living(People).Items);
		Rooms.Items.Append(LifeSupport(People).Items);
		Rooms.Add(TEXT("sensors"), 2);
		Rooms.Add(TEXT("battery"), 2);
		Rooms.Add(TEXT("power_distributor"), 2);
		Rooms.Add(TEXT("repair_robot"), 1);
		const TArray<FRoom> Crew = Pack(Catalogue, Rooms);
		A.Add(Catalogue, TEXT("antenna"), FIntVector(X, -1, 2));  // on the docking port, nothing is in its way
		X = Slices(A, Catalogue, Crew, TEXT("passage"), X, -1, Crew.Num() > 40 ? 2 : Crew.Num() > 12 ? 1 : 0, true);

		// two thruster blocks on arms that reach past the cargo, their jets must not hit it
		auto Thrusters = [&]
		{
			X -= Cell;
			A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
			int32 Y = 2;
			for (; Y < CargoEdge + 1; Y += Cell)
			{
				A.Add(Catalogue, TEXT("beam"), FIntVector(X, Y, -2));
				A.Add(Catalogue, TEXT("beam"), FIntVector(X, -Y - Cell, -2));
			}
			for (const int32 At : {Y, -Y - 3})
			{
				A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X, At, -1));
				A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X + 1, At + 1, 2));
			}
			A.Add(Catalogue, TEXT("gas_bottles"), FIntVector(X, -2, 2));
			A.Add(Catalogue, TEXT("gas_bottles"), FIntVector(X, -2, -4));
		};
		Thrusters();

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
				At = FIntVector(X, Row * Cell - 2, Side > 0 ? 3 : -7);
			}
			A.Add(Catalogue, TEXT("container_clamp"), Clamp, Flat);
			if (Cargo.IsValidIndex(I))
				A.Add(Catalogue, TEXT("container"), At).Good = Cargo[I];
		}
		Thrusters();

		const int32 Reactors = 1 + People / 40 + Engines->Count / 24;
		const int32 PerSide = (Even(FMath::CeilToInt(Engines->Count * 0.65) + Reactors * 2)) / 2;
		for (int32 Done = 0; Done < PerSide; Done += 4)
		{
			X -= Cell;
			A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
			for (int32 I = 0; I < FMath::Min(4, PerSide - Done); ++I)
			{
				A.Add(Catalogue, TEXT("radiator"), FIntVector(X, 2 + I * Cell, 0));
				A.Add(Catalogue, TEXT("radiator"), FIntVector(X, -2 - (I + 1) * Cell, 0));
			}
		}

		FBill Water;
		Water.Add(TEXT("water_tank"), Tanks);
		X = Slices(A, Catalogue, Pack(Catalogue, Water), TEXT("beam"), X, -1, Tanks > 8 ? 1 : 0);

		// crew and cargo are in the shadow of the shield
		X -= 1;
		const int32 Wide = Engines->Side > 3 ? 2 : 1;
		for (int32 Y = -Wide; Y <= Wide; ++Y)
			for (int32 Z = -Wide; Z <= Wide; ++Z)
				A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X, Y * Cell - 2, Z * Cell - 2));

		FBill Machines;
		Machines.Add(TEXT("pump"), FMath::Max(2, Engines->Count / 2));
		Machines.Add(TEXT("fuel_tank"), FMath::Max(2, Engines->Count / 4));
		Machines.Add(TEXT("power_distributor"), 2);
		Machines.Add(TEXT("battery"), 2);
		const TArray<FRoom> Small = Pack(Catalogue, Machines);
		int32 Used = 0;
		for (int32 R = 0; R < Reactors; ++R)
		{
			X -= Cell;
			A.Add(Catalogue, TEXT("reactor"), FIntVector(X, -2, -2));
			const TArray<FIntVector> Places = Around(0);
			for (int32 I = 0; I < Places.Num() && Used < Small.Num(); ++I, ++Used)
				PutRoom(A, Catalogue, Small[Used], Places[I] + FIntVector(X, 0, 0), Places[I].Y < -2, Places[I].Z < -2);
		}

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
	/** Rings come in these sizes: cells from the hub to the ceiling. */
	const int32 RingSizes[] = {22, 36};

	FAssemblyFrame MakeRing(int32 Spoke)
	{
		FAssemblyFrame F;
		F.Ceiling = 7 + Spoke * Cell;
		// as many slots as fit without touching, and a number that four spokes can share
		F.Slots = FMath::FloorToInt(UE_DOUBLE_PI / FMath::Atan(2.0 / F.Ceiling)) / 4 * 4;
		const double Floor = (F.Ceiling + 2 * Cell) * Metres;
		const double PerMinute = 60.0 / UE_DOUBLE_TWO_PI;
		F.TurnsPerMinute = FMath::Min(FFactory::FastestRing, FMath::Sqrt(FFactory::RingWeight * 9.81 / Floor) * PerMinute);
		F.Gravity = FMath::Square(F.TurnsPerMinute / PerMinute) * Floor / 9.81;
		return F;
	}
}

FAssembly FFactory::Station(const FStationPlan& Plan) const
{
	FAssembly A;
	A.Name = Plan.Name;
	A.bStation = true;
	int32 X = 0;  // the asteroid; everything is built away from it

	auto Section = [&](const FBill& Bill)
	{
		const TArray<FRoom> Rooms = Pack(Catalogue, Bill);
		X = Slices(A, Catalogue, Rooms, TEXT("beam"), X, 1, Rooms.Num() <= 16 ? 0 : Rooms.Num() <= 64 ? 1 : 2);
	};
	int32 Beams = 0;
	auto Spine = [&](int32 Units, bool bLights = true)
	{
		for (const int32 End = X + Units; X < End; X += Cell)
		{
			A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
			// sunlight leaves deep shadows, a station needs its own light
			if (bLights && Beams++ % 8 == 4)
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(X + 1, 0, 2));
		}
	};

	// what the asteroid gives, and what is made of it
	FBill Work;
	Work.Add(TEXT("mine"), Even(PerPeople(Plan.People, 150, 2)));
	Work.Add(TEXT("ice_melter"), Plan.bIce ? Even(PerPeople(Plan.People, 150, 2)) : 0);
	Work.Add(TEXT("refinery"), Even(PerPeople(Plan.People, 60, 2)));
	Work.Add(TEXT("factory"), Even(PerPeople(Plan.People, 40, 2)));
	Section(Work);

	// energy: 2 kW for everybody, and 8 kW for the lamps over the plants
	const double Kilowatts = Plan.People * (2.0 + 8.0 * Plan.Food);
	const int32 Reactors = 1 + FMath::CeilToInt(Kilowatts / 5000.0);
	FBill Machines;
	Machines.Add(TEXT("reactor"), Reactors);
	Machines.Add(TEXT("gas_bottles"), 2 + Plan.Berths);
	Machines.Add(TEXT("pump"), 2 + Reactors);
	Machines.Add(TEXT("fuel_tank"), 2);
	Machines.Add(TEXT("battery"), 2 + 2 * Reactors);
	Machines.Add(TEXT("power_distributor"), 2 + Reactors);
	Machines.Add(TEXT("repair_robot"), 2);
	Section(Machines);
	for (int32 Y = -2; Y <= 2; ++Y)
		for (int32 Z = -2; Z <= 2; ++Z)
			A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X, Y * Cell - 2, Z * Cell - 2));
	X += 1;

	auto Wings = [&](const TCHAR* Id, int32 Count)
	{
		const int32 PerSide = Count / 2, Longest = FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(PerSide * 1.0)), 4, 12);
		for (int32 Done = 0; Done < PerSide; Done += Longest)
		{
			Spine(Cell);
			for (int32 I = 0; I < FMath::Min(Longest, PerSide - Done); ++I)
			{
				A.Add(Catalogue, Id, FIntVector(X - Cell, 2 + I * Cell, 0));
				A.Add(Catalogue, Id, FIntVector(X - Cell, -2 - (I + 1) * Cell, 0));
			}
		}
	};
	Wings(TEXT("radiator"), Even(FMath::CeilToInt(Kilowatts / 120.0) + 2 * Reactors));
	Spine(Cell);
	Wings(TEXT("solar_panel"), Even(PerPeople(Plan.People, 50, 4)));

	FBill Tanks;
	Tanks.Add(TEXT("water_tank"), Even(PerPeople(Plan.People, 50) + 4 * Plan.Berths));
	Section(Tanks);

	// Docks: ships lie at right angles to the spine, the nose to it and the drive away from it. Every ship has a pier on its right.
	const TArray<int32> Stock = Goods(Plan.Stock);
	int32 Stored = 0;
	const int32 PierCells = FMath::Max(14, Plan.Pier), Pairs = (Plan.Berths + 1) / 2;
	Spine(2 * Cell);
	const int32 Docks = X;
	Spine(Pairs * BerthPitch);
	for (int32 B = 0; B < Plan.Berths; ++B)
	{
		const int32 Side = B % 2 ? -1 : 1;
		const int32 Ship = Docks + HalfShip + 2 + B / 2 * BerthPitch, Pier = Ship + 22;
		// mirrors a box to the other side of the spine
		auto Put = [&](const TCHAR* Id, int32 AtX, int32 Y, int32 Z, const FIntVector& Size) -> FPart&
		{
			return A.Add(Catalogue, Id, FIntVector(AtX, Side > 0 ? Y : -Y - Size.Y, Z), Size);
		};
		Put(TEXT("beam"), Ship - 2, 2, -2, FIntVector(4));
		Put(TEXT("docking_port"), Ship - 2, 6, -2, FIntVector(4, 2, 4));
		A.Berths.Add({FIntVector(Ship, Side * 8, 0), Side});
		for (int32 I = 0; I < PierCells; ++I)
		{
			const int32 Y = 2 + I * Cell;
			Put(TEXT("beam"), Pier - 2, Y, -2, FIntVector(4));
			Put(TEXT("cargo_rail"), Pier - 2, Y, 2, FIntVector(4, 4, 1));
			// containers beside and below the pier; the first places stay free as a way to the spine
			for (int32 Low = 0; Low < 2; ++Low)
				if (I >= 2 && Stored < Stock.Num() && Stored * Plan.Berths < Stock.Num() * (B + 1))
				{
					Put(TEXT("container_clamp"), Low ? Pier - 2 : Pier + 2, Y, Low ? -3 : -2, Low ? FIntVector(4, 4, 1) : FIntVector(1, 4, 4));
					Put(TEXT("container"), Low ? Pier - 2 : Pier + 3, Y, Low ? -7 : -2, FIntVector(4)).Good = Stock[Stored++];
				}
		}
		Put(TEXT("crane"), Pier - 2, 2 + 7 * Cell, 3, FIntVector(4));
		// folded against the pier, so that the widest ship can come in
		Put(TEXT("berthing_arm"), Pier - 4, 2 + 9 * Cell, -1, FIntVector(2, 14, 2));
		Put(TEXT("flood_light"), Pier - 1, 2 + 7 * Cell + 1, 7, FIntVector(1));  // on the crane
		Put(TEXT("flood_light"), Pier - 1, 2 + (PierCells - 2) * Cell, 3, FIntVector(1));
		Put(TEXT("position_lamp"), Pier - 1, 2 + (PierCells - 1) * Cell, 3, FIntVector(1));
	}

	// The rings. What people need decides how many slots, the smallest size where one ring is enough is taken. Very large stations get more rings.
	FBill Homes;
	Homes.Add(TEXT("bridge"), 1);
	Homes.Add(TEXT("common_room"), PerPeople(Plan.People, 40));
	Homes.Items.Append(Living(Plan.People).Items);
	Homes.Add(TEXT("greenhouse"), PerPeople(FMath::CeilToInt(Plan.People * Plan.Food), 3));
	const TArray<FRoom> Rooms = Pack(Catalogue, Homes), Small = Pack(Catalogue, LifeSupport(Plan.People));
	const int32 Slots = FMath::Max(FMath::DivideAndRoundUp(Rooms.Num(), 4), Small.Num() + 8);
	FAssemblyFrame Kind;
	int32 Spoke = 0, Rings = 0;
	for (const int32 S : RingSizes)
	{
		Kind = MakeRing(Spoke = S);
		Rings = FMath::DivideAndRoundUp(Slots, (int32)(Kind.Slots * RingFilled));
		if (Rings == 1)
			break;
	}
	const int32 PerRing = FMath::DivideAndRoundUp(Slots, Rings);
	const int32 Spokes = PerRing <= Kind.Slots * 0.25 ? 2 : 4;
	const int32 Arc = FMath::DivideAndRoundUp(PerRing, Spokes), Arcs = Rings * Spokes;
	for (int32 S = 0; S < Spokes; ++S)
		Kind.Spokes.Add(S * Kind.Slots / Spokes);

	// far enough that the wheel never hides the docks, seen from above at 52 degrees
	Spine(FMath::CeilToInt((Kind.Ceiling + 2 * Cell) * 0.8 / Cell) * Cell);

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
		Spine(24, false);
		// four pieces around the spine, they do not touch it
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -7, 3), FIntVector(4, 10, 4), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, 3, -3), FIntVector(4, 4, 10), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -3, -7), FIntVector(4, 10, 4), Frame);
		A.Add(Catalogue, TEXT("ring_bearing"), FIntVector(-2, -7, -7), FIntVector(4, 4, 10), Frame);
		for (int32 S = 0; S < Spokes; ++S)
			for (int32 I = 0; I <= Spoke; ++I)  // one more than to the ceiling: the lift ends above the passage
			{
				const int32 Near = 7 + I * Cell, Direction = S * 4 / Spokes;
				const FIntVector At[] = {FIntVector(-2, Near, -2), FIntVector(-2, -2, Near), FIntVector(-2, -Near - Cell, -2), FIntVector(-2, -2, -Near - Cell)};
				A.Add(Catalogue, TEXT("spoke_lift"), At[Direction], Frame);
			}
	}

	// slots of an arc, the ones at the spoke first
	auto SlotAt = [&](int32 InArc, int32 Index)
	{
		const int32 Way = (Index + 1) / 2 * (Index % 2 ? 1 : -1);
		return (Kind.Spokes[InArc] + Way + Kind.Slots) % Kind.Slots;
	};
	for (int32 C = 0; C < Arcs; ++C)
		for (int32 I = 0; I < Arc; ++I)
		{
			const int32 Frame = 1 + C % Rings, Y = SlotAt(C / Rings, I) * Cell;
			for (const int32 AtX : {-6, -2, 2})
				A.Add(Catalogue, TEXT("ring_floor"), FIntVector(AtX, Y, 2 * Cell), Frame, true);
			A.Add(Catalogue, TEXT("passage"), FIntVector(-2, Y, Cell), Frame, true);
		}
	// A ring must be in balance: the heaviest rooms first, always to the arc that is the lightest. So all arcs get almost the same mix.
	TArray<double> Load;
	Load.SetNumZeroed(Arcs);
	auto Deal = [&](const TArray<FRoom>& From, int32 Most)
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
				if (Mine[C].Num() < Most && (To == INDEX_NONE || Load[C] < Load[To] - 1e-6))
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
	const TArray<TArray<int32>> SmallIn = Deal(Small, Arc - 2), RoomsIn = Deal(Rooms, Arc * 4);
	const double Heaviest = FMath::Max(Load);
	for (int32 C = 0; C < Arcs; ++C)
	{
		// the rest of the balance is water, it is pumped around when people and goods move
		A.Add(Catalogue, TEXT("balance_tank"), FIntVector(-2, SlotAt(C / Rings, SmallIn[C].Num() + 1) * Cell, 0), 1 + C % Rings, true).Ballast = Heaviest - Load[C];
		for (int32 N = 0; N < RoomsIn[C].Num(); ++N)
		{
			const FRoom& Room = Rooms[RoomsIn[C][N]];
			const FIntVector At(N % 2 ? 2 : -6, SlotAt(C / Rings, N / 4) * Cell, N % 4 < 2 ? Cell : 0);
			PutRoom(A, Catalogue, Room, At, false, true, 1 + C % Rings, true);
			// down is outwards, so the windows are in the side walls: every room of a ring has one
			if (HasWindow(Room))
			{
				FPart& W = A.Add(Catalogue, TEXT("window"), At + FIntVector(N % 2 ? 4 : -1, 1, 1), 1 + C % Rings, true);
				W.Size = FIntVector(1, 2, 2);
				W.Behind = Catalogue.Find(Room.Inside[0]);
			}
		}
		// a roof over the passage, where no machine and no lift is above it. At the ends, without a second floor, it is lower.
		for (int32 N = SmallIn[C].Num() + 2; N < Arc; ++N)
			A.Add(Catalogue, TEXT("ring_floor"), FIntVector(-2, SlotAt(C / Rings, N) * Cell, RoomsIn[C].Num() >= N * 4 + 3 ? 0 : Cell - 1), 1 + C % Rings, true);
		for (int32 N = 0; N < SmallIn[C].Num(); ++N)  // not at the spoke, there is the lift
			PutRoom(A, Catalogue, Small[SmallIn[C][N]], FIntVector(-2, SlotAt(C / Rings, N + 1) * Cell, 0), false, true, 1 + C % Rings, true);
	}

	// the free end of the spine sees and hears best
	Spine(Cell, false);
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, 2, -1));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -5, -1));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -1, 2));
	A.Add(Catalogue, TEXT("thruster_block"), FIntVector(X - Cell, -1, -5));
	A.Add(Catalogue, TEXT("sensors"), FIntVector(X, -2, -2));
	A.Add(Catalogue, TEXT("sensors"), FIntVector(X, 0, -2));
	A.Add(Catalogue, TEXT("antenna"), FIntVector(X, 0, 0));
	A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X, -2, 0));
	A.Add(Catalogue, TEXT("position_lamp"), FIntVector(X, 1, 0));
	return A;
}
