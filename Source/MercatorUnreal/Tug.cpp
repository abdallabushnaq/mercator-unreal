#include "Tug.h"

#include "Assembly.h"

const TStaticArray<FJet, 16>& FTug::Jets()
{
	static const TStaticArray<FJet, 16> All = []
	{
		TStaticArray<FJet, 16> J;
		for (int32 K = 0; K < 4; ++K)
		{
			const double X = K & 1 ? -1 : 1, Y = K & 2 ? -1 : 1;
			const FVector At(X * Corner, Y * Corner, High);
			J[K * 4] = {At + FVector(X * 0.55, 0, 0), FVector(X, 0, 0), Bell, Force, false};
			J[K * 4 + 1] = {At + FVector(0, Y * 0.55, 0), FVector(0, Y, 0), Bell, Force, false};
			J[K * 4 + 2] = {At + FVector(0, 0, 0.55), FVector(0, 0, 1), Bell, Force, false};
			J[K * 4 + 3] = {At - FVector(0, 0, 0.55), FVector(0, 0, -1), Bell, Force, false};
		}
		return J;
	}();
	return All;
}

FTugBody FTugBody::Make(double Gas, double Load)
{
	FTugBody B;
	const double Own = FTug::Dry + Gas;
	B.Mass = Own + Load;
	const double Tug = 0.9, Box = -FTug::Half;
	B.Centre = FVector(0, 0, (Own * Tug + Load * Box) / B.Mass);
	const double Apart = Own * FMath::Square(Tug - B.Centre.Z) + Load * FMath::Square(Box - B.Centre.Z);
	const double Wide = 6.0, Cube = Load * FMath::Square(2 * FTug::Half) / 6;
	const double Across = Own * (Wide * Wide + 1.5 * 1.5) / 12 + Cube + Apart;
	B.Inertia = FVector(Across, Across, Own * Wide * Wide / 6 + Cube);
	return B;
}

TStaticArray<double, 16> FTugBody::Mix(const FVector& Force, const FVector& Torque) const
{
	TStaticArray<double, 16> P(InPlace, 0.0);
	const double A = FTug::Corner, Lever = FTug::High - Centre.Z;
	// a push aside is above the centre of mass and would tilt everything, the jets up and down hold against it
	const double TiltX = Torque.X + Lever * Force.Y, TiltY = Torque.Y - Lever * Force.X;
	for (int32 K = 0; K < 4; ++K)
	{
		const double X = K & 1 ? -1 : 1, Y = K & 2 ? -1 : 1;
		P[K * 4] = FMath::Max(0.0, -X * Force.X) / 2 + FMath::Max(0.0, X * Y * Torque.Z) / (4 * A);
		P[K * 4 + 1] = FMath::Max(0.0, -Y * Force.Y) / 2 + FMath::Max(0.0, -X * Y * Torque.Z) / (4 * A);
		const double Up = Force.Z / 4 + (Y * TiltX - X * TiltY) / (4 * A);
		P[K * 4 + 2] = FMath::Max(0.0, -Up);
		P[K * 4 + 3] = FMath::Max(0.0, Up);
	}
	double Most = FTug::Force;
	for (double V : P)
		Most = FMath::Max(Most, V);
	for (double& V : P)
		V /= Most;
	return P;
}

void FTugBody::Sum(const TStaticArray<double, 16>& Power, FVector& Force, FVector& Torque) const
{
	Force = Torque = FVector::ZeroVector;
	for (int32 I = 0; I < 16; ++I)
	{
		const FJet& J = FTug::Jets()[I];
		const FVector Push = -J.Out * J.Force * Power[I];
		Force += Push;
		Torque += FVector::CrossProduct(J.At - Centre, Push);
	}
}

void FTugLeg::Plan(double Most)
{
	const double Free = Length - Drift - Glide, V0 = Drift > 0 ? FTug::Kick : 0, V1 = Glide > 0 ? FTug::Kick : 0;
	// so fast that it can still brake
	Fast = FMath::Min(Most, FMath::Sqrt(FMath::Max(0.0, Hard * Free + (V0 * V0 + V1 * V1) / 2)));
	T[0] = Drift / FTug::Kick;
	T[1] = (Fast - V0) / Hard;
	T[3] = (Fast - V1) / Hard;
	T[2] = FMath::Max(0.0, Free - (Fast * Fast - V0 * V0) / (2 * Hard) - (Fast * Fast - V1 * V1) / (2 * Hard)) / Fast;
	T[4] = Glide / FTug::Kick;
}

FVector FTugLeg::At(double Time) const
{
	double Left = Time - Begins, S = 0, V = Drift > 0 ? FTug::Kick : 0;
	if (Left < 0)
		return FVector::ZeroVector;
	const double Push[5] = {0, Hard, 0, -Hard, 0};
	for (int32 I = 0; I < 5; ++I)
	{
		const double D = FMath::Min(Left, T[I]);
		S += V * D + Push[I] * D * D / 2;
		V += Push[I] * D;
		if ((Left -= T[I]) < 0)
			return FVector(S, V, Push[I]);
	}
	return FVector(Length, 0, 0);
}

FTugWay FTugWay::Plan(const FTugSpot& From, const FTugSpot& To, TConstArrayView<FVector> Corners, double Gas, bool bLoaded)
{
	FTugWay W;
	W.From = From;
	W.To = To;
	W.bLoaded = bLoaded;
	W.Body = FTugBody::Make(Gas, bLoaded ? FAssembly::CargoTons : 0.0);
	// the way of the centre of mass, because that is what the jets move; it turns with the container
	const FVector A = From.At + From.Out * W.Body.Centre.Z, B = To.At + To.Out * W.Body.Centre.Z;
	TArray<FVector> Points = {A};
	Points.Append(Corners);
	Points.Add(B);
	const double Quiet = bLoaded ? FTug::Quiet : FTug::QuietAlone, Most = bLoaded ? FTug::Fast : FTug::FastAlone;
	for (int32 I = 1; I < Points.Num(); ++I)
	{
		FTugLeg L;
		const FVector Way = Points[I] - Points[I - 1];
		L.Length = Way.Size();
		if (L.Length < 0.01)
			continue;
		L.Way = Way / L.Length;
		L.Hard = bLoaded ? FTug::Hard : FTug::HardAlone;
		L.Drift = I == 1 ? Quiet : 0;
		L.Glide = I == Points.Num() - 1 ? Quiet : 0;
		L.Plan(Most);
		// a leg begins while the one before it brakes, so the way is a curve and the tug never stops
		if (!W.Legs.IsEmpty())
		{
			const FTugLeg& Last = W.Legs.Last();
			L.Begins = Last.Begins + Last.Seconds() - FMath::Min(Last.T[3], L.T[1]);
		}
		W.Legs.Add(L);
		W.Seconds = L.Begins + L.Seconds();
	}
	const FQuat Start = From.Turn();
	const FVector New = Start.UnrotateVector(To.Out);
	W.Angle = FMath::Atan2(-New.Y, New.Z);
	// It turns when it is out of the row. Beside a ship or a pier are wings in the next rows, there it first has to be half of the way up or down.
	auto Side = [](const FTugSpot& S) { return FMath::Abs(S.Out.Z) < 0.5; };
	const int32 N = W.Legs.Num();
	W.TurnBegins = Side(From) && N > 2 ? W.Legs[1].Begins + W.Legs[1].T[1] : W.Legs[0].T[0];
	const double Last = Side(To) && N > 2 ? W.Legs[N - 2].Begins + W.Legs[N - 2].T[1] + W.Legs[N - 2].T[2] : W.Seconds - W.Legs.Last().T[4] - 3;
	W.TurnTakes = FMath::Max(1.0, FMath::Min(Last - W.TurnBegins, FMath::Sqrt(4 * FMath::Abs(W.Angle) / (bLoaded ? 0.05 : 0.15))));
	return W;
}

FTugWay::FWish FTugWay::Wish(double Time) const
{
	FWish W;
	W.At = From.At + From.Out * Body.Centre.Z;
	W.Speed = W.Push = FVector::ZeroVector;
	for (const FTugLeg& L : Legs)
	{
		const FVector S = L.At(Time);
		W.At += L.Way * S.X;
		W.Speed += L.Way * S.Y;
		W.Push += L.Way * S.Z;
	}
	// half of the time it turns faster and faster, then slower and slower
	const double T = FMath::Clamp((Time - TurnBegins) / TurnTakes, 0.0, 1.0);
	const double Part = T < 0.5 ? 2 * T * T : 1 - 2 * (1 - T) * (1 - T);
	if (T > 0 && T < 1)
	{
		W.Spin = Angle * (T < 0.5 ? 4 * T : 4 * (1 - T)) / TurnTakes;
		W.Twist = Angle * (T < 0.5 ? 4 : -4) / (TurnTakes * TurnTakes);
	}
	W.Turn = From.Turn() * FQuat(FVector::ForwardVector, Angle * Part);
	W.bQuiet = Time < Legs[0].T[0] || Time > Seconds - Legs.Last().T[4];
	return W;
}

double FTugWay::Needs() const
{
	double Change = 0;
	for (const FTugLeg& L : Legs)
		Change += L.Hard * (L.T[1] + L.T[3]);
	return Body.Mass * Change / FTug::Exhaust * 2;  // the other half holds it straight and turns it
}

FTug::FPose FTug::Pose(double Later) const
{
	if (!Flies())
		return Sits(Spot, false);  // a container that it has not lifted belongs to its row
	const FTugWay::FWish W = Way.Wish(FMath::Min(Time + Later, Way.Seconds));
	return {W.At - W.Turn.RotateVector(Way.Body.Centre), W.Turn.GetAxisZ(), Way.bLoaded};
}

bool FTug::TooNear(const FPose& A, const FPose& B, double Free)
{
	if (FMath::Abs(A.At.Y - B.At.Y) > 8.2 + Free || FVector::DistSquared(A.At, B.At) > 400)
		return false;
	// seen along the row a tug is a flat box and its container a square one
	struct FBox2 { FVector2D Middle, Half; double Long; };
	auto Boxes = [](const FPose& P, FBox2 (&Two)[2])
	{
		const FVector2D At(P.At.X, P.At.Z), Out(P.Out.X, P.Out.Z);
		Two[0] = {At + Out * 0.95, FVector2D(4.1, 0.95), 4.1};
		Two[1] = {At - Out * Half, FVector2D(Half, Half), Half};
		return P.bLoaded ? 2 : 1;
	};
	FBox2 Of[2][2];
	const int32 Many[2] = {Boxes(A, Of[0]), Boxes(B, Of[1])};
	const FVector2D Up[2] = {FVector2D(A.Out.X, A.Out.Z), FVector2D(B.Out.X, B.Out.Z)};
	for (int32 I = 0; I < Many[0]; ++I)
		for (int32 K = 0; K < Many[1]; ++K)
		{
			const FBox2 &L = Of[0][I], &R = Of[1][K];
			bool bApart = FMath::Abs(A.At.Y - B.At.Y) > L.Long + R.Long + Free;
			for (int32 N = 0; N < 4 && !bApart; ++N)
			{
				// two boxes are apart if there is a gap along one of their four sides
				const FVector2D Axis = N % 2 ? FVector2D(Up[N / 2].Y, -Up[N / 2].X) : Up[N / 2];
				auto Reach = [&](const FBox2& Box, const FVector2D& Its) { return Box.Half.Y * FMath::Abs(Axis | Its) + Box.Half.X * FMath::Abs(Axis | FVector2D(Its.Y, -Its.X)); };
				bApart = FMath::Abs((L.Middle - R.Middle) | Axis) > Reach(L, Up[0]) + Reach(R, Up[1]) + Free;
			}
			if (!bApart)
				return true;
		}
	return false;
}

void FTug::Start(const FTugWay& NewWay)
{
	Way = NewWay;
	Time = 0;
	Does = EDoes::Flies;
	bHome = false;
	Turn = Way.From.Turn();
	Position = Way.From.At + Turn.RotateVector(Way.Body.Centre);
	Spin = FVector::ZeroVector;
	Velocity = Way.From.Out * Kick;  // the clamp pushes it off
	Spot = Way.To;
	bOut = false;
}

bool FTug::Step(double Seconds)
{
	Time += Seconds;
	// the push of the whole step, because braking may end in the middle of it
	const FTugWay::FWish W = Way.Wish(Time), Before = Way.Wish(Time - Seconds);
	// the weight changes with the gas, the plan has the weight of the start
	FTugBody& Body = Way.Body;
	for (double& P : Power)
		P = 0;
	if (!(W.bQuiet && Before.bQuiet) && Gas > 0)
	{
		const FVector Push = (W.Speed - Before.Speed) / Seconds + (W.At - Position) * 1.6 + (W.Speed - Velocity) * 2.5;
		FQuat Off = Turn.Inverse() * W.Turn;
		Off.EnforceShortestArcWith(FQuat::Identity);
		const FVector Twist = FVector((W.Spin - Before.Spin) / Seconds, 0, 0) + Off.ToRotationVector() * 0.5 + (FVector(W.Spin, 0, 0) - Spin) * 1.4;
		Power = Body.Mix(Turn.UnrotateVector(Push * Body.Mass), Twist * Body.Inertia);
		for (double& P : Power)
			P = P < 0.004 ? 0 : P;  // a valve does not open for less
	}
	// from here on only what the jets really do
	FVector Thrust, Torque;
	Body.Sum(Power, Thrust, Torque);
	double Burned = 0;
	for (double P : Power)
		Burned += P * FTug::Force / Exhaust * Seconds;
	Gas = FMath::Max(0.0, Gas - Burned);
	const FVector Push = Turn.RotateVector(Thrust) / Body.Mass;
	Position += Velocity * Seconds + Push * Seconds * Seconds / 2;
	Velocity += Push * Seconds;
	const FVector Twist = (Torque - FVector::CrossProduct(Spin, Spin * Body.Inertia)) / Body.Inertia;
	const FVector Turned = Spin * Seconds + Twist * Seconds * Seconds / 2;
	Turn = (Turn * FQuat::MakeFromRotationVector(Turned)).GetNormalized();
	Spin += Twist * Seconds;
	if (Time < Way.Seconds)
		return false;
	// the clamp guides it the last bit and takes its speed
	Missed = FVector::Dist(Lid(), Way.To.At);
	Tilted = Turn.AngularDistance(Way.To.Turn());
	Touched = Velocity.Size();
	Does = EDoes::Rests;
	for (double& P : Power)
		P = 0;
	Velocity = Spin = FVector::ZeroVector;
	Wait = Lock;
	return true;
}
