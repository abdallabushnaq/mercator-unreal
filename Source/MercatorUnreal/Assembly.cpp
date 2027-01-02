#include "Assembly.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

using namespace MercatorGrid;

FString MercatorLines::List(uint8 Lines)
{
	TArray<FString> L;
	for (int32 I = 0; I < Num; ++I)
		if (Lines >> I & 1)
			L.Add(Names[I]);
	return FString::Join(L, TEXT(", "));
}

int32 FCatalogue::Find(const TCHAR* Id) const
{
	const int32 Found = Types.IndexOfByPredicate([&](const FComponentType& T) { return T.Id == Id; });
	checkf(Found != INDEX_NONE, TEXT("Data/components.json has no component %s"), Id);
	return Found;
}

FCatalogue FCatalogue::FromJson(const FString& Text)
{
	FCatalogue Result;
	TSharedPtr<FJsonObject> Data;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) || !Data)
		return Result;
	Result.Build = Data->GetStringField(TEXT("build"));
	for (const TSharedPtr<FJsonValue>& Value : Data->GetArrayField(TEXT("components")))
	{
		const TSharedPtr<FJsonObject> O = Value->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& S = O->GetArrayField(TEXT("size"));
		const TArray<TSharedPtr<FJsonValue>>& C = O->GetArrayField(TEXT("color"));
		FComponentType& T = Result.Types.AddDefaulted_GetRef();
		T.Id = O->GetStringField(TEXT("id"));
		T.Name = O->GetStringField(TEXT("name"));
		T.Number = (int32)O->GetNumberField(TEXT("number"));
		T.Category = O->GetStringField(TEXT("category"));
		T.Group = O->GetStringField(TEXT("group"));
		T.About = O->GetStringField(TEXT("about"));
		T.Size = FIntVector((int32)S[0]->AsNumber(), (int32)S[1]->AsNumber(), (int32)S[2]->AsNumber());
		T.Mass = O->GetNumberField(TEXT("mass"));
		// the file has the numbers that a painting program shows
		T.Color = FLinearColor(FMath::Pow(C[0]->AsNumber(), 2.2), FMath::Pow(C[1]->AsNumber(), 2.2), FMath::Pow(C[2]->AsNumber(), 2.2));
		T.OnShip = (int32)O->GetNumberField(TEXT("ship"));
		T.OnStation = (int32)O->GetNumberField(TEXT("station"));
		auto Lines = [&](const TCHAR* Field)
		{
			uint8 Set = 0;
			FString Text;
			TArray<FString> Words;
			O->TryGetStringField(Field, Text);
			Text.ParseIntoArrayWS(Words);
			for (const FString& Word : Words)
			{
				int32 Line = 0;
				while (Line < MercatorLines::Num && Word != MercatorLines::Names[Line])
					++Line;
				checkf(Line < MercatorLines::Num, TEXT("Data/components.json: %s is no line"), *Word);
				Set |= 1 << Line;
			}
			return Set;
		};
		T.Needs = Lines(TEXT("needs"));
		T.Gives = Lines(TEXT("gives"));
		T.Leads = Lines(TEXT("leads"));
		FString Rests;
		O->TryGetStringField(TEXT("rests"), Rests);
		T.bEdge = Rests == TEXT("edge");
		O->TryGetStringField(TEXT("look"), T.Look);
		O->TryGetBoolField(TEXT("walk"), T.bWalk);
		O->TryGetBoolField(TEXT("joins"), T.bJoins);
		T.bLong = Rests == TEXT("long");
	}
	return Result;
}

uint8 FCatalogue::Waiting(bool bStation) const
{
	uint8 Given = 0;
	for (int32 I = 0; I < Types.Num(); ++I)
		if (Builds(I) && (bStation || Types[I].OnShip > 0))
			Given |= Types[I].Gives;
	return ((1 << MercatorLines::Num) - 1) & ~Given;
}

int32 FCatalogue::FindGood(const FString& Name) const
{
	const int32 Found = Goods.IndexOfByPredicate([&](const FGoodType& G) { return G.Name == Name; });
	checkf(Found != INDEX_NONE, TEXT("Data/goods.json has no good %s"), *Name);
	return Found;
}

FCatalogue FCatalogue::Load()
{
	FString Text;
	FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/components.json")));
	FCatalogue Result = FromJson(Text);
	TSharedPtr<FJsonObject> Data;
	FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/goods.json")));
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) || !Data)
		return Result;
	const TArray<TSharedPtr<FJsonValue>>& All = Data->GetArrayField(TEXT("goods"));
	for (const TSharedPtr<FJsonValue>& Value : All)
	{
		const TArray<TSharedPtr<FJsonValue>>& C = Value->AsObject()->GetArrayField(TEXT("color"));
		FGoodType& G = Result.Goods.AddDefaulted_GetRef();
		G.Name = Value->AsObject()->GetStringField(TEXT("name"));
		Value->AsObject()->TryGetBoolField(TEXT("tank"), G.bTank);
		G.People = (int32)Value->AsObject()->GetNumberField(TEXT("people"));
		G.Color = FLinearColor(FMath::Pow(C[0]->AsNumber(), 2.2), FMath::Pow(C[1]->AsNumber(), 2.2), FMath::Pow(C[2]->AsNumber(), 2.2));
	}
	for (int32 I = 0; I < All.Num(); ++I)  // now all names are known
		for (const TSharedPtr<FJsonValue>& From : All[I]->AsObject()->GetArrayField(TEXT("from")))
			Result.Goods[I].From.Add(Result.FindGood(From->AsString()));
	return Result;
}

FPart& FAssembly::Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, int32 Frame, bool bInRing)
{
	FPart& P = Parts.AddDefaulted_GetRef();
	P.Type = Catalogue.Find(Id);
	P.Size = Catalogue.Types[P.Type].Size;
	P.At = At;
	P.Frame = Frame;
	P.bInRing = bInRing;
	return P;
}

FPart& FAssembly::Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, FIntVector Turned, int32 Frame)
{
	FPart& P = Add(Catalogue, Id, At, Frame);
	P.Size = Turned;
	return P;
}

int32 FAssembly::Count(const FCatalogue& Catalogue, const TCHAR* Id) const
{
	const int32 Type = Catalogue.Find(Id);
	int32 N = 0;
	for (const FPart& P : Parts)
		N += P.Type == Type && !P.bGone;
	return N;
}

TArray<int32> FAssembly::Counts(const FCatalogue& Catalogue) const
{
	TArray<int32> N;
	N.SetNumZeroed(Catalogue.Types.Num());
	for (const FPart& P : Parts)
		N[P.Type] += !P.bGone;
	return N;
}

FVector2D FAssemblyFrame::Edge(double Height) const
{
	// the end of a part, turned by half of the angle into the view of the connector
	double Sin, Cos;
	FMath::SinCos(&Sin, &Cos, Turn() / 2);
	const double Out = Ceiling + Height, Along = Cells * Cell / 2.0;
	return FVector2D(Out * Sin - Along * Cos, Out * Cos + Along * Sin);
}

FTransform FAssembly::Place(const FPart& P) const
{
	if (!P.bInRing)
		return FTransform(FQuat::Identity, FVector(P.At) + FVector(P.Size) / 2, FVector(P.Size));
	const FAssemblyFrame& F = Frames[P.Frame];
	const int32 Slot = P.At.Y / Cell;
	const int32 Straight = Slot / (F.Cells + 1), InPart = Slot % (F.Cells + 1) - 1;
	if (InPart < 0)
	{
		// a connector is a wedge, this is the box with the same size in the middle
		const FVector2D Top = F.Edge(P.At.Z), Bottom = F.Edge(P.At.Z + P.Size.Z);
		const FQuat Turn(FVector::ForwardVector, F.Turn() * (Straight - 0.5));
		return FTransform(Turn, Turn.RotateVector(FVector(P.At.X + P.Size.X / 2.0, (Top.Y + Bottom.Y) / 2, 0)), FVector(P.Size.X, Bottom.Y - Top.Y, Top.X + Bottom.X));
	}
	const FQuat Turn(FVector::ForwardVector, F.Turn() * Straight);
	// before it is turned, outwards is Y and around is Z
	const FVector Middle(P.At.X + P.Size.X / 2.0, F.Ceiling + P.At.Z + P.Size.Z / 2.0, P.At.Y - Slot * Cell + P.Size.Y / 2.0 + (InPart - F.Cells / 2.0) * Cell);
	return FTransform(Turn, Turn.RotateVector(Middle), FVector(P.Size.X, P.Size.Z, P.Size.Y));
}

TArray<int32> FAssembly::Runs(const FCatalogue& Catalogue) const
{
	const int32 Beam = Catalogue.Find(TEXT("beam"));
	TArray<TSet<FIntVector>> Beams;
	Beams.SetNum(Frames.Num());
	for (const FPart& P : Parts)
		if (P.Type == Beam)
			Beams[P.Frame].Add(P.At);
	TArray<int32> Result;
	Result.Init(INDEX_NONE, Parts.Num());
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		if (P.Type != Beam)
			continue;
		int32 Longest = 0;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			int32 Long = 1;
			for (const int32 Way : {-Cell, Cell})
				for (FIntVector At = P.At; At[Axis] += Way, Beams[P.Frame].Contains(At);)
					++Long;
			if (Long > Longest)
			{
				Longest = Long;
				Result[I] = Axis;
			}
		}
		// A single beam, like the arm to a docking port, may touch the spine between two of its beams. It points to the beam that it touches.
		if (Longest == 1)
			for (const FIntVector& Other : Beams[P.Frame])
			{
				const FIntVector Off = Other - P.At;
				for (int32 Axis = 0; Axis < 3; ++Axis)
					if (FMath::Abs(Off[Axis]) == Cell && FMath::Abs(Off[(Axis + 1) % 3]) < Cell && FMath::Abs(Off[(Axis + 2) % 3]) < Cell)
						Result[I] = Axis;
			}
	}
	return Result;
}

TArray<FAssembly::FStand> FAssembly::Stands(const FCatalogue& Catalogue) const
{
	const int32 Beam = Catalogue.Find(TEXT("beam"));
	const TArray<int32> BeamRuns = Runs(Catalogue);
	TArray<TMap<FIntVector, int32>> Grid;
	Grid.SetNum(Frames.Num() * 2);  // the straight one and the one that is bent around the axis
	for (int32 I = 0; I < Parts.Num(); ++I)
		for (int32 X = 0; X < Parts[I].Size.X; ++X)
			for (int32 Y = 0; Y < Parts[I].Size.Y; ++Y)
				for (int32 Z = 0; Z < Parts[I].Size.Z; ++Z)
					Grid[Parts[I].Frame * 2 + Parts[I].bInRing].Add(Parts[I].At + FIntVector(X, Y, Z), I);

	TArray<FStand> Result;
	Result.SetNum(Parts.Num());
	TMap<int32, int32> Held;  // for every room the part that is held best
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		const FComponentType& T = Catalogue.Types[P.Type];
		FStand& S = Result[I];
		int32 Low = 0, High = 0;  // the thinnest and the longest side
		for (int32 A = 1; A < 3; ++A)
		{
			Low = P.Size[A] < P.Size[Low] ? A : Low;
			High = P.Size[A] > P.Size[High] ? A : High;
		}
		const bool bThin = P.Size[(Low + 1) % 3] > P.Size[Low] && P.Size[(Low + 2) % 3] > P.Size[Low];
		const bool bTall = !T.bLong && P.Size[High] > P.Size[(High + 1) % 3] && P.Size[High] > P.Size[(High + 2) % 3];
		int32 HeldBy = INDEX_NONE, Beside = 0;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			// the ways in which it may stand; if nothing is there, something at its side holds it as well
			const bool bUp = T.bLong ? Axis != High : bThin ? (Axis == Low) != T.bEdge : bTall ? Axis == High : true;
			for (const int32 Way : {1, -1})
			{
				// everything that touches the side against Way
				const int32 A = (Axis + 1) % 3, B = (Axis + 2) % 3;
				for (int32 U = 0; U < P.Size[A]; ++U)
					for (int32 V = 0; V < P.Size[B]; ++V)
					{
						FIntVector At = P.At;
						At[Axis] += Way > 0 ? -1 : P.Size[Axis];
						At[A] += U;
						At[B] += V;
						const int32* Found = Grid[P.Frame * 2 + P.bInRing].Find(At);
						if (!Found || Parts[*Found].IsCargo())  // goods hold nothing
							continue;
						const FComponentType& O = Catalogue.Types[Parts[*Found].Type];
						const int32 Holder = Parts[*Found].Type == Beam ? 4 : FMath::CountBits(O.Leads) == MercatorLines::Num ? 3 : O.Leads ? 2 : 1;
						if (!bUp)
							Beside = FMath::Max(Beside, Holder);
						else if (Holder > S.Holder)
						{
							S.Holder = Holder;
							S.Out = Axis;
							S.Way = Way;
							HeldBy = *Found;
						}
					}
			}
		}
		if (S.Holder == 0)
		{
			S.Out = bTall ? High : bThin && !T.bEdge ? Low : bThin && S.Out == Low ? (Low + 1) % 3 : S.Out;
			S.Holder = Beside;
		}
		// along the longer side, otherwise along the beam
		const int32 A = (S.Out + 1) % 3, B = (S.Out + 2) % 3;
		if (P.Size[A] != P.Size[B])
			S.Run = P.Size[A] > P.Size[B] ? A : B;
		else if (HeldBy != INDEX_NONE && BeamRuns[HeldBy] != INDEX_NONE && BeamRuns[HeldBy] != S.Out)
			S.Run = BeamRuns[HeldBy];
		else
			S.Run = FMath::Min(A, B);
		if (P.Room != INDEX_NONE && !bThin && S.Holder > 1 && !Held.Contains(P.Room))
			Held.Add(P.Room, I);
	}
	// small machines that stand on others of the same room look the same way
	for (int32 I = 0; I < Parts.Num(); ++I)
		if (const int32* Mate = Result[I].Holder <= 1 && Parts[I].Size == FIntVector(2) ? Held.Find(Parts[I].Room) : nullptr)
		{
			const int32 Holder = Result[I].Holder;
			Result[I] = Result[*Mate];
			Result[I].Holder = Holder;
		}
	return Result;
}

FTransform FAssembly::Place(const FPart& P, const FStand& Stand) const
{
	const FTransform Box = Place(P);
	return FTransform(Box.GetRotation() * FRotationMatrix::MakeFromZX(Axis(P, Stand.Out) * Stand.Way, Axis(P, Stand.Run) * (P.bTurned ? -1 : 1)).ToQuat(), Box.GetLocation());
}

FVector FAssembly::Axis(const FPart& P, int32 A)
{
	// in a ring around and outwards change their places, see Place
	return A == 0 ? FVector::ForwardVector : (A == 1) != P.bInRing ? FVector::RightVector : FVector::UpVector;
}

FVector FAssembly::Up(const FPart& P) const
{
	return P.bInRing ? -Axis(P, 2) : bStation ? FVector::UpVector : FVector::ForwardVector;
}

FTransform FAssembly::Upright(const FPart& P, const FStand& Stand) const
{
	const FTransform Box = Place(P);
	const FVector Z = Up(P), Out = Axis(P, Stand.Out) * Stand.Way;
	return FTransform(Box.GetRotation() * FRotationMatrix::MakeFromZX(Z, FMath::Abs(Out | Z) > 0.5 ? Axis(P, Stand.Run) : Out).ToQuat(), Box.GetLocation());
}

bool FAssembly::IsFree(int32 Part, int32 Axis, int32 Way) const
{
	const FPart& P = Parts[Part];
	// a slice of one unit on this side
	FIntVector Low = P.At, High = P.At + P.Size;
	(Way > 0 ? Low : High)[Axis] = Way > 0 ? High[Axis] : Low[Axis];
	(Way > 0 ? High : Low)[Axis] += Way;
	for (const FPart& O : Parts)
		if (O.Frame == P.Frame && O.bInRing == P.bInRing && O.At.X < High.X && O.At.X + O.Size.X > Low.X && O.At.Y < High.Y && O.At.Y + O.Size.Y > Low.Y && O.At.Z < High.Z && O.At.Z + O.Size.Z > Low.Z)
			return false;
	return true;
}

FQuat FAssembly::Along(int32 Axis)
{
	return Axis == 1 ? FQuat(FVector::UpVector, UE_DOUBLE_HALF_PI) : Axis == 2 ? FQuat(FVector::RightVector, -UE_DOUBLE_HALF_PI) : FQuat::Identity;
}

FBox FAssembly::Bounds() const
{
	FBox Box(ForceInit);
	for (const FPart& P : Parts)
		Box += FBox(FVector(-0.5), FVector(0.5)).TransformBy(Place(P)).ShiftBy(FVector(Frames[P.Frame].X, 0, 0));
	return Box;
}

double FAssembly::PartMass(const FCatalogue& Catalogue, const FPart& P, bool bFull, int32 Tanks) const
{
	if (P.bGone)
		return 0;
	const FComponentType& T = Catalogue.Types[P.Type];
	double M = T.Mass + P.Ballast;
	if (bFull && P.Good != INDEX_NONE)
		M = CargoTons;  // with the container
	if (bFull && T.Id == TEXT("water_tank"))
		M += Water / Tanks;
	return M;
}

double FAssembly::Mass(const FCatalogue& Catalogue, bool bFull) const
{
	const int32 Tanks = Count(Catalogue, TEXT("water_tank"));
	double Sum = 0;
	for (const FPart& P : Parts)
		if (bFull || !P.IsCargo())
			Sum += PartMass(Catalogue, P, bFull, Tanks);
	return Sum;
}

FVector FAssembly::Balance(const FCatalogue& Catalogue, int32 Frame, bool bFull) const
{
	const int32 Tanks = Count(Catalogue, TEXT("water_tank"));
	FVector Sum = FVector::ZeroVector;
	double All = 0;
	for (const FPart& P : Parts)
		if (P.Frame == Frame && (bFull || !P.IsCargo()))
		{
			const double M = PartMass(Catalogue, P, bFull, Tanks);
			Sum += Place(P).GetLocation() * M;
			All += M;
		}
	return All > 0 ? Sum / All : Sum;
}

int32 FAssembly::Hit(const FVector& From, const FVector& Direction, TConstArrayView<double> Angles, double* Distance) const
{
	int32 Best = INDEX_NONE;
	double Nearest = TNumericLimits<double>::Max();
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		if (P.bGone)
			continue;
		const FTransform Frame(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Angles.IsValidIndex(P.Frame) ? Angles[P.Frame] : 0.0)), FVector(Frames[P.Frame].X, 0, 0));
		const FTransform At = Place(P);
		const FVector Half = At.GetScale3D() / 2;
		const FQuat Turn = Frame.GetRotation() * At.GetRotation();
		const FVector O = Turn.UnrotateVector(From - Frame.TransformPosition(At.GetLocation())), D = Turn.UnrotateVector(Direction);
		double In = 0, Out = Nearest;
		for (int32 K = 0; K < 3 && In <= Out; ++K)
		{
			if (FMath::Abs(D[K]) < 1e-9)
			{
				if (FMath::Abs(O[K]) > Half[K])
					Out = -1;
				continue;
			}
			const double A = (-Half[K] - O[K]) / D[K], B = (Half[K] - O[K]) / D[K];
			In = FMath::Max(In, FMath::Min(A, B));
			Out = FMath::Min(Out, FMath::Max(A, B));
		}
		if (In <= Out && In < Nearest)
		{
			Nearest = In;
			Best = I;
		}
	}
	if (Distance)
		*Distance = Nearest;
	return Best;
}

TArray<TArray<int32>> FAssembly::Touching(const FCatalogue& Catalogue) const
{
	TArray<TArray<int32>> Result;
	Result.SetNum(Parts.Num());
	auto Join = [&](int32 A, int32 B)
	{
		if (A != B)
		{
			Result[A].AddUnique(B);
			Result[B].AddUnique(A);
		}
	};
	// every frame has a straight grid and one that is bent around the axis
	TArray<TMap<FIntVector, int32>> Grids;
	Grids.SetNum(Frames.Num() * 2);
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		for (int32 X = 0; X < P.Size.X; ++X)
			for (int32 Y = 0; Y < P.Size.Y; ++Y)
				for (int32 Z = 0; Z < P.Size.Z; ++Z)
					Grids[P.Frame * 2 + P.bInRing].Add(P.At + FIntVector(X, Y, Z), I);
	}
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		const TMap<FIntVector, int32>& Grid = Grids[P.Frame * 2 + P.bInRing];
		const int32 Around = Frames[P.Frame].Slots() * Cell;
		// the sides with the larger numbers are enough, the neighbour has the other side
		for (int32 K = 0; K < 3; ++K)
			for (int32 A = 0; A < P.Size[(K + 1) % 3]; ++A)
				for (int32 B = 0; B < P.Size[(K + 2) % 3]; ++B)
				{
					FIntVector At = P.At;
					At[K] += P.Size[K];
					At[(K + 1) % 3] += A;
					At[(K + 2) % 3] += B;
					if (P.bInRing)
						At.Y %= Around;
					if (const int32* Other = Grid.Find(At))
						Join(I, *Other);
				}
	}
	const int32 Bearing = Catalogue.Find(TEXT("ring_bearing"));
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		const FAssemblyFrame& F = Frames[P.Frame];
		if (P.Frame == 0)
			continue;
		if (P.Type == Bearing)  // sliding contacts and turning seals between the spine and the ring
		{
			if (const int32* Spine = Grids[0].Find(FIntVector(F.X, 0, 0)))
				Join(I, *Spine);
		}
		else if (P.bInRing && P.At.Z == 0 && P.At.X <= 0 && P.At.X + P.Size.X > 0 && F.Spokes.Contains(P.At.Y / Cell))
		{
			const double Angle = F.Turn() * (P.At.Y / Cell / (F.Cells + 1)), End = F.Ceiling - 0.5;
			if (const int32* Spoke = Grids[P.Frame * 2].Find(FIntVector(0, FMath::FloorToInt(FMath::Cos(Angle) * End), FMath::FloorToInt(FMath::Sin(Angle) * End))))
				Join(I, *Spoke);
		}
	}
	return Result;
}

TArray<uint8> FAssembly::Served(const FCatalogue& Catalogue) const
{
	const TArray<TArray<int32>> Touch = Touching(Catalogue);
	TMap<int32, TArray<int32>> Rooms;
	for (int32 I = 0; I < Parts.Num(); ++I)
		if (Parts[I].Room != INDEX_NONE)
			Rooms.FindOrAdd(Parts[I].Room).Add(I);
	auto Together = [&](int32 I) { return Parts[I].Room == INDEX_NONE ? TArray<int32>{I} : Rooms[Parts[I].Room]; };

	TArray<uint8> Result;
	Result.SetNumZeroed(Parts.Num());
	for (int32 Line = 0; Line < MercatorLines::Num; ++Line)
	{
		const uint8 Bit = 1 << Line;
		TArray<int32> Next;
		auto Reach = [&](int32 I)
		{
			if (!(Result[I] & Bit))
			{
				Result[I] |= Bit;
				if ((Catalogue.Types[Parts[I].Type].Leads & Bit) || Catalogue.Types[Parts[I].Type].bJoins)
					Next.Add(I);
			}
		};
		const bool bCrosses = (MercatorLines::Crossing & Bit) != 0;
		for (int32 F = 0; F < Frames.Num(); ++F)
		{
			const int32 First = Parts.IndexOfByPredicate([&](const FPart& P) { return P.Frame == F && (Catalogue.Types[P.Type].Gives & Bit) != 0; });
			if (First == INDEX_NONE || (bCrosses && Result[First] & Bit))
				continue;
			for (const int32 I : Together(First))
			{
				Reach(I);
				for (const int32 Other : Touch[I])
					if (Catalogue.Types[Parts[Other].Type].Leads & Bit)
						Reach(Other);
			}
			while (!Next.IsEmpty())
			{
				const int32 From = Next.Pop();
				const bool bLeads = (Catalogue.Types[Parts[From].Type].Leads & Bit) != 0;
				for (const int32 Other : Touch[From])
					if ((bCrosses || Parts[From].Frame == Parts[Other].Frame) && (bLeads || Catalogue.Types[Parts[Other].Type].bJoins))  // small ones pass it on only to each other
						for (const int32 Mate : Together(Other))
							Reach(Mate);
			}
		}
	}
	return Result;
}

TArray<FString> FAssembly::Check(const FCatalogue& Catalogue) const
{
	TArray<FString> Problems;
	auto Say = [&](const FPart& P) { return FString::Printf(TEXT("%s at %s in frame %d"), *Catalogue.Types[P.Type].Name, *P.At.ToString(), P.Frame); };

	for (int32 I = 0; I < Catalogue.Types.Num(); ++I)
	{
		const FComponentType& T = Catalogue.Types[I];
		const int32 Least = bStation ? T.OnStation : T.OnShip, Has = Count(Catalogue, *T.Id);
		if (Has < Least && Catalogue.Builds(I))
			Problems.Add(FString::Printf(TEXT("%s: %d, but it needs %d"), *T.Name, Has, Least));
	}

	// a frame has two grids: the straight one of hub and spokes, and the one that is bent around the axis
	for (int32 G = 0; G < Frames.Num() * 2; ++G)
	{
		const FAssemblyFrame& F = Frames[G / 2];
		const bool bInRing = G % 2 == 1;
		const int32 Around = F.Slots() * Cell;
		TMap<FIntVector, int32> Taken;
		TArray<int32> Mine;
		for (int32 I = 0; I < Parts.Num(); ++I)
		{
			const FPart& P = Parts[I];
			if (P.Frame != G / 2 || P.bInRing != bInRing)
				continue;
			Mine.Add(I);
			FIntVector Sorted = P.Size, Known = Catalogue.Types[P.Type].Size;
			auto Sort = [](FIntVector& V) { if (V.X > V.Y) Swap(V.X, V.Y); if (V.Y > V.Z) Swap(V.Y, V.Z); if (V.X > V.Y) Swap(V.X, V.Y); };
			Sort(Sorted);
			Sort(Known);
			if (Sorted != Known)
				Problems.Add(Say(P) + TEXT(" does not have the size of its kind"));
			if (bInRing && (P.At.Y < 0 || P.At.Y + P.Size.Y > Around || P.At.Y / Cell != (P.At.Y + P.Size.Y - 1) / Cell))
				Problems.Add(Say(P) + TEXT(" does not fit into its slot"));
			bool bFree = true;
			for (int32 X = 0; X < P.Size.X; ++X)
				for (int32 Y = 0; Y < P.Size.Y; ++Y)
					for (int32 Z = 0; Z < P.Size.Z; ++Z)
					{
						int32& Who = Taken.FindOrAdd(P.At + FIntVector(X, Y, Z), I);
						if (Who != I && bFree)
						{
							Problems.Add(Say(P) + TEXT(" is inside of ") + Say(Parts[Who]));
							bFree = false;
						}
					}
		}
		if (Mine.IsEmpty())
			continue;

		// everything must hang together. In the ring the spokes hold it.
		TSet<int32> Held;
		TArray<int32> Next;
		auto Hold = [&](int32 I) { if (!Held.Contains(I)) { Held.Add(I); Next.Add(I); } };
		if (bInRing)
		{
			for (int32 I : Mine)
				if (F.Spokes.Contains(Parts[I].At.Y / Cell))
					Hold(I);
		}
		else
			Hold(Mine[0]);
		while (!Next.IsEmpty())
		{
			const FPart& P = Parts[Next.Pop()];
			for (int32 K = 0; K < 3; ++K)
				for (int32 A = 0; A < P.Size[(K + 1) % 3]; ++A)
					for (int32 B = 0; B < P.Size[(K + 2) % 3]; ++B)
						for (int32 Side : {-1, P.Size[K]})
						{
							FIntVector At = P.At;
							At[K] += Side;
							At[(K + 1) % 3] += A;
							At[(K + 2) % 3] += B;
							if (bInRing)
								At.Y = (At.Y + Around) % Around;
							if (const int32* Other = Taken.Find(At))
								Hold(*Other);
						}
		}
		for (int32 I : Mine)
			if (!Held.Contains(I))
				Problems.Add(Say(Parts[I]) + TEXT(" touches nothing"));
	}

	// a component works only if everything arrives that it needs, and only if somebody gets what it makes
	const TArray<uint8> Lines = Served(Catalogue);
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FComponentType& T = Catalogue.Types[Parts[I].Type];
		if (const uint8 Missing = (T.Needs | T.Gives) & ~Lines[I] & ~Catalogue.Waiting(bStation))
			Problems.Add(Say(Parts[I]) + TEXT(" has no line for ") + MercatorLines::List(Missing));
	}

	// a ship must be pushed through its centre of mass, and a ring must not shake
	for (int32 F = 0; F < Frames.Num(); ++F)
		if (!bStation || F > 0)
			for (const bool bFull : {false, true})
			{
				if (bStation && !bFull)
					continue;  // the stores of a ring are a part of its balance
				const FVector Middle = Balance(Catalogue, F, bFull);
				if (FVector2D(Middle.Y, Middle.Z).Size() > (bStation ? 0.02 : 0.75))
					Problems.Add(FString::Printf(TEXT("frame %d is not in balance: %.2f, %.2f units beside the axis"), F, Middle.Y, Middle.Z));
			}
	return Problems;
}
