#include "Factory.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FResourcesTest, "Mercator.Resources", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Writes Data/bills.json: how many of every component the ships and stations of today have, as the factory builds them.
 * Tools/resources.py calculates with it what they need to be built and to run.
 */
bool FResourcesTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const FFactory Factory{Catalogue};
	TArray<FString> Bills;
	auto Write = [&](const FAssembly& A, const FString& Facts)
	{
		TArray<FString> Parts;
		double Tons = 0;
		const TArray<int32> Counts = A.Counts(Catalogue);
		for (int32 T = 0; T < Counts.Num(); ++T)
			if (Counts[T] > 0)
			{
				Parts.Add(FString::Printf(TEXT("\"%s\": %d"), *Catalogue.Types[T].Id, Counts[T]));
				Tons += Counts[T] * Catalogue.Types[T].Mass;
			}
		TestTrue(A.Name + " weighs something", Tons > 0);
		Bills.Add(FString::Printf(TEXT("\t\t{\"name\": \"%s\", \"station\": %s, %s,\n\t\t \"parts\": {%s}}"),
			*A.Name, A.bStation ? TEXT("true") : TEXT("false"), *Facts, *FString::Join(Parts, TEXT(", "))));
	};
	for (const FShipPlan& S : Designs.Ships)
	{
		const FAssembly A = Factory.Ship(S);
		Write(A, FString::Printf(TEXT("\"people\": %d, \"containers\": %d, \"water\": %.0f"), S.Crew + S.Passengers, S.Containers, A.Water));
	}
	for (const FStationPlan& S : Designs.Stations)
	{
		const FAssembly A = Factory.Station(S);
		Write(A, FString::Printf(TEXT("\"people\": %d, \"food\": %.2f, \"berths\": %d, \"ice\": %s"), S.People, S.Food, S.Berths, S.bIce ? TEXT("true") : TEXT("false")));
	}
	TestEqual("every ship and station has a bill", Bills.Num(), Designs.Ships.Num() + Designs.Stations.Num());
	const FString Text = TEXT("{\n\t\"comment\": \"Written by the test Mercator.Resources, do not change it by hand. What the factory builds from Data/designs.json. water: tons for the drive when the ship is full.\",\n\t\"bills\": [\n")
		+ FString::Join(Bills, TEXT(",\n")) + TEXT("\n\t]\n}\n");
	TestTrue("the bills are written", FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectDir() / TEXT("Data/bills.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	return true;
}

#endif
