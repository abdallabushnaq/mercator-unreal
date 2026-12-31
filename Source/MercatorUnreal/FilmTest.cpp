#include "Misc/AutomationTest.h"
#include "Film.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFilmTest, "Mercator.Film", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFilmTest::RunTest(const FString&)
{
	FString Json;
	TestTrue("the script is there", FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("Data/film.json"))));
	FFilm Film;
	TestEqual("and nothing is wrong with it", Film.Load(Json), FString());
	TestTrue("about five minutes, a little more is fine (wish of the user)", Film.Seconds() > 60 && Film.Seconds() <= 330);
	AddInfo(FString::Printf(TEXT("%d scenes, %.0f seconds"), Film.Scenes.Num(), Film.Seconds()));

	for (const FFilmScene& C : Film.Scenes)
	{
		// the camera has no kink: its speed changes only a little from one picture to the next
		const double Step = 1.0 / 60;
		double Worst = 0;
		for (double T = Step; T < C.Seconds - Step; T += Step)
		{
			const FFilmView A = C.View(T - Step), B = C.View(T), D = C.View(T + Step);
			Worst = FMath::Max(Worst, FMath::Abs(D.Yaw - 2 * B.Yaw + A.Yaw) + FMath::Abs(D.Pitch - 2 * B.Pitch + A.Pitch) + 100 * FMath::Abs(FMath::Loge(D.Far) - 2 * FMath::Loge(B.Far) + FMath::Loge(A.Far)));
		}
		TestTrue(FString::Printf(TEXT("%s: the camera moves softly, %.3f"), *C.Name, Worst), Worst < 0.05);
	}

	FFilmScene C;
	C.Camera = {{0, FVector::ZeroVector, 100, 0, 30}, {4, FVector(8, 0, 0), 400, 40, 30}, {6, FVector(8, 0, 0), 400, 60, 30}};
	TestEqual("it begins at the first view", C.View(0).Far, 100.0);
	TestTrue("and passes the others", FMath::IsNearlyEqual(C.View(4).Yaw, 40.0, 1e-6) && FMath::IsNearlyEqual(C.View(4).Far, 400.0, 1e-6));
	bool bInside = true;
	for (double T = 0; T <= 7; T += 0.01)
		bInside &= C.View(T).Far < 400.001 && C.View(T).At.X < 8.0001;
	TestTrue("it never swings beyond a view", bInside);
	C.Seconds = 6;
	TestTrue("from black to black", C.Dark(0) == 1 && C.Dark(3) == 0 && C.Dark(6) == 1);
	const FFilmText Text{1, 4, TEXT("A")};
	TestTrue("a text fades in and out", Text.Strength(1) == 0 && Text.Strength(3) == 1 && Text.Strength(5) == 0);
	FFilm Bad;
	TestFalse("a text that nobody can read so fast is a mistake", Bad.Load(TEXT("{\"scenes\":[{\"name\":\"a\",\"look\":\"Town\",\"camera\":[{\"t\":0}],\"texts\":[{\"t\":0,\"for\":1,\"title\":\"This is far too long for one second\"}]}]}")).IsEmpty());
	return true;
}

#endif
