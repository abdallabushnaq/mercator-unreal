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
	for (int32 C = 0; C < int32(ECall::Num); ++C)
	{
		int32 Always = 0;
		for (const FTalkBook::FLine& L : Book.Calls[C].Says)
		{
			Always += L.When.IsEmpty();
			for (TCHAR Letter : FString::Join(L.Parts, TEXT(" ")))
				if (FChar::IsDigit(Letter) || Letter == '|' || Letter == '[')
					AddError("this cannot be spoken: " + FString::Join(L.Parts, TEXT(" ")));
		}
		TestTrue(FString::Printf(TEXT("call %d has several wordings that are always true, %d"), C, Always), Always >= 2);
	}
	TestTrue("somebody can hesitate", Book.Looking.Num() >= 3 && Book.Nervous.Num() >= 3);
	TestEqual("big numbers", FTalkBook::Spell(2300) + TEXT("|") + FTalkBook::Spell(600) + TEXT("|") + FTalkBook::Spell(5000), FString(TEXT("two thousand three hundred|six hundred|five thousand")));
	TestTrue("tons as one says them", FTalkBook::Rounded(2050) == 2100 && FTalkBook::Rounded(2949) == 2900 && FTalkBook::Rounded(4930) == 5000);
	TestEqual("parts become sentences", FTalkBook::Join({TEXT("one container on board."), TEXT("we weigh"), TEXT("Uh, okay."), TEXT("come in!")}), FString(TEXT("One container on board. We weigh Uh, okay. Come in!")));
	TestEqual("marks for the voice", FTalkBook::Join({TEXT("<Uhm> one moment."), TEXT("<sigh> docked at last.")}), FString(TEXT("Uhm, one moment. Docked at last.")));
	const FFacts Empty{0, 20, INDEX_NONE, 8}, Middle{10, 20, 2, 15}, All{20, 20, INDEX_NONE, 23};
	TestTrue("what is said about an empty ship", Empty.Fit(TEXT("empty")) && !Empty.Fit(TEXT("loaded")) && !Empty.Fit(TEXT("half")) && !Empty.Fit(TEXT("mostly")) && Empty.Fit(TEXT("morning")) && Empty.Fit(FString()));
	TestTrue("about one that is half full", Middle.Fit(TEXT("half")) && Middle.Fit(TEXT("loaded")) && Middle.Fit(TEXT("mostly")) && Middle.Fit(TEXT("afternoon")) && !Middle.Fit(TEXT("full")));
	TestTrue("about a full one", All.Fit(TEXT("full")) && !All.Fit(TEXT("half")) && All.Fit(TEXT("evening")) && !All.Fit(TEXT("nonsense")));

	TestEqual("numbers are words", FTalkBook::Spell(7) + FTalkBook::Spell(20) + FTalkBook::Spell(64), FString(TEXT("seventwentysixty-four")));
	TestNotEqual("more ships than words get other names", Book.ShipName(0), Book.ShipName(Book.Ships.Num()));
	TestEqual("no name twice", TSet<FString>(Book.Ships).Num(), Book.Ships.Num());

	FTalk Half;
	Half.Say({ECall::AskDock});
	Half.Step(2);
	Half.Choose({true, true, true, false}, {false, true, false, false});
	TestEqual("words with a voice are taken", Half.Words, 1);
	Half.Say({ECall::AskDock});
	for (const int32 Number = Half.Number; Half.Number == Number;)
		Half.Step(1);
	Half.Choose({true, true, true, false}, {false, true, true, false});
	TestEqual("not the same twice", Half.Words, 2);
	Half.Choose({false, true, false, false}, {false, false, false, false});
	TestEqual("without any voice it is only written, and true", Half.Words, 1);
	const FPiece Piece{TEXT("a.ogg"), 0.1, 1.1};
	Half.Speak({TEXT("Hello,"), TEXT("we weigh"), TEXT("two tons.")}, {&Piece, &Piece, &Piece});
	TestTrue("a short pause after a comma, and hardly any before a number", Half.Pieces.Num() == 3 && Half.Pieces[1].At >= 1.03 && Half.Pieces[1].At <= 1.08 && Half.Pieces[2].At - Half.Pieces[1].At <= 1.031);
	const FPiece Slow{TEXT("a.ogg"), 0.1, 2.1, 0, {FVector2D(1.0, 1.5)}};
	Half.Speak({TEXT("We're docked, Heron.")}, {&Slow});
	TestTrue("a long pause is left out", Half.Pieces.Num() == 2 && FMath::IsNearlyEqual(Half.Pieces[1].At, 0.9) && Half.Pieces[1].From == 1.5 && Half.Pieces[1].To == 2.1);
	Half.Speak({TEXT("Hello,"), TEXT("we weigh")}, {&Piece, nullptr});
	TestTrue("with one part missing nothing is heard, but everything can be read", Half.Pieces.IsEmpty() && Half.Parts.Num() == 2);

	// TakeDock and CallLane are both said by the ship, LaneAnswers by the lane
	FTalk Turns;
	Turns.Say({ECall::TakeDock, ECall::CallLane, ECall::LaneAnswers});
	TArray<double> Gaps;
	for (double Silent = 0; Turns.Number < 3; Turns.Step(0.01))
	{
		if (Turns.bSpeaks && Silent > 0)
			Gaps.Add(Silent);
		Silent = Turns.bSpeaks ? 0 : Silent + 0.01;
	}
	TestTrue("who goes on does not wait for an answer", Gaps.Num() == 2 && FMath::Abs(Gaps[1] - FTalk::Same) < 0.05);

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
	struct FNeeds { int32 Port = 0, Berth = 0; TSet<int32> Counts, Tons, Away, Goods; };
	TMap<FString, FNeeds> Needs;
	TMultiMap<int32, int32> Channels;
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
			// which ship comes where with which load goes to the list of Tools/join_voices.py
			FNeeds& Its = Needs.FindOrAdd(V.Name);
			Its.Port = V.Port;
			Its.Berth = V.Berth;
			if (V.Talk.Call == ECall::AskDock || V.Talk.Call == ECall::AskLeave)
			{
				Its.Counts.Add(V.Talk.Facts.Count);
				if (V.Talk.Facts.Good != INDEX_NONE)
					Its.Goods.Add(V.Talk.Facts.Good);
			}
			if (V.Talk.Call == ECall::AskDock)
				Its.Away.Add(V.Talk.Away);
			if (V.Talk.Call == ECall::DriveOff || V.Talk.Call == ECall::AskLeave)
				// another time it may have a little more or less water
				for (const double More : {-40.0, 0.0, 40.0})
					Its.Tons.Add(FTalkBook::Rounded(V.Body.Mass + More));
			if (I == 1 && !Book.Pieces.IsEmpty())
				Silent += V.Talk.Pieces.IsEmpty();
			if (I == 1)
				UE_LOG(LogTemp, Display, TEXT("TALK %5.0f s, stage %d, %s%s: %s"), Clock, int32(V.Stage), V.Talk.Pieces.IsEmpty() ? TEXT("WITHOUT VOICE ") : TEXT(""), *Traffic.Speaker(V), *Text);
			TestFalse("nothing is left open in: " + Text, Text.Contains(TEXT("{")) || Text.IsEmpty());
			const EStage S = V.Stage;
			if (Text.Contains(TEXT(" tons")))
			{
				++Numbered;
				TestTrue(FString::Printf(TEXT("%s weighs %.0f t: %s"), *V.Name, V.Body.Mass, *Text), FMath::Abs(V.Talk.Tons - V.Body.Mass) <= (V.Talk.Tons < 3000 ? 65 : 265) && Text.ToLower().Contains(FTalkBook::Spell(V.Talk.Tons) + TEXT(" tons")));
			}
			if (Text.Contains(TEXT("containers on board")))
				TestTrue("all its containers are there: " + Text, Text.ToLower().Contains(FTalkBook::Spell(V.Containers()) + TEXT(" containers")));
			if (Text.Contains(TEXT("four zero metres")))
				TestTrue("the height that it flies: " + Text, Text.ToLower().Contains(TEXT("two four zero")) && FTraffic::Higher == 240);
			if (V.Talk.Call == ECall::AskDock)
				TestTrue("so far is it: " + Text, FMath::Abs(FVector::Dist(V.Flight.Position, Traffic.Ports[V.Port].At) / 1000 - V.Talk.Away) <= 0.51);
			Channels.Add(Traffic.Channel(V), V.Port * 100 + V.Berth);
			TestTrue("its own dock: " + Text, Traffic.Ports[V.Port].Berths.IsValidIndex(V.Berth) && (!Text.Contains(TEXT("dock ")) || Text.Contains(TEXT("dock ") + FTalkBook::Spell(V.Berth + 1)) || Text.Contains(TEXT("a dock")) || Text.Contains(TEXT("free dock"))));
			if (V.Talk.Call == ECall::AskLeave)
			{
				++Asked;
				Early += Traffic.HasTugs(V);
			}
			switch (V.Talk.Call)
			{
			case ECall::CallLane: Wrong += S != EStage::Braking; break;
			case ECall::DriveOff: Wrong += S == EStage::Braking; break;
			case ECall::Got: case ECall::ThrustersOff: Wrong += S != EStage::Grabbing && S != EStage::Pulling; break;
			case ECall::Locked: Wrong += S != EStage::Trading; break;
			case ECall::Free: Wrong += S != EStage::Backing && S != EStage::Leaving; break;
			case ECall::AskDrive: case ECall::MayDrive: case ECall::DriveBack: Wrong += S != EStage::Leaving; break;
			case ECall::LaneFree: case ECall::Goodbye: Wrong += S != EStage::Burning; break;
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
	TMap<int32, TSet<int32>> Lanes;
	for (const auto& C : Channels)
		Lanes.FindOrAdd(C.Key).Add(C.Value);
	for (const auto& L : Lanes)
		TestEqual(FString::Printf(TEXT("channel %d belongs to one lane"), L.Key), L.Value.Num(), 1);
	TArray<FString> Visits;
	for (const auto& N : Needs)
	{
		auto List = [](const TSet<int32>& Of) { return FString::JoinBy(Of, TEXT(", "), [](int32 V) { return FString::FromInt(V); }); };
		const FString Goods = FString::JoinBy(N.Value.Goods, TEXT(", "), [&](int32 G) { return TEXT("\"") + Catalogue.Goods[G].Name.ToLower() + TEXT("\""); });
		Visits.Add(FString::Printf(TEXT("{\"ship\": \"%s\", \"port\": \"%s\", \"dock\": %d, \"channel\": %d, \"counts\": [%s], \"tons\": [%s], \"distances\": [%s], \"goods\": [%s]}"), *N.Key, *Traffic.Ports[N.Value.Port].Name, N.Value.Berth + 1,
			Traffic.Ports[N.Value.Port].Channels + N.Value.Berth + 1, *List(N.Value.Counts), *List(N.Value.Tons), *List(N.Value.Away), *Goods));
	}
	FFileHelper::SaveStringToFile(TEXT("[\n") + FString::Join(Visits, TEXT(",\n")) + TEXT("\n]\n"), *(FPaths::ProjectSavedDir() / TEXT("Voices/visits.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return true;
}

#endif
