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

	/** Who lives or works here wants to look outside. The others are machines and stores. */
	bool HasWindow(const FRoom& Room)
	{
		for (const TCHAR* Id : {TEXT("bridge"), TEXT("quarters"), TEXT("common_room"), TEXT("galley"), TEXT("sickbay"), TEXT("greenhouse")})
			if (Room.Inside.ContainsByPredicate([&](const TCHAR* I) { return FCString::Strcmp(I, Id) == 0; }))
				return true;
		return false;
	}

	/** Slices of rooms around the axis. Centre is the component in the middle, with Side more of them left and right. Sign: +1 builds to +X. Returns the new end. */
	int32 Slices(FAssembly& A, const FCatalogue& Catalogue, const TArray<FRoom>& Rooms, const TCHAR* Centre, int32 X, int32 Sign, int32 Side, bool bWindows = false)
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
				if (!bWindows || !HasWindow(Rooms[I]))
					continue;
				// to the side if possible, otherwise up or down; a room with one flat component is only half as high
				const int32 High = Rooms[I].Height * (Rooms[I].Height == 2 ? FMath::Min(2, Rooms[I].Inside.Num()) : 1);
				const bool bSide = P.Z == -2;
				const FIntVector W = bSide ? FIntVector(At + 1, P.Y > 0 ? P.Y + Cell : P.Y - 1, P.Z + 1) : FIntVector(At + 1, P.Y + 1, P.Z > 0 ? P.Z + High : P.Z + Cell - High - 1);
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

		// beside the beam, so there are always two that balance each other
		const int32 Reactors = Even(1 + People / 40 + Engines->Count / 24);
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

		FBill Machines;
		Machines.Add(TEXT("reactor"), Reactors);
		Machines.Add(TEXT("pump"), FMath::Max(2, Engines->Count / 2));
		Machines.Add(TEXT("fuel_tank"), FMath::Max(2, Engines->Count / 4));
		Machines.Add(TEXT("power_distributor"), 2);
		Machines.Add(TEXT("battery"), 2);
		const TArray<FRoom> Behind = Pack(Catalogue, Machines);
		const int32 Broad = Behind.Num() > 8 ? 1 : 0;

		// crew and cargo are in the shadow of the shield, only the beam with its lines goes through
		X -= Cell;
		A.Add(Catalogue, TEXT("beam"), FIntVector(X, -2, -2));
		const int32 Wide = Engines->Side > 3 || Broad ? 2 : 1;
		for (int32 Y = -Wide; Y <= Wide; ++Y)
			for (int32 Z = -Wide; Z <= Wide; ++Z)
				if (Y != 0 || Z != 0)
					A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X + Cell - 1, Y * Cell - 2, Z * Cell - 2));
		X = Slices(A, Catalogue, Behind, TEXT("beam"), X, -1, Broad);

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
	const int32 RingSizes[] = {20, 34};

	FAssemblyFrame MakeRing(int32 Spoke)
	{
		FAssemblyFrame F;
		F.Ceiling = 7 + Spoke * Cell;
		// as many slots as fit without touching, and a number that four spokes can share
		F.Slots = FMath::FloorToInt(UE_DOUBLE_PI / FMath::Atan(2.0 / F.Ceiling)) / 4 * 4;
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
	for (int32 I = 0; I < Plan.Makes.Num(); ++I)
		S.Sale[Catalogue.FindGood(Plan.Makes[I])] += Share(SalePerBerth * Plan.Berths, Plan.Makes.Num(), I);
	// what people use until the next harvest or the next ship; what is made here comes anyway, except food, because a harvest can fail
	const int32 Food = Catalogue.FindGood(TEXT("Food"));
	for (int32 G = 0; G < Catalogue.Goods.Num(); ++G)
		if (Catalogue.Goods[G].People > 0 && (G == Food || !Plan.Makes.Contains(Catalogue.Goods[G].Name)))
			S.Own[G] += PerPeople(Plan.People, Catalogue.Goods[G].People);
	// one container of material for every refinery and factory
	S.Own[Catalogue.FindGood(TEXT("Ore"))] += Refineries(Plan);
	TArray<int32> Material;
	for (const FString& M : Plan.Makes)
		Material.Append(Catalogue.Goods[Catalogue.FindGood(M)].From);
	if (Material.IsEmpty())
		Material.Add(Catalogue.FindGood(TEXT("Metal")));
	for (int32 I = 0; I < Material.Num(); ++I)
		S.Own[Material[I]] += Share(Factories(Plan), Material.Num(), I);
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
	auto Spine = [&](int32 Units, bool bLights = true, bool bThin = false)
	{
		for (const int32 End = X + Units; X < End; X += Cell)
		{
			for (int32 K = bThin ? 0 : -Bundle; K <= (bThin ? 0 : Bundle); ++K)
				A.Add(Catalogue, TEXT("beam"), FIntVector(X, K * Cell - 2, -2));
			// sunlight leaves deep shadows, a station needs its own light
			if (bLights && Beams++ % 8 == 4)
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(X + 1, 0, 2));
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
	const int32 Wide = FMath::Max(2, Section(Machines) + 1);
	Spine(Cell, false);
	for (int32 Y = -Wide; Y <= Wide; ++Y)
		for (int32 Z = -2; Z <= 2; ++Z)
			if (Z != 0 || FMath::Abs(Y) > Bundle)  // the spine with its lines goes through
				A.Add(Catalogue, TEXT("radiation_shield"), FIntVector(X - Cell, Y * Cell - 2, Z * Cell - 2));

	auto Wings = [&](const TCHAR* Id, int32 Count)
	{
		const int32 PerSide = Count / 2, Longest = FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(PerSide * 1.0)), 4, 12);
		for (int32 Done = 0; Done < PerSide; Done += Longest)
		{
			Spine(Cell);
			for (int32 I = 0; I < FMath::Min(Longest, PerSide - Done); ++I)
			{
				A.Add(Catalogue, Id, FIntVector(X - Cell, Edge + I * Cell, 0));
				A.Add(Catalogue, Id, FIntVector(X - Cell, -Edge - (I + 1) * Cell, 0));
			}
		}
	};
	Wings(TEXT("radiator"), Even(FMath::CeilToInt(Kilowatts / 120.0) + 2 * Reactors));
	Spine(Cell);
	Wings(TEXT("solar_panel"), Even(PerPeople(Plan.People, 50, 4)));

	FBill Tanks;
	Tanks.Add(TEXT("water_tank"), Stores.PeopleTanks);  // the ones for the ships hang below the spine
	Section(Tanks);

	// Docks: ships lie at right angles to the spine, the nose to it and the drive away from it. Every ship has a pier on its right.
	const TArray<int32> Stock = Goods(Stores.Sale);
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
		Put(TEXT("beam"), Ship - 2, Edge, -2, FIntVector(4));
		Put(TEXT("docking_port"), Ship - 2, Edge + Cell, -2, FIntVector(4, 2, 4));
		A.Berths.Add({FIntVector(Ship, Side * (Edge + 6), 0), Side});
		for (int32 I = 0; I < PierCells; ++I)
		{
			const int32 Y = Edge + I * Cell;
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
		Put(TEXT("crane"), Pier - 2, Edge + 7 * Cell, 3, FIntVector(4));
		// folded against the pier, so that the widest ship can come in
		Put(TEXT("berthing_arm"), Pier - 4, Edge + 9 * Cell, -1, FIntVector(2, 14, 2));
		Put(TEXT("flood_light"), Pier - 1, Edge + 7 * Cell + 1, 7, FIntVector(1));  // on the crane
		Put(TEXT("flood_light"), Pier - 1, Edge + (PierCells - 2) * Cell, 3, FIntVector(1));
		Put(TEXT("position_lamp"), Pier - 1, Edge + (PierCells - 1) * Cell, 3, FIntVector(1));
	}

	// The stores hang below the spine, like the cargo of a ship around its beam: containers and water for the ships. Nothing has weight here.
	const TArray<int32> Own = Goods(Stores.Own);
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
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(Tooth + 1, 2, Z + 1));
				A.Add(Catalogue, TEXT("flood_light"), FIntVector(Tooth + 1, -3, Z + 1));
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
					Put(TEXT("container"), 1, 4).Good = Own[Kept++];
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
	Homes.Add(TEXT("bridge"), 1);
	Homes.Add(TEXT("common_room"), PerPeople(Plan.People, 40));
	Homes.Items.Append(Living(Plan.People).Items);
	Homes.Add(TEXT("greenhouse"), PerPeople(FMath::CeilToInt(Plan.People * Plan.Food), 3));
	const TArray<FRoom> Rooms = Pack(Catalogue, Homes);
	constexpr int32 PerSlot = 2 * RingFloors;
	FAssemblyFrame Kind;
	int32 Spoke = 0, Rings = 0, Spokes = 0, Arc = 0;
	for (const int32 S : RingSizes)
	{
		Kind = MakeRing(Spoke = S);
		for (Rings = 1; ; ++Rings)
		{
			Spokes = FMath::DivideAndRoundUp(Rooms.Num(), PerSlot * Rings) <= Kind.Slots * 0.25 ? 2 : 4;
			// every arc has one more room for its balance tank
			Arc = FMath::DivideAndRoundUp(FMath::DivideAndRoundUp(Rooms.Num(), Rings * Spokes) + 1, PerSlot);
			if (Arc * Spokes <= Kind.Slots * RingFilled)
				break;
		}
		if (Rings == 1 && Spokes == 2)
			break;
	}
	const int32 Arcs = Rings * Spokes;
	for (int32 S = 0; S < Spokes; ++S)
		Kind.Spokes.Add(S * Kind.Slots / Spokes);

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
				A.Add(Catalogue, TEXT("ring_floor"), FIntVector(AtX, Y, RingFloors * Cell), Frame, true);
			// a passage on every floor, with the lines for the rooms on both sides
			for (int32 Floor = 0; Floor < RingFloors; ++Floor)
				A.Add(Catalogue, TEXT("passage"), FIntVector(-2, Y, Floor * Cell), Frame, true);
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
	const TArray<TArray<int32>> RoomsIn = Deal(Rooms, Arc * PerSlot - 1);
	const double Heaviest = FMath::Max(Load);
	for (int32 C = 0; C < Arcs; ++C)
	{
		// left and right of the passage, the lowest floor first
		auto Place = [&](int32 N) { return FIntVector(N % 2 ? 2 : -6, SlotAt(C / Rings, N / PerSlot) * Cell, (RingFloors - 1 - N % PerSlot / 2) * Cell); };
		// the rest of the balance is water, it is pumped around when people and goods move
		A.Add(Catalogue, TEXT("balance_tank"), Place(0), 1 + C % Rings, true).Ballast = Heaviest - Load[C];
		for (int32 I = 0; I < RoomsIn[C].Num(); ++I)
		{
			const FRoom& Room = Rooms[RoomsIn[C][I]];
			const FIntVector At = Place(I + 1);
			PutRoom(A, Catalogue, Room, At, false, true, 1 + C % Rings, true);
			// down is outwards, so the windows are in the side walls: every room of a ring has one
			if (HasWindow(Room))
			{
				FPart& W = A.Add(Catalogue, TEXT("window"), At + FIntVector(At.X > 0 ? 4 : -1, 1, 1), 1 + C % Rings, true);
				W.Size = FIntVector(1, 2, 2);
				W.Behind = Catalogue.Find(Room.Inside[0]);
			}
		}
	}

	// the free end of the spine sees and hears best
	Spine(Cell, false, true);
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
