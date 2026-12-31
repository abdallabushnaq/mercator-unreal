#include "Traffic.h"

#include "Algo/Count.h"
#include "Algo/Reverse.h"
#include "StrategyCamera.h"

using MercatorGrid::Metres;

FVector FMove::Where() const
{
	double Left = Done() * Length;
	for (int32 I = 1; I < Way.Num(); ++I)
	{
		const double Leg = FVector::Dist(Way[I - 1], Way[I]);
		if (Left <= Leg)
			return Leg > 0 ? FMath::Lerp(Way[I - 1], Way[I], Left / Leg) : Way[I];
		Left -= Leg;
	}
	return Way.Last();
}

double FMove::Done() const
{
	const double T = FMath::Clamp(Time / Seconds, 0.0, 1.0);
	return T * T * (3 - 2 * T);  // speeds up and brakes
}

FVector FTraffic::Place(int32 Station, const FAssembly& A)
{
	// the middle station lies in the middle of the picture
	const double Rows[] = {-2600, 0, 2900};  // their asteroids do not touch, and all lanes fit between them
	return FVector(-A.Bounds().GetCenter().X * Metres, Station < 3 ? Rows[Station] : Rows[2] + (Station - 2) * 2900.0, FStrategyCamera::Plane / 100);
}

bool FTraffic::Skip(int32 Ship, EStage Stage, double More)
{
	for (int32 I = 0; I < 3 * 3600 / Tick; ++I)
	{
		const EStage Before = Ships[Ship].Stage;
		Step();
		if (Ships[Ship].Stage == Stage && (Before != Stage || Ships[Ship].Time <= More))
		{
			for (double T = 0; T < More; T += Tick)
				Step();
			return true;
		}
	}
	return false;
}

int32 FTraffic::AddPort(const FStationPlan& Plan, const FAssembly& Station, const FVector& At, double Longest)
{
	FPort& Port = Ports.AddDefaulted_GetRef();
	Port.Name = Plan.Name;
	Port.At = At;
	for (const FString& M : Plan.Makes)
		Port.Makes.Add(Catalogue->FindGood(M));
	Port.Safe = At.X - DriveAway;
	double Ring = 0, Nose = 0;
	for (int32 F = 1; F < Station.Frames.Num(); ++F)
		Ring = FMath::Max(Ring, (Station.Frames[F].Ceiling + FFactory::RingFloors * MercatorGrid::Cell + FFactory::RingStores) * Metres);
	for (const FAssembly::FBerth& B : Station.Berths)
	{
		FPortBerth& Berth = Port.Berths.AddDefaulted_GetRef();
		Berth.Nose = At + FVector(B.Nose) * Metres;
		Berth.Side = B.Side;
		Nose = FMath::Max(Nose, FMath::Abs(B.Nose.Y) * Metres);
		// its arm is the one on the same side that is nearest
		double Near = TNumericLimits<double>::Max();
		for (const FPart& P : Station.Parts)
			if (P.Type == Catalogue->Find(TEXT("berthing_arm")) && FMath::Sign(P.At.Y) == B.Side && FMath::Abs(P.At.X - B.Nose.X) < Near)
			{
				Near = FMath::Abs(P.At.X - B.Nose.X);
				Berth.ArmX = At.X + (P.At.X + P.Size.X / 2.0) * Metres;
				Berth.ArmBase = At.Y + (B.Side > 0 ? P.At.Y + 1 : P.At.Y + P.Size.Y - 1) * Metres;
			}
		for (int32 I = 0; I < Station.Parts.Num(); ++I)
		{
			const FPart& P = Station.Parts[I];
			if (P.Berth != Port.Berths.Num() - 1)
				continue;
			Berth.Parts.Add(I);
			Berth.At.Add(At + (FVector(P.At) + FVector(P.Size) / 2) * Metres);
			Berth.bLow.Add(P.At.Z < -2);
			Berth.Goods.Add(P.Good);
			Berth.bTaken.Add(false);
			Berth.Usual += P.Good != INDEX_NONE;
			Port.Clear = FMath::Max(Port.Clear, FMath::Abs(Berth.At.Last().Y - At.Y) + MercatorGrid::Cell * Metres);
		}
	}
	Port.Clear = FMath::Max(Port.Clear, Nose + Longest);
	// Outside of the rings, and far enough that a ship can turn there behind one that is docked. Every berth has its own lane:
	// the berth that is nearest to the way out has the nearest lane, so nobody crosses the lane of another ship.
	const double First = FMath::Max(Ring + 60, Nose + Longest * 1.6 + 20) + Room, Between = Longest * 0.6 + 25;
	for (FPortBerth& Berth : Port.Berths)
	{
		const auto Before = Algo::CountIf(Port.Berths, [&](const FPortBerth& O) { return O.Side == Berth.Side && O.Nose.X < Berth.Nose.X; });
		Berth.Lane = At.Y + Berth.Side * (First + Before * Between);
		Berth.Up = Before * Storey;
	}
	return Ports.Num() - 1;
}

int32 FTraffic::AddShip(const FAssembly& Ship, int32 InPort, int32 InBerth, double Delay)
{
	FVoyage& V = Ships.AddDefaulted_GetRef();
	V.Name = FString::Printf(TEXT("%s %d"), *Ship.Name, 1 + int32(Algo::CountIf(Ships, [&](const FVoyage& O) { return O.Assembly.Name == Ship.Name; })));
	V.Assembly = Ship;
	V.Port = InPort;
	V.Berth = InBerth;
	V.Next = Delay;
	V.FullWater = Ship.Water;
	V.Flight.Water = Ship.Water * 0.1;  // it has just arrived
	for (int32 I = 0; I < Ship.Parts.Num(); ++I)
		if (Ship.Parts[I].Good != INDEX_NONE)
		{
			V.Holds.Add(I);
			V.Goods.Add(Ship.Parts[I].Good);
			V.bTaken.Add(false);
		}
	// Every lane has its own direction. The lanes of a station spread like a fan, and stations side by side look a little away from each other, so no way crosses another one.
	const double Middle = Ports[InPort].At.Y;
	V.Course = UE_DOUBLE_PI - FMath::DegreesToRadians(FMath::Clamp(Middle / 100, -40.0, 40.0) + (Ports[InPort].Berths[InBerth].Lane - Middle) / 60);
	// the arm holds the fixture on the side of the pier
	const int32 Way = Ports[InPort].Berths[InBerth].Side;
	for (const FPart& P : Ship.Parts)
		if (P.Type == Catalogue->Find(TEXT("grapple_fixture")) && FMath::Sign(P.At.Y) == Way)
			V.Grip = FVector(P.At.X + P.Size.X / 2.0, Way > 0 ? P.At.Y + P.Size.Y : P.At.Y, P.At.Z + P.Size.Z / 2.0) * Metres;
	ensureMsgf(!V.Grip.IsZero(), TEXT("the arm cannot hold %s"), *Ship.Name);
	// from far away it brings what is not made here
	const TArray<int32>& Makes = Ports[InPort].Makes;
	TArray<int32> Needed;
	for (int32 G = 0; G < Catalogue->Goods.Num(); ++G)
		if (!Makes.Contains(G))
			Needed.Add(G);
	for (int32 I = 0; I < V.Goods.Num(); ++I)
		V.Brings.Add(Makes.Contains(V.Goods[I]) ? Needed[(Ships.Num() + I / 4) % Needed.Num()] : V.Goods[I]);
	V.Flight.Yaw = Ports[InPort].Berths[InBerth].Yaw();
	V.Body = FShipBody::Make(*Catalogue, V.Assembly, V.Holds, V.Goods, V.Flight.Water);
	V.Flight.Position = DockedCentre(V);
	V.Flight.Power.SetNumZeroed(V.Body.Jets.Num());
	return Ships.Num() - 1;
}

FVector FTraffic::DockedCentre(const FVoyage& Ship) const
{
	const FPortBerth& B = Ports[Ship.Port].Berths[Ship.Berth];
	FFlight Docked;
	Docked.Yaw = B.Yaw();
	return B.Nose + Docked.Turned(Ship.Body.Centre);
}

FVector FTraffic::Gate(const FVoyage& Ship) const
{
	const FPort& Port = Ports[Ship.Port];
	return FVector(Port.Safe, Port.Berths[Ship.Berth].Lane, DockedCentre(Ship).Z + Port.Berths[Ship.Berth].Up);
}

FVector FTraffic::OnCourse(const FVoyage& Ship, double Along, double Up) const
{
	const FVector Ahead = Ship.Ahead(), Aside(-Ahead.Y, Ahead.X, 0), From = Ship.Flight.Position - Gate(Ship);
	return Ahead * Along + Aside * FMath::Clamp(-(From | Aside) / 10, -0.3, 0.3) + FVector(0, 0, FMath::Clamp((Up - From.Z) / 10, -0.3, 0.3));
}

FVector FTraffic::HoldCentre(const FVoyage& Ship) const
{
	return DockedCentre(Ship) + FVector(0, Ports[Ship.Port].Berths[Ship.Berth].Side * ArmWay, 0);
}

double FTraffic::Catch(const FVoyage& Ship)
{
	return FMath::Min(0.8 * ArmSpeed, 0.85 * FMath::Sqrt(ArmForce / Ship.Body.Mass * ArmWay));
}

double FTraffic::Bend(const FVoyage& Ship)
{
	const FVector Most = Ship.Body.Push() / Ship.Body.Mass;
	return FMath::Max(1e-6, FMath::Sin(FMath::Abs(FMath::FindDeltaAngleRadians(Ship.Course, UE_DOUBLE_PI)) / 2) / FMath::Min(Most.X, Most.Y));
}

double FTraffic::AtGate(const FVoyage& Ship, bool bComes) const { return FMath::Min(OnLane, FMath::Sqrt((bComes ? CurveIn : Curve) / Bend(Ship))); }

bool FTraffic::MoveArm(FVoyage& Ship)
{
	FPortBerth& Berth = Ports[Ship.Port].Berths[Ship.Berth];
	const bool bHold = Ship.Stage == EStage::Held || Ship.Stage == EStage::Pushing || Ship.Stage == EStage::Grabbing || Ship.Stage == EStage::Pulling;
	const bool bWait = Ship.Stage == EStage::Berthing;
	double Open = -1, Way = 0;
	if (bWait)
	{
		// it waits where the ship will come, and opens just before
		FFlight There = Ship.Flight;
		There.Position = HoldCentre(Ship);
		There.Yaw = Berth.Yaw();
		Way = (There.Nose(Ship.Body) + There.Turned(Ship.Grip)).Y - Berth.ArmBase;
		if (FVector::Dist(Ship.Flight.Position, There.Position) < (Unfold + 2) * FMath::Max(Catch(Ship), Ship.Flight.Velocity.Size()) && FMath::Abs(Way) < 0.1)
			Open = 1;
	}
	else if (bHold)
	{
		Way = GripAt(Ship).Y - Berth.ArmBase;
		if (FMath::Abs(Way) < 3 * Carriage * Tick)
			Open = 1;
		else if (Berth.ArmOut > 0)
			Open = 0;
	}
	Berth.ArmBase += FMath::Clamp(Way, -1.5 * Carriage * Tick, 1.5 * Carriage * Tick);
	Berth.ArmOut = FMath::Clamp(Berth.ArmOut + Open * Tick / Unfold, 0.0, 1.0);
	return Berth.ArmOut == (bHold || bWait ? 1 : 0);
}

bool FTraffic::ByArm(FVoyage& Ship, const FVector& To, double Yaw, bool bLetGo)
{
	FFlight& F = Ship.Flight;
	const FShipBody& B = Ship.Body;
	const FVector Way = To - F.Position;
	const double Left = Way.Size(), Angle = FMath::FindDeltaAngleRadians(F.Yaw, Yaw);
	if (bLetGo ? (Way | (To - DockedCentre(Ship))) <= 0 : Left < 0.05 && F.Velocity.Size() < 0.04)
		return true;
	const double Fast = bLetGo ? ArmSpeed : FMath::Min3(ArmSpeed, Left / 2.0, FMath::Sqrt(ArmForce / B.Mass * Left));
	const FVector Push = ((Way.GetSafeNormal() * Fast - F.Velocity) / 0.8 * B.Mass).GetClampedToMaxSize(ArmForce);
	F.Step(B, {}, Tick, Push, FMath::Clamp((Angle / 3 - F.Spin) / 0.8 * B.Inertia, -20 * ArmForce, 20 * ArmForce));
	return false;
}

TArray<FPathPoint> FTraffic::Predict(int32 Index) const
{
	// a small world with only this ship and its port
	FTraffic Alone;
	Alone.Catalogue = Catalogue;
	Alone.Ports = {Ports[Ships[Index].Port]};
	Alone.Ships = {Ships[Index]};
	FVoyage& V = Alone.Ships[0];
	V.Port = 0;
	V.Trail.Reset();
	TArray<FPathPoint> Points = {{V.Flight.Position, V.Flown, V.Stage}};
	for (int32 I = 0; I < 3600 / Tick; ++I)
	{
		const EStage Before = V.Stage;
		Alone.Step();
		const bool bEnd = V.IsAway() || V.Stage == EStage::Trading;
		if (bEnd || V.Stage != Before || V.Flown >= Points.Last().Time + 1)
			Points.Add({V.Flight.Position, V.Flown, V.Stage});
		if (bEnd)
			break;
	}
	return Points;
}

bool FTraffic::Hit(int32 Index, const FVector& Speed, double Spin)
{
	FVoyage& Ship = Ships[Index];
	if (Ship.IsAway() || Ship.Stage <= EStage::Held)
		return false;
	Ship.Flight.Velocity += Speed;
	Ship.Flight.Spin += Spin;
	if (Ship.Stage == EStage::Pushing || Ship.Stage == EStage::Letting)
		Go(Ship, EStage::Backing);
	else if (Ship.Stage == EStage::Grabbing || Ship.Stage == EStage::Pulling)
		Go(Ship, EStage::Berthing);
	return true;
}

TArray<FPathPoint> FTraffic::Whole(const FVoyage& Ship, const TArray<FPathPoint>& Ahead)
{
	TArray<FPathPoint> All;
	for (const FPathPoint& P : Ship.Trail)
		if (Ahead.IsEmpty() || P.Time < Ahead[0].Time)
			All.Add(P);
	All.Append(Ahead);
	return All;
}

double FTraffic::Off(const TArray<FPathPoint>& Way, const FVoyage& Ship)
{
	for (int32 I = 1; I < Way.Num(); ++I)
		if (Way[I].Time >= Ship.Flown)
		{
			const double Long = Way[I].Time - Way[I - 1].Time, Part = Long > 0 ? FMath::Clamp((Ship.Flown - Way[I - 1].Time) / Long, 0.0, 1.0) : 1.0;
			return FVector::Dist(FMath::Lerp(Way[I - 1].At, Way[I].At, Part), Ship.Flight.Position);
		}
	return 0;
}

void FTraffic::Weigh(FVoyage& Ship)
{
	const FVector Nose = Ship.Flight.Nose(Ship.Body);
	Ship.Body = FShipBody::Make(*Catalogue, Ship.Assembly, Ship.Holds, Ship.Goods, Ship.Flight.Water);
	Ship.Flight.Position = Nose + Ship.Flight.Turned(Ship.Body.Centre);
}

void FTraffic::Advance(double Seconds)
{
	Rest += Seconds;
	for (; Rest >= Tick; Rest -= Tick)
		Step();
}

void FTraffic::Step()
{
	for (int32 I = Moves.Num() - 1; I >= 0; --I)
	{
		FMove& M = Moves[I];
		if ((M.Time += Tick) < M.Seconds)
			continue;
		FVoyage& Ship = Ships[M.Ship];
		FPortBerth& Berth = Ports[Ship.Port].Berths[Ship.Berth];
		(M.bToShip ? Ship.Goods[M.Hold] : Berth.Goods[M.Place]) = M.Good;
		Ship.bTaken[M.Hold] = Berth.bTaken[M.Place] = false;
		Moves.RemoveAt(I);
	}
	for (FPort& P : Ports)
		for (FPortBerth& B : P.Berths)
			Restock(P, B);
	for (int32 I = 0; I < Ships.Num(); ++I)
	{
		FVoyage& Ship = Ships[I];
		Ship.Time += Tick;
		if (Ship.Stage != EStage::Trading && Ship.Stage != EStage::Waiting && !Ship.IsAway())
			Ship.Flown += Tick;
		if (Ship.Stage == EStage::Trading)
			MoveArm(Ship);
		if (Ship.Stage == EStage::Trading)
			Trade(I);
		else
			Fly(I);
		if (Ship.Flown == 0)
			Ship.Trail.Reset();
		if (Ship.Stage != EStage::Trading && Ship.Stage != EStage::Waiting && !Ship.IsAway() && (Ship.Trail.IsEmpty() || Ship.Trail.Last().Stage != Ship.Stage || Ship.Flown >= Ship.Trail.Last().Time + 1))
			Ship.Trail.Add({Ship.Flight.Position, Ship.Flown, Ship.Stage});
	}
}

void FTraffic::Restock(FPort& Port, FPortBerth& Berth)
{
	// Made up until the economy is connected: the station uses what ships bring, and makes what it sells.
	if ((Berth.Restock += Tick) < 6.0)
		return;
	Berth.Restock = 0;
	int32 Free = INDEX_NONE, Brought = INDEX_NONE, ForSale = 0;
	for (int32 I = Berth.Goods.Num() - 1; I >= 0; --I)
	{
		ForSale += Port.Makes.Contains(Berth.Goods[I]);
		if (Berth.bTaken[I])
			continue;
		if (Berth.Goods[I] == INDEX_NONE)
			Free = I;
		else if (!Port.Makes.Contains(Berth.Goods[I]))
			Brought = I;
	}
	if (Brought != INDEX_NONE)
		Berth.Goods[Brought] = INDEX_NONE;
	else if (Free != INDEX_NONE && ForSale < Berth.Usual)
		Berth.Goods[Free] = Port.Makes[Free / 2 % Port.Makes.Num()];
}

void FTraffic::StartMove(int32 Index, bool bToShip, int32 Hold, int32 Place)
{
	FVoyage& Ship = Ships[Index];
	FPortBerth& Berth = Ports[Ship.Port].Berths[Ship.Berth];
	FMove M;
	M.Ship = Index;
	M.Number = ++Moved;
	M.bToShip = bToShip;
	M.Hold = Hold;
	M.Place = Place;
	int32& From = bToShip ? Berth.Goods[Place] : Ship.Goods[Hold];
	M.Good = From;
	From = INDEX_NONE;
	Ship.bTaken[Hold] = Berth.bTaken[Place] = true;
	// Out of the ship, across, and to the pier. A place on top is left upwards, one below downwards, one at the side both ways. Those that come fly higher than those that go.
	const FPart& P = Ship.Assembly.Parts[Ship.Holds[Hold]];
	const FVector InShip = (FVector(P.At) + FVector(P.Size) / 2) * Metres;
	const FVector A = Ship.Flight.Nose(Ship.Body) + Ship.Flight.Turned(InShip), B = Berth.At[Place];
	const double High = bToShip ? 14 : 20, AtPier = B.Z + (Berth.bLow[Place] ? -High : High) - (B.Z - Berth.Nose.Z);
	const bool bTop = P.At.Z >= 2, bBelow = P.At.Z + P.Size.Z <= -2;
	const double AtShip = bTop ? Berth.Nose.Z + High : bBelow ? Berth.Nose.Z - High : AtPier;
	M.Way = {A, FVector(A.X, A.Y, AtShip)};
	if (AtShip != AtPier)  // around the pier
	{
		const double Past = B.X + 14;
		M.Way.Add(FVector(Past, B.Y, AtShip));
		M.Way.Add(FVector(Past, B.Y, AtPier));
	}
	M.Way.Add(FVector(B.X, B.Y, AtPier));
	M.Way.Add(B);
	if (bToShip)
		Algo::Reverse(M.Way);
	for (int32 I = 1; I < M.Way.Num(); ++I)
		M.Length += FVector::Dist(M.Way[I - 1], M.Way[I]);
	M.Seconds = M.Length / 3.0;
	Moves.Add(M);
}

void FTraffic::Trade(int32 Index)
{
	FVoyage& Ship = Ships[Index];
	FPort& Port = Ports[Ship.Port];
	FPortBerth& Berth = Port.Berths[Ship.Berth];
	Ship.Reactor = FMath::Max(0.0, Ship.Reactor - Tick / WarmUp);
	if ((Ship.Next -= Tick) > 0)
		return;
	Ship.Flight.Water = FMath::Min(Ship.FullWater, Ship.Flight.Water + Ship.FullWater * PerContainer / 60);  // tanks are filled at the same time
	Ship.Next = PerContainer;
	int32 Full = INDEX_NONE, Empty = INDEX_NONE, Free = INDEX_NONE, ForSale = INDEX_NONE;
	for (int32 I = Ship.Goods.Num() - 1; I >= 0; --I)
		if (!Ship.bTaken[I])
		{
			if (Ship.Goods[I] == INDEX_NONE)
				Empty = I;
			else if (!Port.Makes.Contains(Ship.Goods[I]))
				Full = Full == INDEX_NONE ? I : Full;  // the last one first
		}
	for (int32 I = Berth.Goods.Num() - 1; I >= 0; --I)
		if (!Berth.bTaken[I])
		{
			if (Berth.Goods[I] == INDEX_NONE)
				Free = I;
			else if (Port.Makes.Contains(Berth.Goods[I]))
				ForSale = I;
		}
	if (Full != INDEX_NONE && Free != INDEX_NONE)
		StartMove(Index, false, Full, Free);
	else if (Empty != INDEX_NONE && ForSale != INDEX_NONE)
		StartMove(Index, true, Empty, ForSale);
	else if (Full == INDEX_NONE && Empty == INDEX_NONE && !Ship.bTaken.Contains(true) && Ship.Flight.Water >= Ship.FullWater)
	{
		Weigh(Ship);
		Ship.Flight.Position = DockedCentre(Ship);
		++Ship.Leg;
		Ship.Flown = 0;
		Go(Ship, EStage::Waiting);
	}
}

void FTraffic::Fly(int32 Index)
{
	FVoyage& Ship = Ships[Index];
	FPort& Port = Ports[Ship.Port];
	const FPortBerth& Berth = Port.Berths[Ship.Berth];
	FFlight& F = Ship.Flight;
	const FShipBody& B = Ship.Body;
	const FVector Docked = DockedCentre(Ship), Hold = HoldCentre(Ship);
	const double LaneZ = Docked.Z + Berth.Up;
	const double Outwards = UE_DOUBLE_PI;  // the nose to -X, away from the station
	const double Strong = B.MainForce() / B.Mass, Fast = AtGate(Ship, Ship.Stage >= EStage::Away);
	const FVector Most = B.Push() / B.Mass;
	// The speed towards something Left metres away, so that the ship can still have the speed End there. Never slower than the curve needs, never faster than it can brake.
	auto Towards = [](double Left, double Can, double Limit, double End = 0)
	{
		const double Way = FMath::Abs(Left), Speed = FMath::Sqrt(End * End + 2 * Planned * Can * Way);
		return FMath::Sign(Left) * FMath::Min3(Limit, Speed, End + Way / 4);
	};
	// aside first or along the lane first, and the height never disturbs them
	auto Curved = [&](const FVector& Wanted, bool bAside)
	{
		const FVector Change = Wanted - F.Velocity, X(Change.X, 0, 0), Y(0, Change.Y, 0);
		FVector Speed = bAside ? FAutopilot::Fit(B, F, Y, X) : FAutopilot::Fit(B, F, X, Y);
		Speed.Z = Wanted.Z;
		return Speed;
	};
	const double Upwards = Towards(LaneZ - F.Position.Z, Most.Z, OnLane);
	switch (Ship.Stage)
	{
	case EStage::Waiting:
		Ship.bOutside = false;
		Go(Ship, EStage::Held);
		return;
	case EStage::Held:
		if (MoveArm(Ship))
			Go(Ship, EStage::Pushing);
		return;
	case EStage::Pushing:
		MoveArm(Ship);
		if (ByArm(Ship, Hold, Berth.Yaw(), true))
			Go(Ship, EStage::Letting);
		return;
	case EStage::Letting:
		// the claws open and the ship just goes on
		MoveArm(Ship);
		F.Step(B, {}, Tick);
		if (Ship.Time > 2)
			Go(Ship, EStage::Backing);
		return;
	case EStage::Backing:
	{
		// One curve from the dock into the lane: outwards, and as soon as its nose has passed the piers and the other ships it turns and speeds up along the lane at the same time.
		MoveArm(Ship);
		const bool bFree = Ship.bOutside = Ship.bOutside || Out(Ship) + B.Centre.X > Port.Clear + 4;
		const double Aside = Berth.Lane - F.Position.Y;
		// while it turns, its weaker side has to stop it at the lane
		const FVector Speed(bFree ? -Fast : Towards(Docked.X - F.Position.X, Most.Y, 0.5), Towards(Aside, FMath::Min(Most.X, Most.Y), OnLane), bFree ? Upwards : FMath::Min(Upwards, 1.0));
		F.Step(B, FAutopilot::Keep(B, F, Curved(Speed, true), bFree ? Outwards : Berth.Yaw()), Tick);
		if (bFree && FMath::Abs(Aside) < 4 && FMath::Abs(F.Velocity.Y) < 0.6 && FMath::Abs(FMath::FindDeltaAngleRadians(F.Yaw, Outwards)) < 0.2)
			Go(Ship, EStage::Leaving);
		return;
	}
	case EStage::Leaving:
	{
		// Near the gate it turns its nose and its speed into the direction of its course. The curve begins so early that it ends on the line of the course.
		const double Early = F.Velocity.SizeSquared2D() * Bend(Ship);
		const FVector Lane(-Fast, Towards(Berth.Lane - F.Position.Y, Most.Y, 0.5), Upwards);
		const bool bNose = F.Position.X < Port.Safe + FMath::Max(Fast * 30, Early + 100), bBend = F.Position.X < Port.Safe + Early;
		F.Step(B, FAutopilot::Keep(B, F, bBend ? OnCourse(Ship, Fast, 0) : Lane, bNose ? Ship.Course : Outwards), Tick);
		// the reactors start when it is on its way, and are ready where the drive may burn
		Ship.Reactor = FMath::Min(1.0, Ship.Reactor + Tick / WarmUp);
		if (F.Position.X < Port.Safe && Ship.Reactor >= 1 && FMath::Abs(FMath::FindDeltaAngleRadians(F.Yaw, Ship.Course)) < 0.02
			&& (F.Velocity - OnCourse(Ship, F.Velocity | Ship.Ahead(), 0)).Size() < 0.2)
			Go(Ship, EStage::Burning);
		return;
	}
	case EStage::Burning:
	{
		F.Step(B, FAutopilot::Keep(B, F, OnCourse(Ship, F.Velocity | Ship.Ahead(), 0), Ship.Course, 1.0), Tick);
		if (Away(Ship) > Far)
			Go(Ship, EStage::Away);
		return;
	}
	case EStage::Away:
		if (Ship.Time < Gone)
			return;
		// It comes back with other cargo and nearly empty tanks, and has been braking for a long time: the drive points to where it flies.
		Ship.Goods = Ship.Brings;
		F.Water = Ship.FullWater * 0.1;
		Weigh(Ship);
		F.Yaw = Ship.Course;
		F.Spin = 0;
		F.Position = Gate(Ship) + Ship.Ahead() * Far + FVector(0, 0, Higher);
		F.Velocity = Ship.Ahead() * -FMath::Sqrt(FMath::Square(AtGate(Ship, true)) + 2 * 0.9 * Ship.Body.MainForce() / Ship.Body.Mass * Far);
		for (int32 I = 0; I < F.Power.Num(); ++I)
			F.Power[I] = Ship.Body.Jets[I].bMain ? 0.9 : 0.0;
		Ship.Reactor = 1;
		++Ship.Leg;
		Ship.Flown = 0;
		Go(Ship, EStage::Braking);
		return;
	case EStage::Braking:
	{
		const FVector Ahead = Ship.Ahead();
		// the drive stops so early that the ship does not slide past its lane
		const double Left = FMath::Max(1.0, ((F.Position - Gate(Ship)) | Ahead) - (80 + Fast * Fast * FMath::Abs(FMath::Sin(Ship.Course)) / (2 * Planned * FMath::Min(Most.X, Most.Y)))), Speed = -(F.Velocity | Ahead);
		const FVector Line = OnCourse(Ship, -Speed, Higher);
		if (Speed <= Fast + 0.2)
		{
			F.Step(B, FAutopilot::Keep(B, F, Line, Ship.Course), Tick);
			Go(Ship, EStage::Arriving);
			return;
		}
		const double Needed = (Speed * Speed - Fast * Fast) / (2 * Left) / Strong;
		F.Step(B, FAutopilot::Keep(B, F, Line, Ship.Course, FMath::Clamp(Needed, 0.05, 1.0)), Tick);
		return;
	}
	case EStage::Arriving:
	case EStage::Berthing:
	{
		// One curve from the lane to the arm: it brakes along the lane, turns and flies inwards at the same time.
		Ship.Reactor = FMath::Max(0.0, Ship.Reactor - Tick / WarmUp);
		MoveArm(Ship);
		// the turn needs so many seconds, and in the last part of the lane only its weaker side brakes
		const double Turning = UE_DOUBLE_HALF_PI / FAutopilot::Turning + FAutopilot::Turning * B.Inertia / (FAutopilot::Careful * B.Twist()) + 10;
		const double Slow = Planned * FMath::Min(Most.X, Most.Y), Last = 0.5 * Slow * Turning * Turning, X = Docked.X - F.Position.X;
		const double Along = FMath::Abs(X) < Last ? Towards(X, Slow / Planned, OnLane) : FMath::Sign(X) * FMath::Min(OnLane, FMath::Sqrt(2 * Slow * Last + 2 * Planned * Most.X * (FMath::Abs(X) - Last)));  // also back, when something has pushed it too far
		const double Side = Berth.Side, Now = Out(Ship), Door = Port.Clear - B.Centre.X + 6, In = (Hold.Y - Port.At.Y) * Side;
		const double Angle = FMath::FindDeltaAngleRadians(F.Yaw, Berth.Yaw());
		// between the piers it may only fly when it is in front of its berth and looks at it
		const bool bBetween = Now < Door;
		const bool bRight = FMath::Abs(X) < (bBetween ? 2 : 1.4) && FMath::Abs(F.Velocity.X) < 0.3 && FMath::Abs(Angle) < (bBetween ? 0.06 : 0.04) && FMath::Abs(Docked.Z - F.Position.Z) < 3;
		// So many seconds until it looks at its berth and is in front of it. It flies inwards just as fast as this needs, so it never has to wait at the piers.
		const double Speeds = FMath::Abs(F.Velocity.X), Turns = FMath::Abs(Angle) < 0.04 ? 0 : FMath::Abs(Angle) / FAutopilot::Turning + 6;
		const double Slides = FMath::Abs(X) < 1.4 ? 0 : FMath::Abs(X) > Last ? Turning + (FMath::Abs(X) - Last) / FMath::Max(1.0, Speeds) : 2 * FMath::Abs(X) / FMath::Max(0.5, Speeds) + 3;
		const double Until = FMath::Max(Turns, Slides) * 1.1 + 1, Lane = (Berth.Lane - Port.At.Y) * Side;
		const double Inside = Towards(Now - In, Most.X, OnLane, Catch(Ship)), AtDoor = Towards(Door - In, Most.X, OnLane, Catch(Ship));
		const bool bInwards = Ship.Stage == EStage::Berthing || (X < Last + 150 && (Lane - Door) / Until > 0.5 * AtDoor);
		double Inwards;
		if (Ship.Stage == EStage::Arriving && !bInwards)
			Inwards = Towards(Now - Lane, FMath::Min(Most.X, Most.Y), FMath::Max(2.0, Fast * FMath::Abs(FMath::Sin(Ship.Course))));
		else if (bRight)
			Inwards = Inside;
		else
			Inwards = bBetween ? Towards(Now - Door - 2, FMath::Min(Most.X, Most.Y), OnLane) : FMath::Min3(Inside, (Now - Door) / Until, FMath::Sqrt(2 * 0.85 * (FMath::Abs(Angle) < 0.3 ? Most.X : FMath::Min(Most.X, Most.Y)) * (Now - Door)));  // and it could still stop there
		// it keeps its height until it is in its own lane, below fly those that go
		const double Down = Towards(LaneZ + (FMath::Abs(Now - Lane) < 25 ? 0 : Higher) - F.Position.Z, Most.Z, OnLane);
		// what has to brake comes first: into the lane, or before the door
		const bool bAside = Ship.Stage == EStage::Arriving || -F.Velocity.Y * Side > Inwards;
		const FVector Speed(Along, -Side * Inwards, Ship.Stage == EStage::Arriving ? Down : Towards(Docked.Z - F.Position.Z, Most.Z, OnLane));
		F.Step(B, FAutopilot::Keep(B, F, Curved(Speed, bAside), X < Last || Ship.Stage == EStage::Berthing ? Berth.Yaw() : Outwards), Tick);
		if (Ship.Stage == EStage::Arriving && (bInwards || X < Last))
			Go(Ship, EStage::Berthing);
		if (bRight && Out(Ship) <= In)
			Go(Ship, EStage::Grabbing);
		return;
	}
	case EStage::Grabbing:
		// the arm is open and takes the ship while it moves
		F.Step(B, {}, Tick);
		if (MoveArm(Ship))
			Go(Ship, EStage::Pulling);
		return;
	case EStage::Pulling:
	{
		MoveArm(Ship);
		if (ByArm(Ship, Docked, Berth.Yaw(), false))
		{
			// the latches of the port hold it
			F.Position = Docked;
			F.Yaw = Berth.Yaw();
			F.Velocity = F.Acceleration = F.Outside = FVector::ZeroVector;
			F.Spin = 0;
			for (double& P : F.Power)
				P = 0;
			Ship.Next = 8;
			Go(Ship, EStage::Trading);
		}
		return;
	}
	default:
		return;
	}
}

FString FTraffic::Tell(const FVoyage& Ship) const
{
	const double Speed = Ship.Flight.Velocity.Size();
	const FString Load = FString::Printf(TEXT("%d of %d containers"), Ship.Containers(), Ship.Goods.Num());
	const FString Moving = FString::Printf(TEXT("%.1f m/s   %.0f t"), Speed, Ship.Body.Mass);
	switch (Ship.Stage)
	{
	case EStage::Trading:
	{
		bool bIn = false, bOut = false;
		for (const FMove& M : Moves)
			if (&Ships[M.Ship] == &Ship)
				(M.bToShip ? bIn : bOut) = true;
		return FString::Printf(TEXT("%s, %s"), bOut ? TEXT("Unloading") : bIn ? TEXT("Loading") : TEXT("Docked"), *Load);
	}
	case EStage::Waiting: return TEXT("Ready to leave");
	case EStage::Held: return TEXT("The arm takes the ship");
	case EStage::Pushing: return TEXT("The arm pushes the ship out   ") + Moving;
	case EStage::Letting: return TEXT("The arm lets go   ") + Moving;
	case EStage::Grabbing: return TEXT("The arm takes the ship   ") + Moving;
	case EStage::Pulling: return TEXT("The arm pulls the ship in   ") + Moving;
	case EStage::Backing: return TEXT("Curve into the lane   ") + Moving;
	case EStage::Leaving: return Ship.Reactor > 0 ? FString::Printf(TEXT("Reactors start, %.0f %%   "), Ship.Reactor * 100) + Moving : TEXT("Leaving   ") + Moving;
	case EStage::Burning:
	case EStage::Braking: return FString::Printf(TEXT("%s, %.2f m/s2   "), Ship.Stage == EStage::Burning ? TEXT("Main drive") : TEXT("Main drive brakes"), Ship.Flight.Acceleration.Size()) + Moving;
	case EStage::Arriving: return TEXT("Arriving   ") + Moving;
	case EStage::Berthing: return FString::Printf(TEXT("Curve to the dock, %.0f m left   "), FVector::Dist(Ship.Flight.Position, HoldCentre(Ship))) + Moving;
	default: return TEXT("Far away");
	}
}
