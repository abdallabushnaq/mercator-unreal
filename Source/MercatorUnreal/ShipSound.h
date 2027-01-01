#pragma once

#include "Traffic.h"

/**
 * What the crew of a ship hears, without anything of the engine. Outside there is no air, so a sound only comes through the metal:
 * what is near is loud and clear, what is far away is a dull rumble. Lengths in metres, loudness 0 to 1.
 */
struct FShipSound
{
	/** So many metres of metal leave half of a sound, and so many take its high notes away. */
	static constexpr double Half = 30.0, Dull = 45.0;
	/** A valve that clicks, a hull that creaks: not more often than this, in seconds. */
	static constexpr double ClickPause = 0.09, CreakPause = 8;
	/** The hull groans whenever the g has shifted by so much since the last time, in m/s2, and with its full voice when it has shifted by Full. */
	static constexpr double Strain = 0.07, Full = 0.35;

	/** What bends the hull, in m/s2: pushed along, pushed to the side, and how much more or less both ends feel in a curve. Half: metres from the centre to an end. */
	static FVector Load(const FFlight& Flight, double SpinBefore, double HalfShip, double Seconds)
	{
		const FVector Felt = Flight.Back(Flight.Acceleration);
		return FVector(Felt.X + FMath::Square(Flight.Spin) * HalfShip, Felt.Y, (Flight.Spin - SpinBefore) / FMath::Max(Seconds, 1e-6) * HalfShip);
	}

	static double Carry(double Metres) { return 1 / (1 + Metres / Half); }
	/** A blow on the frame goes much farther through the metal than the hiss of gas. */
	static double CarryBlow(double Metres) { return Carry(Metres / 4); }
	/** For the game and not for physics: how loud it is for a camera so far away. Full up to 200 m, silent where the map begins. */
	static double Zoomed(double Metres, double Map)
	{
		const double Part = FMath::Clamp(FMath::Loge(FMath::Max(Metres, 1.0) / 200) / FMath::Loge(Map / 200), 0.0, 1.0);
		return FMath::Square(1 - Part);
	}
	/** From an eye to the nearest place of a ship, in every direction: it gets quieter when the camera moves away and not only when it zooms out. Length: of the ship, all in metres. */
	static double Away(const FVector& Eye, const FFlight& Flight, const FShipBody& Body, double Length)
	{
		const FVector Nose = Flight.Nose(Body);
		return FMath::PointDistToSegment(Eye, Nose, Nose - Flight.Turned(FVector(Length, 0, 0)));
	}
	static double Clear(double Metres) { return FMath::Exp(-Metres / Dull); }

	/** What goes on all the time: reactors, main drive, and the gas in the thrusters. */
	double Reactor = 0, Drive = 0, Hiss = 0;
	/** How clear the hiss is: 1 is right beside the crew. */
	double Bright = 0;
	/** How strong these were in the last step, 0 when they did not happen. */
	double Click = 0, Creak = 0, Bang = 0;

	/** Every kind of blow has a recording of its own: a tug sits down or lets go, a container leaves or arrives, the claws of the arm, a latch of the port. */
	enum EBlow { Tug, Box, Claws, Latch, Kinds };
	double Blows[Kinds] = {};
	double Loudest() const { return FMath::Max3(Blows[Tug], Blows[Box], FMath::Max(Blows[Claws], Blows[Latch])); }
	/** Of the gas one hears the far, dull thrusters too little beside the vents: this lifts them. And the vents give way to what is important. */
	double Lifted() const { return FMath::Min(1.0, Hiss * FMath::Lerp(2.5, 1.0, Bright)); }
	double Vents() const { return 1 - 0.75 * FMath::Min(1.0, 2 * Drive + Hiss); }

	/** What the dock does with the ship: claws of the arm and latches of the port. Call it after Watch. */
	void Dock(const FVoyage& V, const FVector& Crew, double Seconds)
	{
		// the nose of a ship is the zero of its coordinates, and there the port holds it
		const double Arm = CarryBlow(FVector::Dist(V.Grip, Crew)), Port = CarryBlow(Crew.Size());
		if (bDocks && V.Stage != Was)
			switch (V.Stage)
			{
			case EStage::Pushing:  // the claws have closed, then the port lets go, one latch after the other
				Later(0, 0.8 * Arm, Claws);
				for (int32 I = 0; I < 3; ++I)
					Later(0.5 + I * 0.75, 0.5 * Port, Latch);
				break;
			case EStage::Letting:  // the claws open
				Later(0, 0.55 * Arm, Claws);
				break;
			case EStage::Pulling:  // the claws close around a ship that still moves
				Later(0, 0.9 * Arm, Claws);
				break;
			case EStage::Trading:  // the ship is there: the latches lock
				Later(0, Port, Latch);
				Later(0.8, 0.5 * Port, Latch);
				Later(1.6, 0.6 * Port, Latch);
				break;
			default:
				break;
			}
		bDocks = true;
		Was = V.Stage;
		for (int32 I = Soon.Num() - 1; I >= 0; --I)
			if ((Soon[I].Wait -= Seconds) <= 0)
			{
				Offer(Soon[I].Loud, Soon[I].Kind);
				Soon.RemoveAt(I);
			}
	}

	/** What the tugs do at this ship since the last step. Away: how far a place for a container is from the crew. */
	void Watch(TConstArrayView<FTug> Tugs, int32 Ship, TFunctionRef<double(int32 Hold)> Away)
	{
		for (double& B : Blows)
			B = 0;
		const bool bNew = Sat.Num() != Tugs.Num();
		Sat.SetNum(Tugs.Num());
		for (int32 I = 0; I < Tugs.Num(); ++I)
		{
			const FTug& T = Tugs[I];
			const bool bSits = !T.Flies() && !T.bHome && T.Ship == Ship && (T.bOrder ? !T.bToShip : T.bOnShip);
			FSat Now{bSits ? T.Hold : INDEX_NONE, T.Good != INDEX_NONE};
			const FSat Old = Sat[I];
			Sat[I] = Now;
			if (bNew || (Now.Hold == INDEX_NONE) == (Old.Hold == INDEX_NONE))
				continue;
			const bool bComes = Now.Hold != INDEX_NONE, bHeavy = bComes ? Old.bLoaded : Now.bLoaded;
			const double Loud = (bHeavy ? bComes ? 1.0 : 0.75 : bComes ? 0.5 : 0.3) * CarryBlow(Away(bComes ? Now.Hold : Old.Hold));
			Offer(Loud, bHeavy ? Box : Tug);
			// its hooks lock a moment later, or the latches of the place
			if (bComes)
				Later(bHeavy ? 0.6 : FTug::Lock * 0.8, Loud * (bHeavy ? 0.4 : 0.7), Tug);
		}
	}

	/** Another ship: nothing that was before counts. */
	void Forget() { *this = FShipSound(); }

	/** Something hits the ship and changes its speed by so many m/s. It is heard in the next step. */
	void Hit(double Speed) { Blow = FMath::Clamp(0.4 + Speed / 5, 0.0, 1.0); }

	/** Crew: where they sit, in the coordinates of the ship. Power: how strong every jet burns. Bends: see Load. */
	void Listen(const FShipBody& Body, TConstArrayView<double> Power, double Reactors, const FVector& Crew, double Seconds, const FVector& Bends = FVector::ZeroVector)
	{
		Click = Creak = Bang = 0;
		Reactor = Reactors;
		SinceClick += Seconds;
		SinceCreak += Seconds;
		const bool bNew = Open.Num() != Body.Jets.Num();
		if (bNew)
			Open.Init(false, Body.Jets.Num());
		double Gas = 0, Tone = 0, Main = 0, MainForce = 0, Opened = 0;
		for (int32 I = 0; I < Body.Jets.Num(); ++I)
		{
			const FJet& J = Body.Jets[I];
			const double P = Power.IsValidIndex(I) ? Power[I] : 0, Away = FVector::Dist(J.At, Crew);
			if (J.bMain)
			{
				Main += P * J.Force * Carry(Away);
				MainForce += J.Force;
				continue;
			}
			const double Loud = P * J.Force / FShipBody::ThrusterForce * Carry(Away);
			Gas += Loud;
			Tone += Loud * Clear(Away);
			// a valve that flutters a little is not heard again and again
			if (!Open[I] && P > 0.15)
			{
				Open[I] = true;
				Opened = FMath::Max(Opened, Carry(Away));
			}
			else if (Open[I] && P < 0.05)
				Open[I] = false;
		}
		Hiss = 1 - FMath::Exp(-Gas);
		if (Gas > 1e-6)
			Bright = Tone / Gas;
		// even the far end of the ship shakes the whole hull when all engines burn
		Drive = MainForce > 0 ? FMath::Sqrt(Main / MainForce) : 0;
		if (!bNew)
		{
			if (Opened > 0 && SinceClick >= ClickPause)
			{
				Click = Opened;
				SinceClick = 0;
			}
			// thrusters flutter, a hull is too heavy to follow that
			Bent += (Bends - Bent) * FMath::Min(1.0, Seconds / 0.5);
			const double Shift = FVector::Dist(Bent, Settled);
			if ((Shift >= Strain || Struck > 0) && SinceCreak >= CreakPause)
			{
				Creak = FMath::Max(Struck, 0.35 + 0.65 * FMath::Sqrt(FMath::Min(1.0, Shift / Full)));
				Settled = Bent;
				SinceCreak = Struck = 0;
			}
		}
		else
			Bent = Settled = Bends;
		if (Blow > 0)
		{
			Bang = Blow;
			Struck = 0.4 + 0.4 * Blow;  // and the hull groans after it
			SinceCreak = CreakPause - 0.7;
			Blow = 0;
		}
	}

private:
	/** Of two equal blows in the same moment one hears the stronger one. */
	void Offer(double Loud, EBlow Kind) { Blows[Kind] = FMath::Max(Blows[Kind], Loud); }
	struct FBlow { double Wait, Loud; EBlow Kind; };
	TArray<FBlow> Soon;
	void Later(double Wait, double Loud, EBlow Kind) { Soon.Add({Wait, Loud, Kind}); }
	bool bDocks = false;
	EStage Was = EStage::Trading;
	TArray<bool> Open;
	/** What bends the hull now, without the flutter, and when it groaned last. */
	FVector Bent = FVector::ZeroVector, Settled = FVector::ZeroVector;
	/** On which place of the ship every tug sat, and whether it carried something. */
	struct FSat { int32 Hold = INDEX_NONE; bool bLoaded = false; };
	TArray<FSat> Sat;
	double SinceClick = 1, SinceCreak = CreakPause, Struck = 0, Blow = 0;
};
