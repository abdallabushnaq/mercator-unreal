#include "Debris.h"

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
	for (int32 I = 0; I < Designs.Stations.Num(); ++I)
	{
		const FAssembly A = Factory.Station(Designs.Stations[I]);
		const FVector At = FTraffic::Place(I, A);
		const FBox Box = A.Bounds();
		Stations.Add(FBox(At + Box.Min * MercatorGrid::Metres, At + Box.Max * MercatorGrid::Metres));
		Around.Add(FDebris::Around(A, At));
		FVector Middle = Stations.Last().GetCenter();
		Top = Middle.Z = At.Z;
		Asteroids.Add(FDebris::Asteroid(Designs.Stations[I], Middle, I));
		const FStone& Stone = Asteroids.Last();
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
	return true;
}

#endif
