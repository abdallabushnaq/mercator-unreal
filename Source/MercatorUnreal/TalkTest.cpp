#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Traffic.h"

#if WITH_DEV_AUTOMATION_TESTS

FTraffic World(const FCatalogue& Catalogue);

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalkTest, "Mercator.Talk", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTalkTest::RunTest(const FString&)
{
	const FTalkBook& Book = FTalkBook::Get();
	for (const FTalkBook::FCall& C : Book.Calls)
	{
		TestTrue("every call has several wordings", C.Says.Num() >= 3);
		for (const FString& Says : C.Says)
			for (TCHAR L : Says)
				if (FChar::IsDigit(L))
					AddError("a number that nobody measured: " + Says);
	}
	TestEqual("numbers are words", FTalkBook::Spell(7) + FTalkBook::Spell(20) + FTalkBook::Spell(64), FString(TEXT("seventwentysixty-four")));
	TestNotEqual("more ships than words get other names", Book.ShipName(0), Book.ShipName(Book.Ships.Num()));
	TestEqual("no name twice", TSet<FString>(Book.Ships).Num(), Book.Ships.Num());

	FTalk Half;
	Half.Words = 1;
	Half.Reword(4, [](int32 W) { return W == 1 || W == 2; });
	TestEqual("words with a voice stay", Half.Words, 1);
	Half.Words = 0;
	Half.Reword(4, [](int32 W) { return W == 2; });
	TestEqual("words without a voice become others that have one", Half.Words, 2);
	Half.Reword(4, [](int32) { return false; });
	TestEqual("without any voice they stay and are only written", Half.Words, 2);

	// a whole voyage of every ship: nothing happens before it was allowed, and the words are true
	const FCatalogue Catalogue = FCatalogue::Load();
	FTraffic Traffic = World(Catalogue);
	TSet<FString> Names;
	for (const FVoyage& V : Traffic.Ships)
		Names.Add(V.Name);
	TestEqual("every ship has its own name", Names.Num(), Traffic.Ships.Num());
	TArray<int32> Numbers;
	TArray<EStage> Before;
	TMap<int32, int32> LastWords;
	for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
	{
		Numbers.Add(0);
		Before.Add(Traffic.Ships[I].Stage);
	}
	double Height = 0;
	int32 Asked = 0, Early = 0;
	int32 Numbered = 0, Silent = 0;
	TSet<FString> Wanted;
	int32 Twice = 0, Together = 0, Wrong = 0, Said = 0;
	// so long that even the slowest ship has said everything once, or it gets no voice for it
	TSet<int32> Calls;
	for (double Clock = 0; Clock < 5400; Clock += FTraffic::Tick)
	{
		Traffic.Advance(FTraffic::Tick);
		int32 Speaking = 0;
		for (int32 I = 0; I < Traffic.Ships.Num(); ++I)
		{
			const FVoyage& V = Traffic.Ships[I];
			Speaking += V.Talk.bSpeaks;
			if (V.Stage != Before[I])
			{
				if (V.Stage == EStage::Held && Before[I] == EStage::Waiting)
					TestTrue(V.Name + " leaves only with permission, and when all tugs are at home", !Traffic.HasTugs(V) && V.Talk.Heard(ECall::MayLeave) && V.Talk.Heard(ECall::ReadyForArm));
				if (V.Stage == EStage::Burning)
					TestTrue(V.Name + " starts its drive only with permission", V.Talk.Heard(ECall::MayDrive));
				if (V.Stage == EStage::Arriving)
					TestTrue(V.Name + " has a dock before it arrives", V.Talk.Heard(ECall::GiveDock) && V.Talk.Heard(ECall::LaneBack));
				if (V.Stage == EStage::Berthing && Before[I] == EStage::Arriving)
					TestTrue(V.Name + " comes to the dock only with permission", V.Talk.Heard(ECall::ComeIn));
				Before[I] = V.Stage;
			}
			// what the ship was told about its height it really does
			if ((V.Stage == EStage::Braking && V.Talk.Heard(ECall::LaneBack)) || (V.Stage == EStage::Arriving && !V.Talk.Heard(ECall::ComeIn)))
				Height = FMath::Max(Height, FMath::Abs(Traffic.AboveLane(V) - FTraffic::Higher));
			if (V.Talk.Number == Numbers[I])
				continue;
			Numbers[I] = V.Talk.Number;
			++Said;
			const int32 Key = I * 100 + int32(V.Talk.Call);
			if (const int32* Last = LastWords.Find(Key); Last && *Last == V.Talk.Words)
				++Twice;
			LastWords.Add(Key, V.Talk.Words);
			Calls.Add(Key);
			const FString Text = Traffic.Words(V);
			// all wordings with the numbers of this moment go to the list of Tools/make_voices.py
			FVoyage Other;
			Other.Port = V.Port; Other.Berth = V.Berth; Other.Name = V.Name; Other.Called = V.Called; Other.Assembly.Name = V.Assembly.Name; Other.Talk = V.Talk;
			for (Other.Talk.Words = 0; Other.Talk.Words < Book.Calls[int32(V.Talk.Call)].Says.Num(); ++Other.Talk.Words)
				Wanted.Add(FString::Printf(TEXT("{\"ship\": \"%s\", \"call\": %d, \"words\": %d, \"who\": \"%s\", \"text\": \"%s\", \"marked\": \"%s\"}"), *V.Name, int32(V.Talk.Call), Other.Talk.Words, *Traffic.Speaker(Other), *Traffic.Words(Other), *Traffic.Marked(Other)));
			if (I == 1 && !Book.Clips.IsEmpty())
				Silent += Traffic.Clip(V) == nullptr;
			if (I == 1)
				UE_LOG(LogTemp, Display, TEXT("TALK %5.0f s, stage %d, %s: %s"), Clock, int32(V.Stage), *Traffic.Speaker(V), *Text);
			TestFalse("nothing is left open in: " + Text, Text.Contains(TEXT("{")));
			const EStage S = V.Stage;
			if (Text.Contains(TEXT("tons")))
			{
				++Numbered;
				TestTrue(FString::Printf(TEXT("%s weighs %.0f t: %s"), *V.Name, V.Body.Mass, *Text), FMath::Abs(V.Talk.Tons - V.Body.Mass) < 15);
			}
			if (V.Talk.Call == ECall::AskLeave || V.Talk.Call == ECall::AskDock)
				TestTrue("all its containers are there: " + Text, V.Talk.Load == V.Containers() && Text.ToLower().Contains(FTalkBook::Spell(V.Containers()) + TEXT(" container")));
			if (V.Talk.Call == ECall::AskDock)
				TestTrue("so far is it: " + Text, FMath::Abs(FVector::Dist(V.Flight.Position, Traffic.Ports[V.Port].At) / 1000 - V.Talk.Away) <= 0.51);
			TestTrue("its own dock: " + Text, Traffic.Ports[V.Port].Berths.IsValidIndex(V.Berth) && (!Text.Contains(TEXT("dock ")) || Text.Contains(TEXT("dock ") + FTalkBook::Spell(V.Berth + 1)) || Text.Contains(TEXT("a dock"))));
			if (V.Talk.Call == ECall::AskLeave)
			{
				++Asked;
				Early += Traffic.HasTugs(V);
			}
			switch (V.Talk.Call)
			{
			case ECall::DriveOff: Wrong += S == EStage::Braking; break;
			case ECall::Got: case ECall::ThrustersOff: Wrong += S != EStage::Grabbing && S != EStage::Pulling; break;
			case ECall::Locked: Wrong += S != EStage::Trading; break;
			case ECall::Free: Wrong += S != EStage::Backing && S != EStage::Leaving; break;
			case ECall::AskDrive: case ECall::MayDrive: case ECall::Goodbye: Wrong += S != EStage::Leaving && !(S == EStage::Burning && V.Talk.Call == ECall::Goodbye); break;
			default: break;
			}
		}
		Together = FMath::Max(Together, Speaking);
	}
	TestTrue(FString::Printf(TEXT("they talk, %d calls in an hour and a half"), Said), Said > 150);
	TestTrue(FString::Printf(TEXT("it stays so high above the lane as it was told, at most %.1f m off"), Height), Height < 10);
	TestEqual("every ship and its partners have said everything once", Calls.Num(), Traffic.Ships.Num() * int32(ECall::Num));
	TestTrue(FString::Printf(TEXT("ships ask to leave while the last tugs fly home, %d of %d"), Early, Asked), Early > Asked / 2);
	TestTrue("the mass was said", Numbered > 20);
	TestEqual("nobody says what is not true at this moment", Wrong, 0);
	TestEqual("nobody repeats the words of last time", Twice, 0);
	TestTrue("several ships talk at once, each on its own frequency", Together > 1);
	TestTrue(FString::Printf(TEXT("Hauler Heron has a voice for everything, %d are missing"), Silent), Silent == 0);
	FFileHelper::SaveStringToFile(TEXT("[\n") + FString::Join(Wanted, TEXT(",\n")) + TEXT("\n]\n"), *(FPaths::ProjectSavedDir() / TEXT("Voices/wanted.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return true;
}

#endif
