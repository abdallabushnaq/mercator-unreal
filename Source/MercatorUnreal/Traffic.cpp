#include "Traffic.h"

#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "Algo/MinElement.h"
#include "Algo/Sort.h"
#include "StrategyCamera.h"

using MercatorGrid::Metres;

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
	Port.Channels = 10 * ((Ports.Num() - 1) % 9 + 1);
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
			FTugSpot& Spot = Berth.Spots.Add_GetRef(Lid(Station, P));
			Spot.At = At + Spot.At;
			Berth.Goods.Add(P.Good);
			Berth.bTaken.Add(false);
			Berth.Usual += P.Good != INDEX_NONE;
			Port.Clear = FMath::Max(Port.Clear, FMath::Abs(Berth.At.Last().Y - At.Y) + MercatorGrid::Cell * Metres);
		}
	}
	for (int32 I = 0; I < Station.Parts.Num(); ++I)
		if (const FPart& P = Station.Parts[I]; P.Type == Catalogue->Find(TEXT("cargo_tug")))
		{
			FTug& Tug = Tugs.AddDefaulted_GetRef();
			Tug.Port = Ports.Num() - 1;
			Tug.Part = I;
			// it belongs to the berth whose pier it stands on
			const FVector Foot = At + (FVector(P.At) + FVector(P.Size.X, P.Size.Y, 0) / 2) * Metres;
			double Near = TNumericLimits<double>::Max();
			for (int32 K = 0; K < Port.Berths.Num(); ++K)
				if (const double Way = Port.Berths[K].At.IsEmpty() ? Near : FMath::Abs(Port.Berths[K].At[1].X - Foot.X); Port.Berths[K].Side == FMath::Sign(P.At.Y) && Way < Near)
				{
					Near = Way;
					Tug.Berth = K;
				}
			Tug.Home = Tug.Spot = {Foot, FVector::UpVector, FVector(0, -FMath::Sign(P.At.Y), 0)};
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
	V.Called = FTalkBook::Get().ShipName(Ships.Num() - 1);
	V.Name = Ship.Name + TEXT(" ") + V.Called;
	V.Talk.Chance.Initialize(Ships.Num() * 131 + 7);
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

bool FTraffic::Lights(const FVoyage& Ship, FVector& At) const
{
	At = Ports[Ship.Port].Berths[Ship.Berth].Nose;
	switch (Ship.Stage)
	{
	case EStage::Held: case EStage::Pushing: case EStage::Letting: case EStage::Backing:
	case EStage::Arriving: case EStage::Berthing: case EStage::Grabbing: case EStage::Pulling:
		return FVector::Dist(At, Ship.Flight.Nose(Ship.Body)) < 600;
	default:
		return false;
	}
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
	Alone.Hour = Hour;  // who says "Good morning" needs another time than who does not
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
	for (FPort& P : Ports)
		for (FPortBerth& B : P.Berths)
			Restock(P, B);
	for (int32 I = 0; I < Ships.Num(); ++I)
	{
		FVoyage& Ship = Ships[I];
		Ship.Time += Tick;
		const EStage Before = Ship.Stage;
		const int32 Number = Ship.Talk.Number;
		Ship.Talk.Step(Tick);
		if (Ship.Talk.Number != Number)
		{
			Measure(Ship);
			Speak(Ship);
		}
		if (Ship.Stage != EStage::Trading && Ship.Stage != EStage::Waiting && !Ship.IsAway())
			Ship.Flown += Tick;
		if (Ship.Stage == EStage::Trading)
			MoveArm(Ship);
		if (Ship.Stage == EStage::Trading)
			Trade(I);
		else
			Fly(I);
		if (Ship.Stage != Before)
			Talk(Ship, Before);
		if (Ship.Flown == 0)
			Ship.Trail.Reset();
		if (Ship.Stage != EStage::Trading && Ship.Stage != EStage::Waiting && !Ship.IsAway() && (Ship.Trail.IsEmpty() || Ship.Trail.Last().Stage != Ship.Stage || Ship.Flown >= Ship.Trail.Last().Time + 1))
			Ship.Trail.Add({Ship.Flight.Position, Ship.Flown, Ship.Stage});
	}
	for (FTug& Tug : Tugs)
	{
		if (!Tug.Flies())
		{
			if (Tug.bHome)
				Tug.Gas = FMath::Min(FTug::Full, Tug.Gas + FTug::Fill * Tick);
			if ((Tug.Wait -= Tick) <= 0)
				Direct(Tug);
			continue;
		}
		const bool bThere = Tug.Step(Tick);
		if (Tug.Good != INDEX_NONE && !Tug.bOut && Tug.Time > Tug.Way.Legs[0].T[0] + 4)
		{
			Tug.bOut = true;
			(Tug.bToShip ? Ports[Tug.Port].Berths[Tug.Berth].bTaken[Tug.Place] : Ships[Tug.Ship].bTaken[Tug.Hold]) = false;
		}
		if (!bThere)
			continue;
		Tug.bHome = Tug.Spot.At == Tug.Home.At;
		if (Tug.Good == INDEX_NONE)
			continue;
		(Tug.bToShip ? Ships[Tug.Ship].Goods[Tug.Hold] : Ports[Tug.Port].Berths[Tug.Berth].Goods[Tug.Place]) = Tug.Good;
		Tug.Good = INDEX_NONE;
		Tug.bOrder = false;
		// the place is taken as long as it sits there
		Tug.bOnShip = Tug.bToShip;
		Tug.On = Tug.bToShip ? Tug.Hold : Tug.Place;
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

FTugSpot FTraffic::Lid(const FAssembly& A, const FPart& P)
{
	const FVector Middle = (FVector(P.At) + FVector(P.Size) / 2) * Metres;
	FTugSpot S;
	S.Out = P.At.Z >= 2 ? FVector::UpVector : P.At.Z + P.Size.Z <= -2 ? FVector::DownVector : A.bStation ? FVector::ForwardVector : FVector(0, FMath::Sign(Middle.Y), 0);
	S.Row = A.bStation ? FVector(0, -FMath::Sign(Middle.Y), 0) : FVector::ForwardVector;
	S.At = Middle + S.Out * FTug::Half;
	return S;
}

FTugSpot FTraffic::HoldSpot(const FVoyage& Ship, int32 Hold) const
{
	FTugSpot S = Lid(Ship.Assembly, Ship.Assembly.Parts[Ship.Holds[Hold]]);
	S.At = Ship.Flight.Nose(Ship.Body) + Ship.Flight.Turned(S.At);
	S.Out = Ship.Flight.Turned(S.Out);
	S.Row = Ship.Flight.Turned(S.Row);
	return S;
}

TArray<FTugWay> FTraffic::Roads(const FTug& Tug, const FTugSpot& To, bool bLoaded) const
{
	const FPortBerth& Berth = Ports[Tug.Port].Berths[Tug.Berth];
	const FTugSpot& From = Tug.Spot;
	const double Centre = FTugBody::Make(Tug.Gas, bLoaded ? FAssembly::CargoTons : 0.0).Centre.Z;
	const FVector A = From.At + From.Out * Centre, B = To.At + To.Out * Centre;
	// the lanes: above and below the ship and the pier
	double High = 7 * Metres, Low = -7 * Metres;
	for (const FVoyage& V : Ships)
		if (V.Port == Tug.Port && V.Berth == Tug.Berth)
		{
			High = FMath::Max(High, V.Assembly.Bounds().Max.Z * Metres);
			Low = FMath::Min(Low, V.Assembly.Bounds().Min.Z * Metres);
		}
	const double Aside = 9.0;
	const double Pier = Berth.At.IsEmpty() ? Berth.Nose.X : Berth.ArmX + 3 * Metres, Beyond = Pier + 5 * Metres + Aside;
	TArray<FTugWay> Result;
	auto Try = [&](const TArray<FVector>& Corners) { Result.Add(FTugWay::Plan(From, To, Corners, Tug.Gas, bLoaded)); };
	auto Side = [](const FVector& Out) { return FMath::Abs(Out.Z) < 0.5; };
	// along its own row there is nothing in the way, only between ship and pier the arm is there
	if (Side(From.Out) && From.Out.Equals(To.Out, 1e-3) && FMath::Abs(From.At.X - To.At.X) < 0.1 && !(From.Out.X > 0 && From.At.X < Pier))
		Try({A + From.Out * Aside, B + To.Out * Aside});
	// a second storey for those that would meet somebody in the first one
	for (int32 K = 0; K < 8; ++K)
	{
		const int32 First = K & 1, Last = K >> 1 & 1;
		const double More = 9.5 + (K >> 2) * 11;
		const double Lane[2] = {Berth.Nose.Z + High + More, Berth.Nose.Z + Low - More};
		if ((!Side(From.Out) && (From.Out.Z < 0) != (First == 1)) || (!Side(To.Out) && (To.Out.Z < 0) != (Last == 1)))
			continue;  // out of a row it goes straight
		TArray<FVector> C;
		FVector P = A;
		if (Side(From.Out))
			C.Add(P = A + From.Out * Aside);
		C.Add(P = FVector(P.X, P.Y, Lane[First]));
		const FVector End = Side(To.Out) ? B + To.Out * Aside : B;
		if (First != Last)
		{
			C.Add(FVector(Beyond, End.Y, Lane[First]));
			C.Add(FVector(Beyond, End.Y, Lane[Last]));
		}
		C.Add(FVector(End.X, End.Y, Lane[Last]));
		if (Side(To.Out))
			C.Add(End);
		Try(C);
	}
	Result.Sort([](const FTugWay& L, const FTugWay& R) { return L.Seconds < R.Seconds; });
	return Result;
}

bool FTraffic::Send(FTug& Tug, const FTugSpot& To, bool bLoaded)
{
	const FPortBerth& Berth = Ports[Tug.Port].Berths[Tug.Berth];
	TArray<const FTug*, TInlineAllocator<32>> Others;
	for (const FTug& O : Tugs)
		if (const FPortBerth& Its = Ports[O.Port].Berths[O.Berth]; &O != &Tug && O.Port == Tug.Port && Its.Side == Berth.Side && FMath::Abs(Its.Nose.X - Berth.Nose.X) < 100)
			Others.Add(&O);
	constexpr double Look = 0.25;
	for (const FTugWay& Way : Roads(Tug, To, bLoaded))
	{
		TArray<FTug::FPose, TInlineAllocator<256>> Mine;
		FTug Self = Tug;
		Self.Start(Way);
		for (double T = 0; T < Way.Seconds + Look; T += Look)
			Mine.Add(Self.Pose(T));
		bool bFree = true;
		for (const FTug* O : Others)
		{
			// also the time after it has arrived, while the other one still flies
			const int32 Steps = FMath::Max(Mine.Num(), O->Flies() ? FMath::CeilToInt((O->Way.Seconds - O->Time) / Look) + 1 : 0);
			const FTug::FPose Sits = O->Pose(0);
			for (int32 I = 0; I < Steps && bFree; ++I)
				bFree = !FTug::TooNear(Mine[FMath::Min(I, Mine.Num() - 1)], O->Flies() ? O->Pose(I * Look) : Sits);
			if (!bFree)
				break;
		}
		if (!bFree)
			continue;
		if (Tug.On != INDEX_NONE)
			(Tug.bOnShip ? Ships[Tug.Ship].bTaken[Tug.On] : Ports[Tug.Port].Berths[Tug.Berth].bTaken[Tug.On]) = false;
		Tug.On = INDEX_NONE;
		Tug.Stuck = 0;
		Tug.Start(Way);
		return true;
	}
	return false;
}

bool FTraffic::Order(FTug& Tug, int32 Index, bool bToShip)
{
	FVoyage& Ship = Ships[Index];
	const TArray<int32>& Makes = Ports[Tug.Port].Makes;
	FPortBerth& Berth = Ports[Tug.Port].Berths[Tug.Berth];
	TArray<int32> Holds, Places;
	for (int32 I = 0; I < Ship.Goods.Num(); ++I)
		if (!Ship.bTaken[I] && (bToShip ? Ship.Goods[I] == INDEX_NONE : Ship.Goods[I] != INDEX_NONE && !Makes.Contains(Ship.Goods[I])))
			Holds.Add(I);
	for (int32 I = 0; I < Berth.Goods.Num(); ++I)
		if (!Berth.bTaken[I] && (bToShip ? Berth.Goods[I] != INDEX_NONE && Makes.Contains(Berth.Goods[I]) : Berth.Goods[I] == INDEX_NONE))
			Places.Add(I);
	if (Holds.IsEmpty() || Places.IsEmpty())
		return false;
	auto Near = [](const FTugSpot& A, const FTugSpot& B) { return FVector::Dist(A.At + A.Out * 9, B.At + B.Out * 9); };
	auto Spot = [&](bool bOnShip, int32 I) { return bOnShip ? HoldSpot(Ship, I) : Berth.Spots[I]; };
	// Two tugs could wait for each other for ever: each on a container beside the place where the other one wants to go. So nobody takes an order beside the places of another one.
	auto Alone = [&](const FTugSpot& S)
	{
		return !Algo::AnyOf(Tugs, [&](const FTug& O)
		{
			if (&O == &Tug || O.Port != Tug.Port || O.Berth != Tug.Berth || O.bHome)
				return false;
			return FTug::TooNear(FTug::Sits(S, false), FTug::Sits(O.Spot, false)) || (O.bOrder && FTug::TooNear(FTug::Sits(S, false), FTug::Sits(O.bToShip ? HoldSpot(Ship, O.Hold) : Berth.Spots[O.Place], false)));
		});
	};
	Holds.RemoveAll([&](int32 I) { return !Alone(Spot(true, I)); });
	Places.RemoveAll([&](int32 I) { return !Alone(Spot(false, I)); });
	if (Holds.IsEmpty() || Places.IsEmpty())
		return false;
	TArray<int32>& From = bToShip ? Places : Holds;
	TArray<int32>& To = bToShip ? Holds : Places;
	// in the same row of the pier two tugs would wait for each other, and there is space enough
	auto Shared = [&](bool bOnShip, int32 I)
	{
		return !bOnShip && Algo::AnyOf(Tugs, [&](const FTug& O)
		{
			return &O != &Tug && O.Port == Tug.Port && O.Berth == Tug.Berth && !O.bHome && O.Place != INDEX_NONE && FMath::Abs(Berth.At[O.Place].Y - Berth.At[I].Y) < 9.5;
		}) ? 60.0 : 0.0;
	};
	Algo::SortBy(From, [&](int32 I) { return Near(Tug.Spot, Spot(!bToShip, I)) + Shared(!bToShip, I); });
	for (int32 K = 0; K < FMath::Min(4, From.Num()); ++K)
	{
		// a few that are far from each other, if the nearest is where another tug works
		const int32 Source = From[K * From.Num() / 4 < From.Num() ? K * From.Num() / 4 : K];
		const FTugSpot Begin = Spot(!bToShip, Source);
		if (!Send(Tug, Begin, false))
			continue;
		const int32* Target = Algo::MinElementBy(To, [&](int32 I) { return Near(Begin, Spot(bToShip, I)) + Shared(bToShip, I); });
		Tug.Ship = Index;
		Tug.bToShip = bToShip;
		Tug.bOrder = true;
		Tug.Hold = bToShip ? *Target : Source;
		Tug.Place = bToShip ? Source : *Target;
		Ship.bTaken[Tug.Hold] = Berth.bTaken[Tug.Place] = true;
		return true;
	}
	return false;
}

void FTraffic::Direct(FTug& Tug)
{
	Tug.Wait = 1;  // if nothing comes of it, it asks again in a second
	FPortBerth& Berth = Ports[Tug.Port].Berths[Tug.Berth];
	if (Tug.bOrder)
	{
		// it sits on the container that it has to bring
		FVoyage& Ship = Ships[Tug.Ship];
		int32& Source = Tug.bToShip ? Berth.Goods[Tug.Place] : Ship.Goods[Tug.Hold];
		if (Send(Tug, Tug.bToShip ? HoldSpot(Ship, Tug.Hold) : Berth.Spots[Tug.Place], true))
		{
			Tug.Good = Source;
			Source = INDEX_NONE;
		}
		return;
	}
	const int32 Index = Ships.IndexOfByPredicate([&](const FVoyage& V) { return V.Port == Tug.Port && V.Berth == Tug.Berth && V.Stage == EStage::Trading && V.Next <= 0; });
	if (Index != INDEX_NONE && (Tug.bHome ? Tug.Gas >= FTug::Full : Tug.Gas > FTug::Low))
	{
		// from the pier it takes something along to the ship, and from the ship something back
		const bool bFirst = Tug.On != INDEX_NONE && !Tug.bOnShip;
		if (Order(Tug, Index, bFirst) || Order(Tug, Index, !bFirst))
			return;
	}
	// nothing to do, or it stands in the way of somebody
	if (!Tug.bHome && (Tug.Gas <= FTug::Low || Index == INDEX_NONE || (Tug.Stuck += 1) > 3))
		Send(Tug, Tug.Home, false);
}

bool FTraffic::HasTugs(const FVoyage& Ship) const
{
	return Tugs.ContainsByPredicate([&](const FTug& T) { return T.Port == Ship.Port && T.Berth == Ship.Berth && !T.bHome; });
}

void FTraffic::Trade(int32 Index)
{
	FVoyage& Ship = Ships[Index];
	const FPort& Port = Ports[Ship.Port];
	Ship.Reactor = FMath::Max(0.0, Ship.Reactor - Tick / WarmUp);
	if ((Ship.Next -= Tick) > 0)
		return;
	Ship.Flight.Water = FMath::Min(Ship.FullWater, Ship.Flight.Water + Ship.FullWater * Tick / Filling);  // tanks are filled at the same time
	// everything is changed: it asks at once, while the last tugs fly home
	for (int32 Good : Ship.Goods)
		if (Good == INDEX_NONE || !Port.Makes.Contains(Good))
			return;
	if (Ship.Flight.Water < Ship.FullWater)
		return;
	Weigh(Ship);
	Ship.Flight.Position = DockedCentre(Ship);
	++Ship.Leg;
	Ship.Flown = 0;
	Go(Ship, EStage::Waiting);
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
		if (Ship.Talk.Heard(ECall::ReadyForArm) && !HasTugs(Ship))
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
		if (F.Position.X < Port.Safe && Ship.Reactor >= 1 && Ship.Talk.Heard(ECall::DriveBack) && FMath::Abs(FMath::FindDeltaAngleRadians(F.Yaw, Ship.Course)) < 0.02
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
		// it keeps its height until it is cleared and in its own lane, below fly those that go
		const double Down = Towards(LaneZ + (FMath::Abs(Now - Lane) < 25 && Ship.Talk.Heard(ECall::ComeIn) ? 0 : Higher) - F.Position.Z, Most.Z, OnLane);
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

void FTraffic::Talk(FVoyage& Ship, EStage Before)
{
	FTalk& T = Ship.Talk;
	switch (Ship.Stage)
	{
	case EStage::Waiting:
		T.NewLeg();
		T.Say({ECall::AskLeave, ECall::MayLeave, ECall::ReadyForArm});
		break;
	case EStage::Backing:
		T.Say({ECall::Free});
		break;
	case EStage::Leaving:  // long before the end of the lane
		T.Say({ECall::AskDrive, ECall::MayDrive, ECall::DriveBack});
		break;
	case EStage::Burning:
		T.Say({ECall::LaneFree, ECall::Goodbye});
		break;
	case EStage::Braking:
		T.NewLeg();
		T.Say({ECall::AskDock, ECall::GiveDock, ECall::TakeDock, ECall::CallLane, ECall::LaneAnswers, ECall::LaneBack});
		break;
	case EStage::Arriving:
		T.Say({ECall::DriveOff, ECall::ComeIn, ECall::ComesIn});
		break;
	case EStage::Pulling:
		T.Say({ECall::Got, ECall::ThrustersOff});
		break;
	case EStage::Trading:
		if (Before == EStage::Pulling)
			T.Say({ECall::Locked, ECall::Docked});
		break;
	default:
		break;
	}
}

void FTraffic::Measure(FVoyage& Ship) const
{
	FTalk& T = Ship.Talk;
	T.Away = FMath::RoundToInt(FVector::Dist(Ship.Flight.Position, Ports[Ship.Port].At) / 1000);
	T.Facts = {Ship.Containers(), Ship.Goods.Num(), INDEX_NONE, Hour};
	for (int32 G = 0; G < Catalogue->Goods.Num(); ++G)
	{
		int32 N = 0;
		for (int32 Good : Ship.Goods)
			N += Good == G;
		if (N * 2 > T.Facts.Count)
			T.Facts.Good = G;
	}
	// the station repeats the number that it was told, while the ship burns water
	if (T.Call == ECall::DriveOff || T.Call == ECall::AskLeave)
		T.Tons = FTalkBook::Rounded(Ship.Body.Mass);
}

void FTraffic::Speak(FVoyage& Ship) const
{
	const FTalkBook& Book = FTalkBook::Get();
	FTalk& T = Ship.Talk;
	const FString Who = Speaker(Ship);
	const TArray<FTalkBook::FLine>& Says = Book.Calls[int32(T.Call)].Says;
	auto Fill = [&](const FTalkBook::FLine& Line) { TArray<FString> All; for (const FString& P : Line.Parts) All.Add(Filled(Ship, P)); return All; };
	auto Find = [&](const TArray<FString>& Parts) { TArray<const FPiece*> All; for (const FString& P : Parts) All.Add(Book.Find(Who, P)); return All; };
	TArray<bool> True, Voiced;
	for (const FTalkBook::FLine& Line : Says)
	{
		True.Add(T.Facts.Fit(Line.When));
		Voiced.Add(True.Last() && !Find(Fill(Line)).Contains(nullptr));
	}
	T.Choose(True, Voiced);
	if (!Says.IsValidIndex(T.Words))
		return;
	TArray<FString> Parts = Fill(Says[T.Words]);
	const FString* Person = Book.People.Find(Who);
	const bool bLooks = T.Call == ECall::AskDock || T.Call == ECall::GiveDock || T.Call == ECall::DriveOff || T.Call == ECall::AskLeave;
	const bool bNervous = T.Call == ECall::AskDock || T.Call == ECall::CallLane || T.Call == ECall::AskLeave || T.Call == ECall::AskDrive;
	if ((bLooks || bNervous) && T.Hesitates(Person ? Book.Often.FindRef(*Person) : 0.15))
	{
		// before the number, and before the words that lead to it: "Ehm, let me see. Our mass is"
		int32 At = bLooks ? Says[T.Words].Parts.IndexOfByPredicate([](const FString& P) { return P.Contains(TEXT("{mass}")) || P.Contains(TEXT("{count}")) || P.Contains(TEXT("{dock}")); }) : 0;
		if (At > 0 && FChar::IsAlpha(Parts[At - 1][Parts[At - 1].Len() - 1]))
			--At;
		const bool bLook = At > 0 && !(bNervous && T.Chance.FRand() < 0.5f);
		const TArray<FString>& Of = bLook ? Book.Looking : Book.Nervous;
		if (!Of.IsEmpty() && (bLook || bNervous))
			if (const FString& Uh = Of[T.Chance.RandHelper(Of.Num())]; !Voiced[T.Words] || Book.Find(Who, Uh))
				Parts.Insert(Uh, bLook ? At : 0);
	}
	T.Speak(Parts, Find(Parts), Book.Calls[int32(T.Call)].Who != ESpeaker::Ship);
}

int32 FTraffic::Channel(const FVoyage& Ship) const
{
	return Ports[Ship.Port].Channels + Ship.Berth + 1;
}

FString FTraffic::Words(const FVoyage& Ship) const
{
	return FTalkBook::Join(Ship.Talk.Parts);
}

FString FTraffic::Filled(const FVoyage& Ship, const FString& Part) const
{
	const FTalk& T = Ship.Talk;
	auto Spell = [](int32 N) { return FTalkBook::Spell(N); };
	FString All = Part.Replace(TEXT("{station}"), *Ports[Ship.Port].Name).Replace(TEXT("{me}"), *Ship.Name).Replace(TEXT("{ship}"), *Ship.Name).Replace(TEXT("{short}"), *Ship.Called)
		.Replace(TEXT("{dock}"), *Spell(Ship.Berth + 1)).Replace(TEXT("{channel}"), *Spell(Channel(Ship))).Replace(TEXT("{distance}"), *Spell(T.Away)).Replace(TEXT("{mass}"), *Spell(T.Tons))
		.Replace(TEXT("{count}"), *Spell(T.Facts.Count)).Replace(TEXT("{good}"), Catalogue->Goods.IsValidIndex(T.Facts.Good) ? *Catalogue->Goods[T.Facts.Good].Name.ToLower() : TEXT("nothing"));
	return T.Facts.Count == 1 ? All.Replace(TEXT("one containers"), TEXT("one container")) : All;
}

FString FTraffic::Speaker(const FVoyage& Ship) const
{
	switch (FTalkBook::Get().Calls[int32(Ship.Talk.Call)].Who)
	{
	case ESpeaker::Ship: return Ship.Name;
	case ESpeaker::Control: return Ports[Ship.Port].Name + TEXT(" Control");
	default: return FString::Printf(TEXT("%s, lane %s"), *Ports[Ship.Port].Name, *FTalkBook::Spell(Ship.Berth + 1));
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
		for (const FTug& T : Tugs)
			if (T.bOrder && &Ships[T.Ship] == &Ship)
				(T.bToShip ? bIn : bOut) = true;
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
