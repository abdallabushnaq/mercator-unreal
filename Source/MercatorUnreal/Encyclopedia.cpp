#include "Encyclopedia.h"

FEncyclopedia FEncyclopedia::Make(const FCatalogue& Catalogue, const FDesigns& Designs)
{
	FEncyclopedia E;
	E.Catalogue = Catalogue;
	static const TPair<const TCHAR*, const TCHAR*> Groups[] = {{TEXT("structure"), TEXT("Structure")}, {TEXT("drive"), TEXT("Drive and tanks")}, {TEXT("energy"), TEXT("Energy and heat")},
		{TEXT("crew"), TEXT("People")}, {TEXT("control"), TEXT("Control and light")}, {TEXT("cargo"), TEXT("Cargo")}, {TEXT("station"), TEXT("Only on stations")}};
	for (const auto& [Group, Title] : Groups)
	{
		FChapter C{Title, {}};
		for (int32 T = 0; T < Catalogue.Types.Num(); ++T)
			if (Catalogue.Types[T].Group == Group)
				C.Types.Add(T);
		C.Types.Sort([&](int32 A, int32 B) { return Catalogue.Types[A].Name < Catalogue.Types[B].Name; });
		E.Chapters.Add(MoveTemp(C));
	}
	E.Uses.SetNum(Catalogue.Types.Num());
	const FFactory Factory{Catalogue};
	const int32 Connector = Catalogue.Find(TEXT("ring_connector"));
	auto Count = [&](const FAssembly& A, const FString& Name)
	{
		TArray<int32> Number;
		Number.SetNumZeroed(Catalogue.Types.Num());
		for (const FPart& P : A.Parts)
			if (!P.bGone)
				++Number[P.Type];
		for (int32 T = 0; T < Number.Num(); ++T)
			if (Number[T] > 0)
				E.Uses[T].Add({Name, A.bStation, Number[T]});
		if (const FPart* P = E.Ring.Straight ? nullptr : A.Parts.FindByPredicate([&](const FPart& Part) { return Part.Type == Connector; }))
		{
			E.Ring = A.Frames[P->Frame];
			E.Ring.X = 0;
			E.Ring.TurnsPerMinute = 0;
			E.RingPart = *P;
			E.RingPart.Frame = 1;
		}
	};
	for (const FShipPlan& S : Designs.Ships)
		Count(Factory.Ship(S), S.Name);
	for (const FStationPlan& S : Designs.Stations)
		Count(Factory.Station(S), S.Name);
	return E;
}

TArray<int32> FEncyclopedia::Givers(int32 Line) const
{
	TArray<int32> Found;
	for (int32 T = 0; T < Catalogue.Types.Num(); ++T)
		if (Catalogue.Builds(T) && Catalogue.Types[T].Gives >> Line & 1)
			Found.Add(T);
	return Found;
}

TArray<int32> FEncyclopedia::Takers(int32 Line) const
{
	TArray<int32> Found;
	for (int32 T = 0; T < Catalogue.Types.Num(); ++T)
		if (Catalogue.Builds(T) && Catalogue.Types[T].Needs >> Line & 1)
			Found.Add(T);
	return Found;
}

FString FEncyclopedia::Names(const TArray<int32>& Types, int32 Most) const
{
	if (Types.Num() > Most)
		return FString::Printf(TEXT("%d components"), Types.Num());
	TArray<FString> All;
	for (const int32 T : Types)
		All.Add(Catalogue.Types[T].Name.ToLower());
	return FString::Join(All, TEXT(", "));
}

FString FEncyclopedia::Measures(int32 Type) const
{
	const FComponentType& T = Catalogue.Types[Type];
	auto Metres = [](int32 Units) { return FString::Printf(TEXT("%.1f"), Units * MercatorGrid::Metres); };
	return FString::Printf(TEXT("No. %d     %s x %s x %s m     %s t"), T.Number, *Metres(T.Size.X), *Metres(T.Size.Y), *Metres(T.Size.Z), *FString::SanitizeFloat(T.Mass, 0));
}

int32 FEncyclopedia::Beside(int32 Type, int32 Step) const
{
	TArray<int32> All;
	for (const FChapter& C : Chapters)
		All.Append(C.Types);
	const int32 At = All.IndexOfByKey(Type);
	return At == INDEX_NONE ? All[0] : All[(At + Step % All.Num() + All.Num()) % All.Num()];
}

FAssembly FEncyclopedia::Exhibit(int32 Type) const
{
	FAssembly A;
	const FComponentType& T = Catalogue.Types[Type];
	A.Name = T.Name;
	A.bStation = true;
	if (T.Id == TEXT("ring_connector") && Ring.Straight)
	{
		A.Frames.Add(Ring);
		A.Parts.Add(RingPart);
		return A;
	}
	FPart& P = A.Add(Catalogue, *T.Id, FIntVector(-T.Size.X / 2, -T.Size.Y / 2, 0));
	P.Aim = FVector(-0.5, -0.6, -0.45);
	if (T.Id == TEXT("container_tank"))
		P.Good = Catalogue.FindGood(TEXT("Water"));
	if (T.Id == TEXT("container"))
		P.Good = Catalogue.FindGood(TEXT("Electronics"));
	return A;
}
