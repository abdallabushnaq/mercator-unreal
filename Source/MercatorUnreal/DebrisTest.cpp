#include "Debris.h"

#include "Internationalization/Regex.h"
#include "Misc/AutomationTest.h"
#include "Traffic.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDebrisTest, "Mercator.Debris", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDebrisTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	TArray<FStone> Asteroids;
	TArray<FBox> Stations, Around;
	double Top = 0;
	FTraffic Traffic;
	Traffic.Catalogue = &Catalogue;
	for (int32 I = 0; I < Designs.Stations.Num(); ++I)
	{
		const FAssembly A = Factory.Station(Designs.Stations[I]);
		const FVector At = FTraffic::Place(I, A);
		const FBox Box = A.Bounds();
		Stations.Add(FBox(At + Box.Min * MercatorGrid::Metres, At + Box.Max * MercatorGrid::Metres));
		Around.Add(FDebris::Around(A, At));
		Traffic.AddPort(Designs.Stations[I], A, At, 150);
		FVector Middle = Stations.Last().GetCenter();
		Top = Middle.Z = At.Z;
		Asteroids.Add(FDebris::Asteroid(Designs.Stations[I], Middle, I));
		const FStone& Stone = Asteroids.Last();
		const FString& Name = Designs.Stations[I].AsteroidName;
		int32 Same = 0;
		for (const FStationPlan& Other : Designs.Stations)
			Same += Other.AsteroidName == Name;
		TestEqual(Name + " is the name of one asteroid", Same, 1);
		FRegexMatcher Designation(FRegexPattern(TEXT("^2[123][0-9][0-9] [A-HJ-Y][A-HJ-Z][0-9]*$")), Name);
		TestTrue(Name + " is a designation", Designation.FindNext());
		TestTrue(Designs.Stations[I].Name + " floats free above its asteroid", Stations.Last().Min.Z > Stone.At.Z + Stone.Size * FDebris::Reach + 100);
		const double Hours = FDebris::HoursAround(Stone.Size, At.Z - Stone.At.Z);
		TestTrue(FString::Printf(TEXT("%s goes around it once in %.1f hours"), *Designs.Stations[I].Name, Hours), Hours > 2 && Hours < 12);
		UE_LOG(LogTemp, Display, TEXT("DEBRIS: %s, asteroid of %.0f m, one way around in %.1f hours"), *Designs.Stations[I].Name, Stone.Size, Hours);
	}
	for (int32 I = 0; I < Asteroids.Num(); ++I)
		for (int32 K = 0; K < I; ++K)
			TestTrue("two asteroids do not touch", FVector::Dist(Asteroids[I].At, Asteroids[K].At) > (Asteroids[I].Size + Asteroids[K].Size) * FDebris::Reach);

	const TArray<FStone> Stones = FDebris::Scatter(Asteroids, Around, Top, FDebris::Many, 7);
	TestEqual("so many stones", Stones.Num(), FDebris::Many);
	bool bHigh = false, bInside = false, bHits = false;
	double Biggest = 0;
	for (const FStone& S : Stones)
	{
		Biggest = FMath::Max(Biggest, S.Size);
		bHigh |= S.At.Z + S.Size > Top - FDebris::Clear;
		for (const FStone& A : Asteroids)
			bInside |= FVector::Dist(S.At, A.At) < A.Size * FDebris::Reach;
		for (const FBox& B : Stations)
			bHits |= B.ComputeSquaredDistanceToPoint(S.At) < FMath::Square(S.Size);
	}
	TestFalse("no stone floats where ships fly", bHigh);
	TestFalse("no stone is inside of an asteroid", bInside);
	TestFalse("no stone hits a station", bHits);
	TestTrue("some of them are small asteroids", Biggest > 60);
	const TArray<FStone> Again = FDebris::Scatter(Asteroids, Around, Top, FDebris::Many, 7);
	TestTrue("they are always at the same places", Again.Last().At == Stones.Last().At);

	// they move, but never to where they may not be
	TArray<FStone> Moving = Stones;
	FDebris::Stir(Moving, Asteroids, Around, Top, 7);
	int32 Wrong = 0, Fast = 0, Still = 0;
	for (const FStone& S : Moving)
	{
		for (int32 T = 0; T < 12; ++T)
		{
			const FVector P = S.Where(S.Period * T / 12);
			Wrong += P.Z + S.Size > Top - FDebris::Clear + 0.01;
			for (const FStone& A : Asteroids)
				Wrong += FVector::Dist(P, A.At) < A.Size * FDebris::Reach - 0.01;
			for (const FBox& B : Around)
				Wrong += B.ComputeSquaredDistanceToPoint(P) < FMath::Square(S.Size - 0.01);
		}
		Fast += FVector::Dist(S.Where(0), S.Where(1)) > 2.0;
		Still += S.Strays() < 5;
	}
	TestEqual("no moving stone comes too close", Wrong, 0);
	TestEqual("none is faster than 2 m/s", Fast, 0);
	TestTrue(FString::Printf(TEXT("nearly all of them move, %d do not"), Still), Still < Moving.Num() / 10);

	// the same sun as in Tools/build_yard.py
	const FVector ToSun = -FRotator(-38, 112, 0).Vector();
	const TArray<FStone> Upper = FDebris::Sunward(Asteroids, Around, ToSun, Top, 9);
	TestEqual("stones towards the sun", Upper.Num(), Around.Num() * FDebris::Shadows);
	int32 Low = 0;
	TArray<int32> Dark;
	Dark.SetNumZeroed(Around.Num());
	for (const FStone& S : Upper)
		for (int32 T = 0; T < 60; ++T)
		{
			const FVector P = S.Where(T * 10);
			Low += P.Z - S.Size < Top + FDebris::High - 0.01;
			for (int32 I = 0; I < Stations.Num(); ++I)
			{
				Low += Around[I].ComputeSquaredDistanceToPoint(P) < FMath::Square(100.0);
				Dark[I] += FMath::LineBoxIntersection(Stations[I], P, P - ToSun * 3000, -ToSun * 3000);
			}
		}
	TestEqual("none comes down to ships and stations", Low, 0);
	double Highest = 0;
	for (const auto& Port : Traffic.Ports)
		for (const auto& Berth : Port.Berths)
			Highest = FMath::Max(Highest, FTraffic::Higher + Berth.Up);
	TestTrue(FString::Printf(TEXT("ships arrive %.0f m above the docks, below the stones"), Highest), Highest + 60 < FDebris::High);
	for (int32 I = 0; I < Dark.Num(); ++I)
		TestTrue(FString::Printf(TEXT("%s gets shadows, %.1f at a time"), *Designs.Stations[I].Name, Dark[I] / 60.0), Dark[I] > 60);

	int32 Faster = 0;
	for (const FStone& S : Upper)
		for (int32 T = 0; T < 60; ++T)
			Faster += FVector::Dist(S.Where(T * 10), S.Where(T * 10 + 0.1)) > S.Fastest() * 0.1;
	TestEqual("no stone is faster than it says", Faster, 0);

	const FVector Focus(0, 0, Top), Eye = Focus + FVector(-300, -500, 800);
	TestEqual("a stone in front of a station is hidden", FDebris::Seen((Eye + Focus) / 2, 30, Eye, Focus), 0.0);
	TestEqual("one behind it is not", FDebris::Seen(Focus * 2 - Eye, 30, Eye, Focus), 1.0);
	TestEqual("one far to the side is not", FDebris::Seen((Eye + Focus) / 2 + FVector(900, 0, 0), 30, Eye, Focus), 1.0);
	return true;
}

#endif
