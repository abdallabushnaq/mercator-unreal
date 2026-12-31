#include "Assembly.h"

using namespace MercatorGrid;

/**
 * The factory decides where a block is, the neighbours decide how it looks. A beam in a line is a light lattice, where lines meet it is a heavy knot;
 * a passage opens to where people can go; the walls and windows of rooms side by side grow together. In games this is called autotiling.
 * Only a few pieces are modelled, see the end of Tools/make_shapes.py, and every block is put together from them.
 */
namespace
{
	/** What is on one side of a block. */
	struct FSide
	{
		/** The part that has most of this side, INDEX_NONE if nothing is there. */
		int32 Part = INDEX_NONE;
		/** It has exactly this side, so lines, tubes and walls can go on. */
		bool bFits = false;
	};

	struct FNeighbours
	{
		const FAssembly& A;
		TArray<TMap<FIntVector, int32>> Grids;

		explicit FNeighbours(const FAssembly& InA) : A(InA)
		{
			Grids.SetNum(A.Frames.Num() * 2);
			for (int32 I = 0; I < A.Parts.Num(); ++I)
			{
				const FPart& P = A.Parts[I];
				for (int32 X = 0; X < P.Size.X; ++X)
					for (int32 Y = 0; Y < P.Size.Y; ++Y)
						for (int32 Z = 0; Z < P.Size.Z; ++Z)
							Grids[P.Frame * 2 + P.bInRing].Add(P.At + FIntVector(X, Y, Z), I);
			}
		}

		int32 At(const FPart& Seen, FIntVector Where) const
		{
			const int32 Around = A.Frames[Seen.Frame].Slots() * Cell;
			if (Seen.bInRing)
				Where.Y = (Where.Y + Around) % Around;
			const int32* Found = Grids[Seen.Frame * 2 + Seen.bInRing].Find(Where);
			return Found ? *Found : INDEX_NONE;
		}

		FSide Side(int32 I, int32 Axis, int32 Way) const
		{
			const FPart& P = A.Parts[I];
			const int32 U = (Axis + 1) % 3, V = (Axis + 2) % 3;
			TMap<int32, int32> Has;
			for (int32 K = 0; K < P.Size[U]; ++K)
				for (int32 L = 0; L < P.Size[V]; ++L)
				{
					FIntVector Where = P.At;
					Where[Axis] += Way > 0 ? P.Size[Axis] : -1;
					Where[U] += K;
					Where[V] += L;
					if (const int32 Found = At(P, Where); Found != INDEX_NONE)
						++Has.FindOrAdd(Found);
				}
			FSide Result;
			int32 Most = 0;
			for (const TPair<int32, int32>& H : Has)
				if (H.Value > Most)
				{
					Most = H.Value;
					Result.Part = H.Key;
				}
			if (Result.Part != INDEX_NONE)
			{
				const FPart& O = A.Parts[Result.Part];
				Result.bFits = O.At[U] == P.At[U] && O.At[V] == P.At[V] && O.Size[U] == P.Size[U] && O.Size[V] == P.Size[V];
			}
			return Result;
		}

		/** Whether something stands two blocks above a part of a ring: then it is below a village, not below a farm. */
		bool Covered(int32 I) const
		{
			const FPart& P = A.Parts[I];
			return At(P, P.At - FIntVector(0, 0, Cell + 1)) != INDEX_NONE;
		}

		/** The part one block further. */
		int32 Beyond(int32 I, int32 Axis, int32 Way) const
		{
			const FPart& P = A.Parts[I];
			FIntVector Where = P.At + P.Size / 2;
			Where[Axis] += Way * P.Size[Axis];
			return At(P, Where);
		}
	};
}

TArray<FAssembly::FPiece> FAssembly::Pieces(const FCatalogue& Catalogue) const
{
	const FNeighbours Near(*this);
	auto Look = [&](int32 I) -> const FString& { return Catalogue.Types[Parts[I].Type].Look; };
	auto Walk = [&](int32 I) { return I != INDEX_NONE && Catalogue.Types[Parts[I].Type].bWalk; };
	// inside of a ring a passage is one more room between the others
	auto IsRoom = [&](int32 I) { return I != INDEX_NONE && (Look(I) == TEXT("home") || Look(I) == TEXT("dark") || Look(I) == TEXT("grow") || (Look(I) == TEXT("tube") && Parts[I].bInRing)); };
	auto InLine = [&](int32 I) { return I != INDEX_NONE && !Parts[I].bInRing && (Look(I) == TEXT("frame") || Look(I) == TEXT("tube")); };

	// in a ring there is a thin connector between two blocks, their walls and roofs go on behind it
	const int32 Joint = Catalogue.Find(TEXT("ring_connector"));
	auto Across = [&](int32 I, int32 S)
	{
		const int32 O = Near.Beyond(I, S / 2, S % 2 ? 1 : -1);
		if (O == INDEX_NONE || Parts[O].Type != Joint)
			return O;
		FIntVector Where = Parts[I].At + Parts[I].Size / 2;
		Where[S / 2] += (S % 2 ? 2 : -2) * Cell;
		return Near.At(Parts[I], Where);
	};

	TArray<TStaticArray<FSide, 6>> Sides;  // -X +X -Y +Y -Z +Z
	Sides.SetNum(Parts.Num());
	for (int32 I = 0; I < Parts.Num(); ++I)
		for (int32 S = 0; S < 6; ++S)
			Sides[I][S] = Near.Side(I, S / 2, S % 2 ? 1 : -1);

	// the direction of every beam and passage: the longest straight line that it belongs to
	TArray<int32> Run, Long, Number;
	Run.Init(INDEX_NONE, Parts.Num());
	Long.Init(0, Parts.Num());
	Number.Init(0, Parts.Num());
	for (int32 I = 0; I < Parts.Num(); ++I)
		for (int32 Axis = 0; InLine(I) && Axis < 3; ++Axis)
		{
			int32 Behind = 0, Before = 0;
			for (int32 K = I; Sides[K][Axis * 2].bFits && InLine(Sides[K][Axis * 2].Part); ++Behind)
				K = Sides[K][Axis * 2].Part;
			for (int32 K = I; Sides[K][Axis * 2 + 1].bFits && InLine(Sides[K][Axis * 2 + 1].Part); ++Before)
				K = Sides[K][Axis * 2 + 1].Part;
			if (Behind + Before + 1 > Long[I])
			{
				Long[I] = Behind + Before + 1;
				Run[I] = Axis;
				Number[I] = Behind;
			}
		}

	TArray<FPiece> Result;
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		const FComponentType& T = Catalogue.Types[P.Type];
		const FTransform Box = Place(P);
		auto Put = [&](const FString& Shape, const FVector& Z, const FVector& X)
		{
			Result.Add({I, Shape, FTransform(Box.GetRotation() * FRotationMatrix::MakeFromZX(Z, X).ToQuat(), Box.GetLocation())});
		};
		auto Out = [&](int32 S) { return Axis(P, S / 2) * (S % 2 ? 1 : -1); };

		if (T.bJoins)  // small ones: a link to every other small one, and to what gives them their lines
			for (int32 S = 0; S < 6; ++S)
				if (const int32 O = Sides[I][S].Part; O != INDEX_NONE && (Catalogue.Types[Parts[O].Type].bJoins || Catalogue.Types[Parts[O].Type].Leads))
					Put(TEXT("link"), Out(S), Axis(P, (S / 2 + 1) % 3));

		if (InLine(I))
		{
			const int32 R = Run[I];
			const bool bTube = T.Look == TEXT("tube");
			// a short passage only connects, a long one also carries, so it lies inside of a lattice
			const bool bCarries = !bTube || Long[I] > 3;
			auto Goes = [&](int32 S) { return Sides[I][S].bFits && InLine(Sides[I][S].Part); };
			bool bKnot = false;
			for (int32 S = 0; S < 6; ++S)  // another line meets this one here
				bKnot |= S / 2 != R && Goes(S) && Run[Sides[I][S].Part] != R;
			const FVector Along = Axis(P, R);

			if (bCarries)
			{
				Put(bKnot ? TEXT("frame_knot") : TEXT("frame_line"), Axis(P, (R + 1) % 3), Along);
				for (int32 S = 0; S < 6; ++S)
				{
					if (Goes(S))
						continue;
					const int32 O = Sides[I][S].Part;
					const int32 U = S / 2 == R ? (R + 1) % 3 : R;
					if (O == INDEX_NONE || Parts[O].IsCargo())
					{
						// the strong strut goes up on one beam and down on the next one
						if (!bKnot)
							Put(O == INDEX_NONE ? TEXT("frame_lattice") : TEXT("frame_cargo"), Out(S), (Number[I] + S) % 2 ? Axis(P, U) : FVector::CrossProduct(Out(S), Axis(P, U)));
					}
					else if (!(bTube && Walk(O)))
						Put(TEXT("frame_mount"), Out(S), Axis(P, U));
				}
			}

			// what is inside: a tube to walk in, or the bundle of all lines. Both go wherever a neighbour needs them.
			TArray<int32> Arms;
			for (int32 S = 0; S < 6; ++S)
				if (const int32 O = Sides[I][S].Part; O != INDEX_NONE && (bTube ? Walk(O) : !Parts[O].IsCargo() && !(Goes(S) && S / 2 != R && Run[O] == R)))
					Arms.Add(S);
			const FString Kind = bTube ? TEXT("tube") : TEXT("pipe");
			int32 Straight = INDEX_NONE;
			for (int32 Axis3 = 0; Axis3 < 3; ++Axis3)
				if (Arms.Contains(Axis3 * 2) && Arms.Contains(Axis3 * 2 + 1) && (!bTube || Arms.Num() == 2) && (Straight == INDEX_NONE || Axis3 == R))
					Straight = Axis3;
			if (Straight != INDEX_NONE)
				Put(Kind + TEXT("_line"), Axis(P, (Straight + 1) % 3), Axis(P, Straight));
			else
				Put(Kind + TEXT("_hub"), Axis(P, 2), Axis(P, 0));
			for (const int32 S : Arms)
				if (S / 2 != Straight)
					Put(Kind + TEXT("_arm"), Out(S), Axis(P, (S / 2 + 1) % 3));
			if (bTube)
			{
				if (bCarries)
					Put(TEXT("tube_brace"), Axis(P, (R + 1) % 3), Along);
				for (int32 S = 0; S < 6; ++S)  // a small round window at every crossing, and on every third piece of a line
					if (Sides[I][S].Part == INDEX_NONE && S / 2 != Straight && (Straight == INDEX_NONE || Number[I] % 3 == 1))
						Put(TEXT("tube_window"), Out(S), Axis(P, (S / 2 + 1) % 3));
			}
		}

		if (const bool bSolar = T.Look == TEXT("solar"); bSolar || T.Look == TEXT("radiator"))  // pipes and masts lead away from what holds the wing, through all its panels
		{
			int32 Thin = 0, To = INDEX_NONE, Least = MAX_int32;
			while (P.Size[Thin] == Cell)
				++Thin;
			auto Same = [&](int32 O) { return O != INDEX_NONE && Look(O) == T.Look; };
			for (int32 S = 0; S < 6; ++S)
			{
				int32 Steps = 0, K = I;
				for (; S / 2 != Thin && Same(Sides[K][S].Part); ++Steps)
					K = Sides[K][S].Part;
				if (S / 2 != Thin && Sides[K][S].Part != INDEX_NONE && Steps + (Look(Sides[K][S].Part) == TEXT("frame") ? 0 : 1000) < Least)  // best a beam, not the container next to it
				{
					Least = Steps + (Look(Sides[K][S].Part) == TEXT("frame") ? 0 : 1000);
					To = S;
				}
			}
			if (To == INDEX_NONE)
				To = (Thin + 1) % 3 * 2;
			const FVector Z = Axis(P, Thin), Away = -Out(To);
			if (bSolar)
			{
				Put(TEXT("solar_panel"), Z, Away);
				const bool bInner = !Same(Sides[I][To].Part), bOuter = !Same(Sides[I][To ^ 1].Part);
				// two rows of panels share a mast, and one of the two draws it
				const int32 Beside = 3 - Thin - To / 2;
				const bool bMore = Same(Sides[I][Beside * 2].Part), bLess = Same(Sides[I][Beside * 2 + 1].Part);
				if (bMore)
				{
					const FVector X = Out(Beside * 2);
					const TCHAR* End = (FVector::CrossProduct(Z, X) | Away) > 0 ? TEXT("b") : TEXT("a");
					const TCHAR* Other = *End == TEXT('a') ? TEXT("b") : TEXT("a");
					Put(TEXT("solar_mast"), Z, X);
					if (bInner)
						Put(FString(TEXT("solar_root_")) + End, Z, X);
					if (bOuter)
						Put(FString(TEXT("solar_tip_")) + Other, Z, X);
				}
				else if (!bLess && bInner)
					Put(TEXT("solar_foot"), Z, Away);
				continue;
			}
			Put(TEXT("radiator_panel"), Z, Away);
			if (!P.bInRing && !Same(Sides[I][To].Part))
				Put(TEXT("radiator_root"), Z, Away);
			for (int32 S = 0; S < 6; ++S)
				if (S != To && S / 2 != Thin && !Same(Sides[I][S].Part))
					Put(S / 2 == To / 2 ? TEXT("radiator_tip") : TEXT("radiator_rim"), Z, Out(S));
		}

		if (T.Look == TEXT("shield"))  // a wall with a round outline
		{
			int32 Thin = 0;
			while (P.Size[Thin] == Cell)
				++Thin;
			for (int32 Quarter = 0; Quarter < 4; ++Quarter)
			{
				const int32 One = (Thin + 1) % 3 * 2 + (Quarter & 1), Two = (Thin + 2) % 3 * 2 + (Quarter >> 1);
				const FVector Z = Axis(P, Thin), X = Out(One);
				const bool bRound = Sides[I][One].Part == INDEX_NONE && Sides[I][Two].Part == INDEX_NONE;
				Put((bRound ? FString(TEXT("shield_round")) : TEXT("shield_flat")) + ((FVector::CrossProduct(Z, X) | Out(Two)) > 0 ? TEXT("_a") : TEXT("_b")), Z, X);
			}
			for (int32 S = 0; S < 6; ++S)  // it says what it is where it ends
				if (S / 2 != Thin && Sides[I][S].Part == INDEX_NONE)
					Put(TEXT("shield_rim"), Axis(P, Thin), Out(S));
		}

		if (T.Look == TEXT("truss"))  // below the lowest floor of a ring: a flat lattice with the lines, and a strong rim where the ring ends
		{
			const FVector Outwards = Axis(P, 2), Around = Axis(P, 1);
			// What it is made of depends on what stands above it: more lattice below the farms, more closed plates below homes, and machines. Where stores hang it is open.
			// Patches of a few blocks, so it is neither the same everywhere nor noise. A strong rib every tenth block gives the large rhythm.
			const TCHAR* Kind = TEXT("truss_mid");
			if (P.bInRing)
			{
				const int32 Along = P.At.Y / Cell / (Frames[P.Frame].Cells + 1);
				const bool bRim = P.At.X == -10 || P.At.X == 6, bFarm = Sides[I][4].Part != INDEX_NONE && Look(Sides[I][4].Part) != TEXT("home") && !Near.Covered(I);
				const uint32 Patch = GetTypeHash(FIntVector(Along / 3, bRim ? 1 + (P.At.X > 0) : 0, P.Frame)) / 5 % 6;
				if (bFarm)
					Kind = Patch < 4 ? TEXT("truss_mid") : TEXT("truss_plate");
				else
					Kind = bRim ? Patch < 4 ? TEXT("truss_plate") : TEXT("truss_mid") : Patch < 2 ? TEXT("truss_box") : Patch < 4 ? TEXT("truss_mid") : TEXT("truss_plate");
				const bool bStores = Sides[I][5].Part != INDEX_NONE;
				if (bStores)
					Kind = TEXT("truss_mid");
				if (Along % 10 == 0 && !bStores)
					Put(TEXT("truss_rib"), Outwards, Around);
			}
			Put(Kind, Outwards, Around);
			for (const int32 S : {0, 1})
				if (Sides[I][S].Part == INDEX_NONE)
					Put(TEXT("truss_rim"), Outwards, Out(S));
		}

		if (P.bInRing && T.Id == TEXT("ring_connector"))
		{
			// where an arc or its upper floor ends, the last connector gets a wall. It stands where the next part would begin.
			const int32 Around = Frames[P.Frame].Slots();
			for (const int32 S : {2, 3})
				if (Sides[I][S].Part == INDEX_NONE)
				{
					FPart Next = P;
					Next.Size = FIntVector(Cell);
					Next.At.Y = (P.At.Y / Cell + (S == 3 ? 1 : -1) + Around) % Around * Cell;
					for (Next.At.X = P.At.X; Next.At.X < P.At.X + P.Size.X; Next.At.X += Cell)
						for (Next.At.Z = P.At.Z; Next.At.Z < P.At.Z + P.Size.Z; Next.At.Z += Cell)
						{
							const FTransform There = Place(Next);
							const FVector Away = Axis(Next, 1) * (S == 3 ? 1 : -1);
							const FQuat Turn = There.GetRotation() * FRotationMatrix::MakeFromZX(Away, Axis(Next, 0)).ToQuat();
							const FVector Middle = There.GetLocation() - There.GetRotation().RotateVector(Away) * Cell;
							Result.Add({I, TEXT("wall_plain"), FTransform(Turn, Middle)});
							Result.Add({I, TEXT("roof_plate"), FTransform(Turn, Middle)});
						}
				}
		}

		if (IsRoom(I) && !bStation && !P.bInRing)
		{
			// In a ship all rooms for people are one hull. It is made of halves, left and right of the middle, and Z of every piece is where the ship flies to.
			auto Hull = [&](int32 O) { return O != INDEX_NONE && (IsRoom(O) || Look(O) == TEXT("bridge")); };
			const FVector Ahead = Axis(P, 0), Away = Axis(P, 2) * (P.At.Z < 0 ? -1 : 1);
			// it slopes down only where the whole row ends, or there would be a hole between two rooms
			auto Ends = [&](int32 Way)
			{
				if (Hull(Sides[I][Way].Part))
					return false;
				for (const int32 S : {2, 3})
					for (int32 K = Sides[I][S].Part; Hull(K); K = Sides[K][S].Part)
						if (Look(K) == TEXT("bridge") || Hull(Sides[K][Way].Part))
							return false;
				return true;
			};
			const bool bTail = Ends(0), bNose = !bTail && Ends(1);
			for (const int32 S : {2, 3})
			{
				const bool bHalf = (FVector::CrossProduct(Ahead, Away) | Out(S)) < 0;  // a model is mirrored on its way into the engine
				const FString Half = FString(Hull(Sides[I][S].Part) ? TEXT("_inner") : TEXT("_side")) + (bHalf ? TEXT("_a") : TEXT("_b"));
				Put((bTail ? TEXT("hull_tail") : bNose ? TEXT("hull_nose") : TEXT("hull_mid")) + Half, Ahead, Away);
				if (!bTail && !Hull(Sides[I][0].Part))
					Put(TEXT("hull_back") + Half, Ahead, Away);
				const int32 Next = Sides[I][1].Part;  // the bridge is narrower than a wide hull behind it
				if (!bNose && (!Hull(Next) || (Look(Next) == TEXT("bridge") && Hull(Sides[I][S].Part))))
					Put(TEXT("hull_front") + Half, Ahead, Away);
			}
			if (const int32 O = Sides[I][1].Part; O != INDEX_NONE && Look(O) == TEXT("bridge") && !bTail)
				Put(TEXT("hull_gear"), Ahead, Away);
		}
		else if (T.Look == TEXT("grow"))
		{
			// A greenhouse: shelves with plants under lamps, and glass wherever nothing stands beside it. The ridge of its roof runs along the ring.
			const FVector Ceiling = Up(P);
			const int32 Ridge = P.bInRing ? 1 : 0;
			auto Glass = [&](int32 O) { return O != INDEX_NONE && Look(O) == TEXT("grow"); };
			bool bSeen = false;  // nobody can look into one that is closed on all sides
			for (int32 S = 0; S < 6; ++S)
				bSeen |= Sides[I][S].Part == INDEX_NONE && (Out(S) | Ceiling) > -0.5;
			if (bSeen)
				Put(TEXT("grow_beds"), Ceiling, Axis(P, Ridge));
			for (int32 S = 0; S < 6; ++S)
			{
				const int32 O = Sides[I][S].Part;
				const bool bAbove = (Out(S) | Ceiling) > 0.5, bBelow = (Out(S) | Ceiling) < -0.5;
				if (O != INDEX_NONE)
				{
					if (!Glass(O) && Parts[O].Type != Joint)
						Put(TEXT("wall_plain"), Out(S), Axis(P, (S / 2 + 1) % 3));
				}
				else if (bAbove)
				{
					Put(TEXT("grow_roof"), Ceiling, Axis(P, Ridge));
					for (const int32 End : {Ridge * 2, Ridge * 2 + 1})
						if (const int32 N = Across(I, End); !Glass(N) || Sides[N][S].Part != INDEX_NONE)
							Put(TEXT("grow_gable"), Ceiling, Out(End));
				}
				else if (bBelow)
					Put(TEXT("wall_plain"), Out(S), Axis(P, (S / 2 + 1) % 3));
				else
					Put(TEXT("grow_wall"), Out(S), Ceiling);
			}
		}
		else if (IsRoom(I))
		{
			Put(TEXT("room_body"), Axis(P, 2), Axis(P, 0));
			const FVector Ceiling = Up(P);
			auto Free = [&](int32 S) { return Sides[I][S].Part == INDEX_NONE; };
			// every corner looks at its three sides: one free is flat, two have a round edge, three make a corner
			for (int32 Corner = 0; Corner < 8; ++Corner)
			{
				const int32 At[] = {Corner & 1, 2 + (Corner >> 1 & 1), 4 + (Corner >> 2 & 1)};
				TArray<int32> Open, Shut;
				for (const int32 S : At)
					(Free(S) ? Open : Shut).Add(S);
				if (Open.IsEmpty())
					continue;
				Open.Append(Shut);
				// Z and X of the piece are the first two; if Y is on the wrong side then, they change their places
				FVector Z = Out(Open[0]), X = Out(Open[1]), Y = Out(Open[2]);
				const bool bLeft = (FVector::CrossProduct(Z, X) | Y) < 0;
				if (bLeft && Shut.Num() < 2)
					Swap(Z, X);
				Put(Shut.Num() == 2 ? bLeft ? TEXT("skin_flat_b") : TEXT("skin_flat_a") : Shut.Num() == 1 ? TEXT("skin_edge") : TEXT("skin_corner"), Z, X);
			}
			for (int32 S = 0; S < 6; ++S)
			{
				if (!Free(S))
				{
					if (!IsRoom(Sides[I][S].Part) && T.Look != TEXT("tube"))
						Put(TEXT("wall_plain"), Out(S), Axis(P, (S / 2 + 1) % 3));
					continue;
				}
				const FVector Z = Out(S);
				// hatches and vents on some roofs, never on all of them
				const uint32 Chance = GetTypeHash(P.At) / 7 % 6;
				if (T.Look == TEXT("tube") && (Z | Ceiling) > 0.5)
				{
					Put(TEXT("street_light"), Z, Axis(P, 1));  // daylight lamps and glass above a street
					continue;
				}
				if (FMath::Abs(Z | Ceiling) > 0.5 && (P.bInRing || T.Look != TEXT("tube")))
				{
					Put(TEXT("roof_plate"), Z, Axis(P, (S / 2 + 1) % 3));
					if ((Z | Ceiling) > 0 && Chance < 3)
						Put(Chance == 0 ? TEXT("roof_hatch") : Chance == 1 ? TEXT("roof_vents") : TEXT("roof_unit"), Z, Axis(P, (S / 2 + 1) % 3));
				}
				// windows only in walls, not in the floor or the ceiling, and around a ring there is always the next room
				if (FMath::Abs(Z | Ceiling) > 0.5 || (P.bInRing && S > 1) || T.Look == TEXT("tube"))
					continue;
				bool bOn[2];  // to -Y and to +Y of the piece
				for (int32 K = 0; K < 2; ++K)
				{
					const FVector D = FVector::CrossProduct(Z, Ceiling) * (K ? 1 : -1);
					int32 To = 0;
					while ((Out(To) | D) < 0.5)
						++To;
					const int32 N = Across(I, To);
					bOn[K] = IsRoom(N) && Look(N) != TEXT("tube") && Look(N) != TEXT("grow") && Sides[N][S].Part == INDEX_NONE;
				}
				const TCHAR* End = bOn[0] && bOn[1] ? TEXT("_m") : bOn[0] ? TEXT("_p") : bOn[1] ? TEXT("_n") : TEXT("_s");
				Put(TEXT("window_") + T.Look + End, Z, Ceiling);
				if (const uint32 Side = (Chance + S) % 6; Side < 2)
					Put(Side ? TEXT("wall_door") : TEXT("wall_ladder"), Z, Ceiling);
			}
		}
	}
	return Result;
}
