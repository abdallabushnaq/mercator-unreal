#include "Talk.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static const TCHAR* const Ids[] = {TEXT("AskDock"), TEXT("GiveDock"), TEXT("TakeDock"), TEXT("CallLane"), TEXT("LaneAnswers"), TEXT("LaneBack"), TEXT("DriveOff"), TEXT("ComeIn"), TEXT("ComesIn"), TEXT("Got"), TEXT("ThrustersOff"),
	TEXT("Locked"), TEXT("Docked"), TEXT("AskLeave"), TEXT("MayLeave"), TEXT("ReadyForArm"), TEXT("Free"), TEXT("AskDrive"), TEXT("MayDrive"), TEXT("DriveBack"), TEXT("LaneFree"), TEXT("Goodbye")};
static_assert(UE_ARRAY_COUNT(Ids) == int32(ECall::Num));

bool FFacts::Fit(const FString& When) const
{
	return When.IsEmpty() || (When == TEXT("empty") && Count == 0) || (When == TEXT("loaded") && Count > 0) || (When == TEXT("half") && Count > 0 && Count * 3 >= Places && Count * 3 <= Places * 2)
		|| (When == TEXT("full") && Count == Places) || (When == TEXT("mostly") && Good != INDEX_NONE) || (When == TEXT("morning") && Hour >= 5 && Hour < 12) || (When == TEXT("afternoon") && Hour >= 12 && Hour < 18)
		|| (When == TEXT("evening") && (Hour >= 18 || Hour < 5));
}

static ESpeaker WhoSays(ECall Call)
{
	switch (Call)
	{
	case ECall::GiveDock: return ESpeaker::Control;
	case ECall::LaneAnswers: case ECall::ComeIn: case ECall::Got: case ECall::Locked: case ECall::MayLeave: case ECall::Free: case ECall::MayDrive: case ECall::Goodbye: return ESpeaker::Lane;
	default: return ESpeaker::Ship;
	}
}

/** Without the signs at both ends, in small letters: the same recording for the same words. */
static FString KeyOf(const FString& Who, const FString& Part)
{
	auto IsSign = [](TCHAR C) { return C == ' ' || C == '.' || C == ',' || C == '!' || C == '?'; };
	int32 From = 0, To = Part.Len();
	while (From < To && IsSign(Part[From]))
		++From;
	while (To > From && IsSign(Part[To - 1]))
		--To;
	return Who + TEXT("|") + Part.Mid(From, To - From).ToLower();
}

/** Lines like "- [full] Hello! | We're {me}." below "## AskDock: ..." */
static void ReadSentences(FTalkBook& B, const FString& Text)
{
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	FTalkBook::FCall* Call = nullptr;
	TArray<FString>* Hesitations = nullptr;
	for (FString& L : Lines)
	{
		L.TrimStartAndEndInline();
		if (L.StartsWith(TEXT("## ")))
		{
			FString Name = L.Mid(3), Rest;
			L.Mid(3).Split(TEXT(":"), &Name, &Rest);
			Call = nullptr;
			Hesitations = Name == TEXT("Hesitations") ? &B.Looking : nullptr;
			for (int32 I = 0; I < int32(ECall::Num); ++I)
				if (Name == Ids[I])
					Call = &B.Calls[I];
		}
		else if (Hesitations && L.StartsWith(TEXT("At the beginning")))
			Hesitations = &B.Nervous;
		else if (Hesitations && L.StartsWith(TEXT("- ")))
			Hesitations->Add(L.Mid(2));
		else if (Call && L.StartsWith(TEXT("- ")))
		{
			FTalkBook::FLine& Line = Call->Says.AddDefaulted_GetRef();
			FString Said = L.Mid(2), Rest;
			if (Said.StartsWith(TEXT("[")) && Said.Mid(1).Split(TEXT("] "), &Line.When, &Rest))
				Said = Rest;
			Said.ParseIntoArray(Line.Parts, TEXT(" | "));
		}
	}
}

const FTalkBook& FTalkBook::Get()
{
	static const FTalkBook Book = []
	{
		FTalkBook B;
		for (int32 I = 0; I < int32(ECall::Num); ++I)
			B.Calls[I].Who = WhoSays(ECall(I));
		auto Read = [](const TCHAR* File) { FString Text; FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / File)); return Text; };
		ReadSentences(B, Read(TEXT("Data/sentences.md")));
		TSharedPtr<FJsonObject> Data;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Read(TEXT("Data/radio.json"))), Data) && Data)
			Data->TryGetStringArrayField(TEXT("ships"), B.Ships);
		TSharedPtr<FJsonObject> People;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Read(TEXT("Data/people.json"))), People) && People)
		{
			for (const auto& Cast : People->GetObjectField(TEXT("cast"))->Values)
				B.People.Add(FString(Cast.Key), Cast.Value->AsString());
			for (const TSharedPtr<FJsonValue>& P : People->GetArrayField(TEXT("people")))
				B.Often.Add(P->AsObject()->GetStringField(TEXT("id")), P->AsObject()->GetNumberField(TEXT("often")));
		}
		TArray<TSharedPtr<FJsonValue>> Voices;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Read(TEXT("Data/parts.json"))), Voices))
			for (const TSharedPtr<FJsonValue>& V : Voices)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				FPiece& P = B.Pieces.Add(KeyOf(O->GetStringField(TEXT("person")), O->GetStringField(TEXT("text"))), {O->GetStringField(TEXT("file")), O->GetNumberField(TEXT("from")), O->GetNumberField(TEXT("to"))});
				const TArray<TSharedPtr<FJsonValue>>* Cuts = nullptr;
				if (O->TryGetArrayField(TEXT("cuts"), Cuts))
					for (const TSharedPtr<FJsonValue>& C : *Cuts)
						P.Cuts.Add({C->AsArray()[0]->AsNumber(), C->AsArray()[1]->AsNumber()});
			}
		return B;
	}();
	return Book;
}

const FPiece* FTalkBook::Find(const FString& Speaker, const FString& Part) const
{
	const FString* Person = People.Find(Speaker);
	return Person ? Pieces.Find(KeyOf(*Person, Part)) : nullptr;
}

int32 FTalkBook::Rounded(double Tons)
{
	const int32 Step = Tons < 3000 ? 100 : 500;
	return FMath::FloorToInt32(Tons / Step + 0.5) * Step;
}

FString FTalkBook::Join(const TArray<FString>& Parts)
{
	FString All;
	for (const FString& Part : Parts)
	{
		const FString P = Part.Replace(TEXT("<Uhm> "), TEXT("Uhm, ")).Replace(TEXT("<sigh> "), TEXT(""));
		const bool bBegins = All.IsEmpty() || FString(TEXT(".!?")).Contains(All.Right(1));
		All += (All.IsEmpty() ? TEXT("") : TEXT(" ")) + (bBegins ? P.Left(1).ToUpper() + P.Mid(1) : P);
	}
	return All;
}

FString FTalkBook::ShipName(int32 Index) const
{
	if (Ships.IsEmpty())
		return FString::FromInt(Index + 1);
	const int32 Round = Index / Ships.Num();
	return Ships[Index % Ships.Num()] + (Round ? TEXT(" ") + Spell(Round + 1) : FString());
}

FString FTalkBook::Spell(int32 Number)
{
	static const TCHAR* const Small[] = {TEXT("no"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten"), TEXT("eleven"), TEXT("twelve"),
		TEXT("thirteen"), TEXT("fourteen"), TEXT("fifteen"), TEXT("sixteen"), TEXT("seventeen"), TEXT("eighteen"), TEXT("nineteen")};
	static const TCHAR* const Tens[] = {TEXT("twenty"), TEXT("thirty"), TEXT("forty"), TEXT("fifty"), TEXT("sixty"), TEXT("seventy"), TEXT("eighty"), TEXT("ninety")};
	if (Number < 0 || Number > 9900 || (Number > 99 && Number % 100))
		return FString::FromInt(Number);
	if (Number > 99)
		return (Number >= 1000 ? FString(Small[Number / 1000]) + TEXT(" thousand") : FString()) + (Number >= 1000 && Number / 100 % 10 ? TEXT(" ") : TEXT("")) + (Number / 100 % 10 ? FString(Small[Number / 100 % 10]) + TEXT(" hundred") : FString());
	if (Number < 20)
		return Small[Number];
	return FString(Tens[Number / 10 - 2]) + (Number % 10 ? FString(TEXT("-")) + Small[Number % 10] : FString());
}

void FTalk::Say(std::initializer_list<ECall> Calls)
{
	if (IsQuiet())
		Wait = 1;
	for (ECall C : Calls)
		Soon.Add(C);
}

void FTalk::Choose(const TArray<bool>& True, const TArray<bool>& Voiced)
{
	TArray<int32> Best;
	int32 Most = 0;
	for (int32 W = 0; W < True.Num(); ++W)
	{
		const int32 Worth = !True[W] ? 0 : 1 + 2 * Voiced[W] + (W != LastTime);
		if (Worth > Most)
			Best.Reset();
		Most = FMath::Max(Most, Worth);
		if (Worth && Worth == Most)
			Best.Add(W);
	}
	Words = Best.IsEmpty() ? 0 : Best[Chance.RandHelper(Best.Num())];
	Used[int32(Call)] = uint8(Words + 1);
}

bool FTalk::Hesitates(double Often)
{
	bHesitated = !bHesitated && Chance.FRand() < Often;
	return bHesitated;
}

void FTalk::Speak(const TArray<FString>& Said, const TArray<const FPiece*>& Found, bool bStation)
{
	Parts = Said;
	Pieces.Reset();
	Wait = 0.6 + FTalkBook::Join(Parts).Len() / Letters;
	if (Parts.IsEmpty() || Found.Num() != Parts.Num() || Found.Contains(nullptr))
		return;
	double At = bStation ? Lead : 0;
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		double From = Found[I]->From;
		auto Add = [&](double To)
		{
			Pieces.Add({Found[I]->File, From, To, At});
			At += To - From;
		};
		for (const FVector2D& Cut : Found[I]->Cuts)
		{
			Add(Cut.X);
			From = Cut.Y;
		}
		Add(Found[I]->To);
		// these are tried with the ears of the user, Tools/join_voices.py has the same
		const TCHAR Sign = Parts[I][Parts[I].Len() - 1];
		At += (Sign == ',' ? Chance.FRandRange(0.03, 0.08) : FChar::IsAlpha(Sign) ? Chance.FRandRange(0.0, 0.03) : Chance.FRandRange(0.16, 0.26));
	}
	Wait = At + (bStation ? Tail : 0);
}

void FTalk::Step(double Seconds)
{
	Gone += Seconds;
	if (IsQuiet() || (Wait -= Seconds) > 0)
		return;
	if (bSpeaks)
	{
		bSpeaks = false;
		Done |= 1u << int32(Call);
		const FTalkBook& Book = FTalkBook::Get();
		Wait = !Soon.IsEmpty() && Book.Calls[int32(Soon[0])].Who == Book.Calls[int32(Call)].Who ? Same : Chance.FRandRange(Quick, Slow);
		return;
	}
	Call = Soon[0];
	Soon.RemoveAt(0);
	bSpeaks = true;
	Gone = 0;
	++Number;
	LastTime = int32(Used[int32(Call)]) - 1;  // 0: none yet
	Parts.Reset();
	Pieces.Reset();
	Wait = 3;  // who has begun this conversation chooses the words: Choose and Speak
}
