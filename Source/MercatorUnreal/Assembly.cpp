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
	for (const TSharedPtr<FJsonValue>& Value : Data->GetArrayField(TEXT("components")))
	{
		const TSharedPtr<FJsonObject> O = Value->AsObject();
		const TArray<TSharedPtr<FJsonValue>>& S = O->GetArrayField(TEXT("size"));
		const TArray<TSharedPtr<FJsonValue>>& C = O->GetArrayField(TEXT("color"));
		FComponentType& T = Result.Types.AddDefaulted_GetRef();
		T.Id = O->GetStringField(TEXT("id"));
		T.Name = O->GetStringField(TEXT("name"));
		T.Group = O->GetStringField(TEXT("group"));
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
	}
	return Result;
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
		N += P.Type == Type;
	return N;
}

TArray<int32> FAssembly::Counts(const FCatalogue& Catalogue) const
{
	TArray<int32> N;
	N.SetNumZeroed(Catalogue.Types.Num());
	for (const FPart& P : Parts)
		++N[P.Type];
	return N;
}

FTransform FAssembly::Place(const FPart& P) const
{
	if (!P.bInRing)
		return FTransform(FQuat::Identity, FVector(P.At) + FVector(P.Size) / 2, FVector(P.Size));
	const FAssemblyFrame& F = Frames[P.Frame];
	const int32 Slot = P.At.Y / Cell;
	const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_TWO_PI * Slot / F.Slots);
	// before it is turned, outwards is Y and around is Z
	const FVector Middle(P.At.X + P.Size.X / 2.0, F.Ceiling + P.At.Z + P.Size.Z / 2.0, P.At.Y - Slot * Cell + P.Size.Y / 2.0 - Cell / 2.0);
	return FTransform(Turn, Turn.RotateVector(Middle), FVector(P.Size.X, P.Size.Z, P.Size.Y));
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
		if (bFull || P.Good == INDEX_NONE)
			Sum += PartMass(Catalogue, P, bFull, Tanks);
	return Sum;
}

FVector FAssembly::Balance(const FCatalogue& Catalogue, int32 Frame, bool bFull) const
{
	const int32 Tanks = Count(Catalogue, TEXT("water_tank"));
	FVector Sum = FVector::ZeroVector;
	double All = 0;
	for (const FPart& P : Parts)
		if (P.Frame == Frame && (bFull || P.Good == INDEX_NONE))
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
		const int32 Around = Frames[P.Frame].Slots * Cell;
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
			const double Angle = UE_DOUBLE_TWO_PI * (P.At.Y / Cell) / F.Slots, End = F.Ceiling - 0.5;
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
		const int32 First = Parts.IndexOfByPredicate([&](const FPart& P) { return (Catalogue.Types[P.Type].Gives & Bit) != 0; });
		if (First == INDEX_NONE)
			continue;
		TArray<int32> Next;
		auto Reach = [&](int32 I)
		{
			if (!(Result[I] & Bit))
			{
				Result[I] |= Bit;
				if (Catalogue.Types[Parts[I].Type].Leads & Bit)
					Next.Add(I);
			}
		};
		for (const int32 I : Together(First))
		{
			Reach(I);
			for (const int32 Other : Touch[I])
				if (Catalogue.Types[Parts[Other].Type].Leads & Bit)
					Reach(Other);
		}
		while (!Next.IsEmpty())
			for (const int32 Other : Touch[Next.Pop()])
				for (const int32 Mate : Together(Other))
					Reach(Mate);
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
		if (Has < Least)
			Problems.Add(FString::Printf(TEXT("%s: %d, but it needs %d"), *T.Name, Has, Least));
	}

	// a frame has two grids: the straight one of hub and spokes, and the one that is bent around the axis
	for (int32 G = 0; G < Frames.Num() * 2; ++G)
	{
		const FAssemblyFrame& F = Frames[G / 2];
		const bool bInRing = G % 2 == 1;
		const int32 Around = F.Slots * Cell;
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
		if (const uint8 Missing = (T.Needs | T.Gives) & ~Lines[I])
			Problems.Add(Say(Parts[I]) + TEXT(" has no line for ") + MercatorLines::List(Missing));
	}

	// a ship must be pushed through its centre of mass, and a ring must not shake
	for (int32 F = 0; F < Frames.Num(); ++F)
		if (!bStation || F > 0)
			for (const bool bFull : {false, true})
			{
				const FVector Middle = Balance(Catalogue, F, bFull);
				if (FVector2D(Middle.Y, Middle.Z).Size() > 0.75)
					Problems.Add(FString::Printf(TEXT("frame %d is not in balance: %.2f, %.2f units beside the axis"), F, Middle.Y, Middle.Z));
			}
	return Problems;
}
