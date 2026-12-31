#include "RingKeeper.h"
#include "Factory.h"

namespace
{
	FVector2D Along(const FAssembly& A, const FPart& P)
	{
		const FVector At = A.Place(P).GetLocation() * MercatorGrid::Metres;
		return FVector2D(At.Y, At.Z);
	}

	double PartTons(const FCatalogue& Catalogue, const FPart& P)
	{
		return P.bGone ? 0 : P.Good != INDEX_NONE ? FAssembly::CargoTons : Catalogue.Types[P.Type].Mass;
	}
}

FRingBalance FRingBalance::Make(const FCatalogue& Catalogue, const FAssembly& Station, int32 Frame)
{
	FRingBalance B;
	const int32 Water = Catalogue.Find(TEXT("water_tank")), Buffer = Catalogue.Find(TEXT("balance_tank"));
	for (int32 I = 0; I < Station.Parts.Num(); ++I)
	{
		const FPart& P = Station.Parts[I];
		if (P.Frame != Frame)
			continue;
		const FVector2D At = Along(Station, P);
		const double Tons = PartTons(Catalogue, P);
		B.Mass += Tons;
		B.Moment += At * Tons;
		if (P.Type == Water || P.Type == Buffer)
			B.Tanks.Add({I, At, P.Ballast});
	}
	return B;
}

FVector2D FRingBalance::Sum() const
{
	FVector2D S = Moment;
	for (const FRingTank& T : Tanks)
		S += T.At * T.Water;
	return S;
}

double FRingBalance::Total() const
{
	double S = Mass;
	for (const FRingTank& T : Tanks)
		S += T.Water;
	return S;
}

double FRingBalance::Pump(double Tons)
{
	double Moved = 0;
	for (int32 Tries = 0; Tries < 400 && Moved < Tons - 1e-9; ++Tries)
	{
		const FVector2D S = Sum();
		const double Wrong = S.Size();
		if (Wrong < 0.01)
			break;
		const FVector2D Way = S / Wrong;
		// from the heavy side to the light one, and of tanks at almost the same place from the fuller to the emptier
		int32 From = INDEX_NONE, To = INDEX_NONE;
		double Most = -1e9, Least = 1e9;
		for (int32 I = 0; I < Tanks.Num(); ++I)
		{
			const double Here = (Tanks[I].At | Way) + Tanks[I].Water * 0.3;
			if (Tanks[I].Water > 0.001 && Here > Most)
			{
				Most = Here;
				From = I;
			}
			if (Tanks[I].Water < FFactory::WaterInTank - 0.001 && Here < Least)
			{
				Least = Here;
				To = I;
			}
		}
		if (From == INDEX_NONE || To == INDEX_NONE || From == To)
			break;
		const FVector2D Off = Tanks[From].At - Tanks[To].At;
		// so much that this pair can do no more for the balance
		const double Best = (S | Off) / FMath::Max(1e-6, Off.SizeSquared());
		const double Take = FMath::Min3(FMath::Min(Best, 5.0), Tons - Moved, FMath::Min(Tanks[From].Water, FFactory::WaterInTank - Tanks[To].Water));
		if (Take <= 1e-6)
			break;
		Tanks[From].Water -= Take;
		Tanks[To].Water += Take;
		Moved += Take;
	}
	return Moved;
}

double FRingBalance::Use(double Tons)
{
	double Got = 0;
	while (Got < Tons - 1e-12)
	{
		const FVector2D S = Sum();
		const double Take = FMath::Min(1.0, Tons - Got);
		int32 Best = INDEX_NONE;
		double Least = 0;
		for (int32 I = 0; I < Tanks.Num(); ++I)
			if (Tanks[I].Water >= Take)
				// what is left beside the axis; if that is the same, the fullest
				if (const double Left = (S - Tanks[I].At * Take).Size() - Tanks[I].Water * 0.5; Best == INDEX_NONE || Left < Least)
				{
					Least = Left;
					Best = I;
				}
		if (Best == INDEX_NONE)
			break;
		Tanks[Best].Water -= Take;
		Got += Take;
	}
	return Got;
}

FRingKeeper FRingKeeper::Make(const FCatalogue& Catalogue, const FAssembly& Station, int32 Frame, double InPeople)
{
	FRingKeeper K;
	K.Balance = FRingBalance::Make(Catalogue, Station, Frame);
	K.Normal = Station.Frames[Frame].TurnsPerMinute * UE_DOUBLE_TWO_PI / 60;
	K.People = InPeople;
	K.Inertia = 0;
	const int32 Block = Catalogue.Find(TEXT("thruster_block")), Bottles = Catalogue.Find(TEXT("gas_bottles"));
	const TArray<FAssembly::FStand> Stands = Station.Stands(Catalogue);
	for (int32 I = 0; I < Station.Parts.Num(); ++I)
	{
		const FPart& P = Station.Parts[I];
		if (P.Frame != Frame)
			continue;
		K.Inertia += (PartTons(Catalogue, P) + P.Ballast) * Along(Station, P).SizeSquared();
		if (P.Type == Bottles)
			K.FullGas += FFactory::GasInBottles;
		if (P.Type == Block)
			K.Jets.Append(FShipBody::Bells(Station, P, Stands[I]));
	}
	K.Gas = K.FullGas;
	K.Power.SetNumZeroed(K.Jets.Num());
	return K;
}

double FRingKeeper::Twist() const
{
	double Sum = 0;
	for (int32 I = 0; I < Jets.Num(); ++I)
		Sum += Power[I] * FVector::CrossProduct(Jets[I].At, -Jets[I].Out * Jets[I].Force).X;
	return Sum;
}

void FRingKeeper::Break()
{
	Leak = INDEX_NONE;
	for (int32 I = 0; I < Balance.Tanks.Num(); ++I)
		if (Balance.Tanks[I].Water > 1 && (Leak == INDEX_NONE || Balance.Tanks[I].Water > Balance.Tanks[Leak].Water))
			Leak = I;
}

void FRingKeeper::Step(double Seconds)
{
	Balance.Use(People * PerPerson * Seconds);
	if (Leak != INDEX_NONE)
	{
		double& Water = Balance.Tanks[Leak].Water;
		Water = FMath::Max(0.0, Water - LeakRate * Seconds);
		if (Water <= 0)
			Leak = INDEX_NONE;
	}
	const double Off = Balance.Offset().Size();
	bPumping = Off > (bPumping ? Good / 4 : Good);
	if (bPumping)
		Balance.Pump(PumpRate * Seconds);

	if ((State == ERing::Turning || State == ERing::Starting) && Off > Limit)
		State = ERing::Braking;
	else if ((State == ERing::Braking || State == ERing::Still) && Off < Good && Leak == INDEX_NONE)
		State = Speed < 1 ? ERing::Starting : ERing::Turning;

	for (double& P : Power)
		P = 0;
	if ((State != ERing::Braking && State != ERing::Starting) || Gas <= 0)
		return;
	const double Way = FMath::Sign(Normal) * (State == ERing::Starting ? 1 : -1);
	for (int32 I = 0; I < Jets.Num(); ++I)
		if (FVector::CrossProduct(Jets[I].At, -Jets[I].Out).X * Way > 0.7 * FVector2D(Jets[I].At.Y, Jets[I].At.Z).Size())
			Power[I] = 1;
	Speed += Twist() / Inertia * Seconds / Normal;
	if ((State == ERing::Braking && Speed <= 0) || (State == ERing::Starting && Speed >= 1))
	{
		Speed = State == ERing::Braking ? 0 : 1;
		State = State == ERing::Braking ? ERing::Still : ERing::Turning;
	}
}

FStationKeeper FStationKeeper::Make(const FCatalogue& Catalogue, const FAssembly& Station, double People)
{
	FStationKeeper K;
	for (int32 F = 1; F < Station.Frames.Num(); ++F)
		K.Rings.Add(FRingKeeper::Make(Catalogue, Station, F, People / (Station.Frames.Num() - 1)));
	K.Mass = Station.Mass(Catalogue, true);
	return K;
}

void FStationKeeper::Step(double Seconds, const FVector& Push, TConstArrayView<double> Angles)
{
	Drift += (FVector(0, 0, -Pull) + Push / Mass) * Seconds;
	const double Fast = Drift.Size();
	bCorrecting = Fast > (bCorrecting ? Slow / 10 : Slow);
	const FVector Way = Drift.GetSafeNormal();
	for (int32 R = 0; R < Rings.Num(); ++R)
	{
		FRingKeeper& K = Rings[R];
		K.Step(Seconds);
		if (bCorrecting && K.Gas > 0)
		{
			// the ring turns, so every bell burns only while it points to where the station drifts
			const FQuat Turn(FVector::ForwardVector, Angles.IsValidIndex(R) ? Angles[R] : 0.0);
			TArray<int32> Use;
			double Sum = 0;
			for (int32 I = 0; I < K.Jets.Num(); ++I)
				if (const double Good = Turn.RotateVector(K.Jets[I].Out) | Way; Good > 0.7 && K.Power[I] == 0)
				{
					Use.Add(I);
					Sum += K.Jets[I].Force * Good;
				}
			// not more than needed for the rest
			const double Strong = Sum > 0 ? FMath::Clamp(Fast * Mass / Rings.Num() / Sum / FMath::Max(Seconds, 1.0), 0.0, 1.0) : 0;
			for (const int32 I : Use)
			{
				K.Power[I] = Strong;
				Drift -= Turn.RotateVector(K.Jets[I].Out) * K.Jets[I].Force * Strong / Mass * Seconds;
			}
		}
		for (int32 I = 0; I < K.Jets.Num(); ++I)
			K.Gas = FMath::Max(0.0, K.Gas - K.Power[I] * K.Jets[I].Force / FRingKeeper::Exhaust * Seconds);
	}
}

FString FStationKeeper::Tell() const
{
	for (int32 R = 0; R < Rings.Num(); ++R)
	{
		const FRingKeeper& K = Rings[R];
		const FString Who = Rings.Num() > 1 ? FString::Printf(TEXT("Ring %d"), R + 1) : FString(TEXT("Ring"));
		const FString Off = FString::Printf(TEXT("%.2f m out of balance"), K.Balance.Offset().Size());
		if (K.Leak != INDEX_NONE && K.State != ERing::Braking)
			return FString::Printf(TEXT("%s: a tank leaks, %s, pumping"), *Who, *Off);
		if (K.State == ERing::Braking)
			return FString::Printf(TEXT("%s: %s, thrusters brake, speed %.0f %%"), *Who, *Off, K.Speed * 100);
		if (K.State == ERing::Still)
			return FString::Printf(TEXT("%s stands still, %s, pumping"), *Who, *Off);
		if (K.State == ERing::Starting)
			return FString::Printf(TEXT("%s is in balance, thrusters start it again, speed %.0f %%"), *Who, K.Speed * 100);
		if (K.bPumping)
			return FString::Printf(TEXT("%s: %s, pumping"), *Who, *Off);
	}
	if (bCorrecting)
		return FString::Printf(TEXT("Drifts with %.1f cm/s, thrusters stop it"), Drift.Size() * 100);
	return FString();
}
