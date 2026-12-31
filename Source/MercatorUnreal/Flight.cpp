#include "Flight.h"

namespace
{
	/** Tilting is a torque in kNm and the rest a push in kN: one kNm counts like this many kN. */
	constexpr double Lever = 1.0 / 30.0;
	using FRow = TStaticArray<double, 6>;

	FRow Effect(const FVector& Force, const FVector& Torque)
	{
		FRow R;
		for (int32 K = 0; K < 3; ++K)
		{
			R[K] = Force[K];
			R[K + 3] = Torque[K] * Lever;
		}
		return R;
	}

	FVector JetTorque(const FShipBody& Body, const FJet& J) { return FVector::CrossProduct(J.At - Body.Centre, -J.Out * J.Force); }
}

FShipBody FShipBody::Make(const FCatalogue& Catalogue, const FAssembly& Ship, TConstArrayView<int32> Holds, TConstArrayView<int32> Goods, double Water)
{
	FShipBody B;
	const int32 Tank = Catalogue.Find(TEXT("water_tank")), Block = Catalogue.Find(TEXT("thruster_block")), Engine = Catalogue.Find(TEXT("drive_engine"));
	const int32 Tanks = FMath::Max(1, Ship.Count(Catalogue, TEXT("water_tank")));
	const TArray<FAssembly::FStand> Stands = Ship.Stands(Catalogue);
	struct FLump { FVector At, Size; double Mass; };
	TArray<FLump> Lumps;
	for (int32 I = 0; I < Ship.Parts.Num(); ++I)
	{
		const FPart& P = Ship.Parts[I];
		const FTransform At = Ship.Place(P);
		const FVector Middle = At.GetLocation() * MercatorGrid::Metres;
		double M = Catalogue.Types[P.Type].Mass + P.Ballast;
		if (const int32 Hold = Holds.Find(I); Hold != INDEX_NONE)
			M = Goods[Hold] == INDEX_NONE ? 0.0 : FAssembly::CargoTons;
		if (P.Type == Tank)
			M += Water / Tanks;
		if (M > 0)
			Lumps.Add({Middle, FVector(P.Size) * MercatorGrid::Metres, M});
		if (P.Type == Block)
			B.Jets.Append(Bells(Ship, P, Stands[I]));
		if (P.Type == Engine)
			B.Jets.Add({Middle - FVector(P.Size.X * MercatorGrid::Metres / 2, 0, 0), FVector(-1, 0, 0), 2.45, 40.0, true});
	}
	B.Mass = 0;
	for (const FLump& L : Lumps)
	{
		B.Mass += L.Mass;
		B.Centre += L.At * L.Mass;
	}
	B.Centre /= B.Mass;
	B.Inertia = 0;
	for (const FLump& L : Lumps)
		B.Inertia += L.Mass * ((L.At - B.Centre).SizeSquared2D() + (L.Size.X * L.Size.X + L.Size.Y * L.Size.Y) / 12);
	B.Measure();
	return B;
}

TArray<FJet> FShipBody::Bells(const FAssembly& Of, const FPart& P, const FAssembly::FStand& Stand)
{
	const FTransform At = Of.Place(P, Stand);
	const FQuat Turn = At.GetRotation();
	TArray<FJet> Jets;
	for (const FVector& Out : {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0), FVector(0, 0, 1)})
		Jets.Add({At.GetLocation() * MercatorGrid::Metres + Turn.RotateVector(Out.Z > 0 ? FVector(0, 0, 2.4) : Out * 2.6 + FVector(0, 0, -0.35)), Turn.RotateVector(Out), 0.8, ThrusterForce, false});
	return Jets;
}

double FShipBody::MainForce() const
{
	double Sum = 0;
	for (const FJet& J : Jets)
		Sum += J.bMain ? J.Force : 0;
	return Sum;
}

void FShipBody::Measure()
{
	auto Possible = [&](const FVector& Force, double Torque)
	{
		FVector Got, Turned;
		Sum(Mix(Force, Torque), Got, Turned);
		return Got.Equals(Force, 5) && Turned.Equals(FVector(0, 0, Torque), 150);
	};
	auto Most = [&](double All, TFunctionRef<bool(double)> Can)
	{
		double Low = 0, High = All;
		for (int32 I = 0; I < 9; ++I)
			(Can((Low + High) / 2) ? Low : High) = (Low + High) / 2;
		return Low;
	};
	FVector All = FVector::ZeroVector;
	double Turns = 0;
	for (const FJet& J : Jets)
		if (!J.bMain)
		{
			All += J.Out.GetAbs() * J.Force;
			Turns += FMath::Abs(JetTorque(*this, J).Z);
		}
	for (int32 K = 0; K < 3; ++K)
	{
		FVector Along = FVector::ZeroVector;
		Along[K] = 1;
		MostPush[K] = Most(All[K], [&](double F) { return Possible(Along * F, 0) && Possible(Along * -F, 0); });
	}
	MostTwist = Most(Turns, [&](double T) { return Possible(FVector::ZeroVector, T) && Possible(FVector::ZeroVector, -T); });
}

TArray<double> FShipBody::Mix(const FVector& Force, double Torque) const
{
	TArray<double> Power;
	Power.SetNumZeroed(Jets.Num());
	TArray<FRow, TInlineAllocator<48>> Rows;
	for (const FJet& J : Jets)
		Rows.Add(Effect(-J.Out * J.Force, JetTorque(*this, J)));
	FRow Left = Effect(Force, FVector(0, 0, Torque));  // what is still missing
	// one jet after the other gives as much as helps most, until nothing changes; gas costs a little, so no two jets work against each other
	constexpr double Cost = 60.0;
	for (int32 Round = 0; Round < 60; ++Round)
	{
		double Changed = 0;
		for (int32 I = 0; I < Jets.Num(); ++I)
		{
			if (Jets[I].bMain)
				continue;
			double Gain = -Cost, Size = 0;
			for (int32 K = 0; K < 6; ++K)
			{
				Gain += Rows[I][K] * Left[K];
				Size += Rows[I][K] * Rows[I][K];
			}
			const double New = FMath::Clamp(Power[I] + Gain / Size, 0.0, 1.0), Step = New - Power[I];
			for (int32 K = 0; K < 6; ++K)
				Left[K] -= Rows[I][K] * Step;
			Power[I] = New;
			Changed = FMath::Max(Changed, FMath::Abs(Step));
		}
		if (Changed < 0.002)
			break;
	}
	// two jets on one line that point away from each other: only the difference does something
	for (int32 I = 0; I < Jets.Num(); ++I)
		for (int32 J = I + 1; J < Jets.Num(); ++J)
			if (Power[I] > 0 && Power[J] > 0 && Jets[I].Force == Jets[J].Force && (Jets[I].Out | Jets[J].Out) < -0.999 && FVector::CrossProduct(Jets[I].At - Jets[J].At, Jets[I].Out).IsNearlyZero(0.01))
			{
				const double Both = FMath::Min(Power[I], Power[J]);
				Power[I] -= Both;
				Power[J] -= Both;
			}
	return Power;
}

void FShipBody::Sum(TConstArrayView<double> Power, FVector& Force, FVector& Torque) const
{
	Force = Torque = FVector::ZeroVector;
	for (int32 I = 0; I < Jets.Num(); ++I)
	{
		Force -= Jets[I].Out * (Jets[I].Force * Power[I]);
		if (!Jets[I].bMain)
			Torque += JetTorque(*this, Jets[I]) * Power[I];
	}
}

FVector FFlight::Turned(const FVector& V) const
{
	const double C = FMath::Cos(Yaw), S = FMath::Sin(Yaw);
	return FVector(V.X * C - V.Y * S, V.X * S + V.Y * C, V.Z);
}

FVector FFlight::Back(const FVector& V) const
{
	const double C = FMath::Cos(Yaw), S = FMath::Sin(Yaw);
	return FVector(V.X * C + V.Y * S, V.Y * C - V.X * S, V.Z);
}

void FFlight::Step(const FShipBody& Body, TConstArrayView<double> Wanted, double Seconds, const FVector& Push, double Twist)
{
	Outside = Push;
	Power.SetNumZeroed(Body.Jets.Num());
	double Burned = 0;
	for (int32 I = 0; I < Power.Num(); ++I)
	{
		const double Fast = (Body.Jets[I].bMain ? 0.15 : 6.0) * Seconds;
		Power[I] = FMath::Clamp(Wanted.IsValidIndex(I) ? Wanted[I] : 0.0, Power[I] - Fast, Power[I] + Fast);
		if (Body.Jets[I].bMain)
			Burned += Body.Jets[I].Force * Power[I] / FShipBody::MainExhaust * Seconds;
	}
	Water = FMath::Max(0.0, Water - Burned);
	FVector Force, Torque;
	Body.Sum(Power, Force, Torque);
	Acceleration = (Turned(Force) + Push) / Body.Mass;
	Velocity += Acceleration * Seconds;
	Position += Velocity * Seconds;
	Spin += (Torque.Z + Twist) / Body.Inertia * Seconds;
	Yaw = FMath::UnwindRadians(Yaw + Spin * Seconds);
}

TArray<double> FAutopilot::Burn(const FShipBody& Body, const FFlight& Now, const FVector& WantedSpeed, double Yaw, double Main)
{
	// it does not correct every small mistake, that would only cost gas
	const FVector Missing = Now.Back(WantedSpeed - Now.Velocity), Most = Body.Push();
	FVector Force;
	for (int32 K = 0; K < 3; ++K)
		Force[K] = FMath::Abs(Missing[K]) < 0.012 ? 0.0 : FMath::Clamp(Missing[K] / 1.5 * Body.Mass, -Most[K], Most[K]);
	if (Main > 0)
		Force.X = 0;  // along the ship the main drive does everything
	const double Angle = FMath::FindDeltaAngleRadians(Now.Yaw, Yaw), Twist = Body.Twist() / Body.Inertia;
	const double WantedSpin = FMath::Sign(Angle) * FMath::Min3(Turning, FMath::Abs(Angle) / 5.0, FMath::Sqrt(2 * Careful * Twist * FMath::Abs(Angle)));
	const double MissingSpin = WantedSpin - Now.Spin;
	const double Torque = FMath::Abs(MissingSpin) < 0.0004 ? 0.0 : FMath::Clamp(MissingSpin / 1.5 * Body.Inertia, -Body.Twist(), Body.Twist());
	TArray<double> Power;
	if (Force.IsZero() && Torque == 0)
		Power.SetNumZeroed(Body.Jets.Num());
	else
		Power = Body.Mix(Force, Torque);
	for (int32 I = 0; I < Power.Num(); ++I)
		if (Body.Jets[I].bMain)
			Power[I] = Main;
		else if (Power[I] < 0.02)
			Power[I] = 0;
	return Power;
}

double FAutopilot::Can(const FShipBody& Body, const FFlight& Now, const FVector& Along)
{
	const FVector Way = Now.Back(Along.GetSafeNormal()).GetAbs(), Most = Body.Push() / Body.Mass;
	double Can = TNumericLimits<double>::Max();
	for (int32 K = 0; K < 3; ++K)
		if (Way[K] > 1e-3)
			Can = FMath::Min(Can, Most[K] / Way[K]);
	return Can;
}

FVector FAutopilot::Fit(const FShipBody& Body, const FFlight& Now, const FVector& First, const FVector& Then)
{
	// Burn wants to make every change in 1.5 seconds
	const FVector Most = Body.Push() / Body.Mass * 1.5, A = Now.Back(First), B = Now.Back(Then);
	double PartA = 1, PartB = 1;
	for (int32 K = 0; K < 3; ++K)
		if (FMath::Abs(A[K]) > Most[K])
			PartA = FMath::Min(PartA, Most[K] / FMath::Abs(A[K]));
	for (int32 K = 0; K < 3; ++K)
		if (FMath::Abs(B[K]) > 1e-6)
			PartB = FMath::Min(PartB, (Most[K] - A[K] * PartA * FMath::Sign(B[K])) / FMath::Abs(B[K]));
	return Now.Velocity + First * PartA + Then * FMath::Max(0.0, PartB);
}

TArray<double> FAutopilot::Keep(const FShipBody& Body, const FFlight& Now, const FVector& Velocity, double Yaw, double Main)
{
	return Burn(Body, Now, Velocity, Yaw, Main);
}

TArray<double> FAutopilot::Fly(const FShipBody& Body, const FFlight& Now, const FVector& To, double Yaw, double Fastest, double Main)
{
	const FVector Way = Now.Back(To - Now.Position), Most = Body.Push() / Body.Mass;
	FVector Speed;
	for (int32 K = 0; K < 3; ++K)
		Speed[K] = FMath::Sign(Way[K]) * FMath::Min3(Fastest, FMath::Abs(Way[K]) / 4.0, FMath::Sqrt(2 * Careful * Most[K] * FMath::Abs(Way[K])));
	return Burn(Body, Now, Now.Turned(Speed), Yaw, Main);
}
