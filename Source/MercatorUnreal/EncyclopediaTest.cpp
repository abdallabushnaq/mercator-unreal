#include "Encyclopedia.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncyclopediaTest, "Mercator.Encyclopedia", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEncyclopediaTest::RunTest(const FString&)
{
	const FCatalogue Catalogue = FCatalogue::Load();
	const FDesigns Designs = FDesigns::Load();
	const double Began = FPlatformTime::Seconds();
	const FEncyclopedia E = FEncyclopedia::Make(Catalogue, Designs);
	AddInfo(FString::Printf(TEXT("ENCYCLOPEDIA made in %.0f ms"), (FPlatformTime::Seconds() - Began) * 1000));

	// everything is in the list once, and every one is described
	TArray<int32> Listed;
	for (const FEncyclopedia::FChapter& C : E.Chapters)
	{
		TestTrue(C.Title + " is not empty", C.Types.Num() > 0);
		Listed.Append(C.Types);
	}
	TestEqual("every component is in the list once", Listed.Num(), Catalogue.Types.Num());
	TestEqual("and none twice", TSet<int32>(Listed).Num(), Catalogue.Types.Num());
	for (int32 T = 0; T < Catalogue.Types.Num(); ++T)
	{
		const FComponentType& C = Catalogue.Types[T];
		TestTrue(C.Name + " has a description", C.About.Len() > 10 && C.About.EndsWith(TEXT(".")));
		const FAssembly A = E.Exhibit(T);
		TestTrue(C.Name + " can be shown alone", A.Parts.Num() == 1 && A.Parts[0].Type == T && A.Bounds().IsValid);
		if (!Catalogue.Builds(T))
			TestEqual(C.Name + " waits, so nobody uses it", E.Uses[T].Num(), 0);
		else if (E.Uses[T].IsEmpty())
			AddInfo(TEXT("UNUSED ") + C.Name);
	}

	// the numbers are those of the real ships
	const FFactory Factory{Catalogue};
	auto Used = [&](const TCHAR* Id, const FString& By)
	{
		const FEncyclopedia::FUse* U = E.Uses[Catalogue.Find(Id)].FindByPredicate([&](const FEncyclopedia::FUse& Use) { return Use.Name == By; });
		return U ? U->Count : 0;
	};
	for (const FShipPlan& S : Designs.Ships)
	{
		const FAssembly Ship = Factory.Ship(S);
		TestEqual(S.Name + " has its engines", Used(TEXT("drive_engine"), S.Name), Ship.Count(Catalogue, TEXT("drive_engine")));
		TestTrue(S.Name + " has an engine and no greenhouse", Used(TEXT("drive_engine"), S.Name) > 0 && Used(TEXT("greenhouse"), S.Name) == 0);
		TestEqual(S.Name + " has one bridge", Used(TEXT("bridge"), S.Name), 1);
	}
	TestEqual("a station has no drive", Used(TEXT("drive_engine"), TEXT("Halden")), 0);
	TestTrue("Halden grows food", Used(TEXT("greenhouse"), TEXT("Halden")) > 0);

	// who gives what
	const int32 Fuel = 3;
	TestEqual("line 3 is fuel", FString(MercatorLines::Names[Fuel]), FString(TEXT("fuel")));
	TestEqual("fuel comes from the fuel tank", E.Names(E.Givers(Fuel), 5), FString(TEXT("fuel tank")));
	TestTrue("the reactor takes it", E.Takers(Fuel).Contains(Catalogue.Find(TEXT("reactor"))));
	TestEqual("too many names become a number", E.Names(E.Takers(0), 2), FString::Printf(TEXT("%d components"), E.Takers(0).Num()));
	TestEqual("measures of a container", E.Measures(Catalogue.Find(TEXT("container"))), FString(TEXT("No. 48     5.5 x 5.5 x 5.5 m     5 t")));

	// through the list with the keys
	TestEqual("one on and one back", E.Beside(E.Beside(Listed[5], 1), -1), Listed[5]);
	TestEqual("before the first is the last", E.Beside(Listed[0], -1), Listed.Last());
	TestEqual("after the last is the first", E.Beside(Listed.Last(), 1), Listed[0]);

	// the turntable
	FTurntable Table;
	const double Yaw = Table.Yaw;
	Table.Tick(1);
	TestTrue("it turns by itself", Table.Yaw > Yaw);
	Table.Turn(30, 500);
	Table.Zoom(100);
	const double Wanted = Table.WantedYaw;
	for (int32 I = 0; I < 300; ++I)
		Table.Tick(0.016);
	TestTrue("until somebody turns it", FMath::IsNearlyEqual(Table.Yaw, Wanted, 0.1) && Table.WantedYaw == Wanted);
	TestTrue("never over the top, never into it", FMath::IsNearlyEqual(Table.Pitch, FTurntable::Steepest, 0.1) && FMath::IsNearlyEqual(Table.Away, FTurntable::Nearest, 0.01));
	TestTrue("the camera is outside of the thing", FTurntable().Eye(100, 30).Size() * 0.999 > 100);
	return true;
}

#endif
