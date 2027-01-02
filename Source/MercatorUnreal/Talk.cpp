#include "Talk.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static const TCHAR* const Ids[] = {TEXT("AskDock"), TEXT("GiveDock"), TEXT("TakeDock"), TEXT("CallLane"), TEXT("LaneAnswers"), TEXT("LaneBack"), TEXT("DriveOff"), TEXT("ComeIn"), TEXT("ComesIn"), TEXT("Got"), TEXT("ThrustersOff"),
	TEXT("Locked"), TEXT("Docked"), TEXT("AskLeave"), TEXT("MayLeave"), TEXT("ReadyForArm"), TEXT("Free"), TEXT("AskDrive"), TEXT("MayDrive"), TEXT("Goodbye")};
static_assert(UE_ARRAY_COUNT(Ids) == int32(ECall::Num));

const FTalkBook& FTalkBook::Get()
{
	static const FTalkBook Book = []
	{
		FTalkBook B;
		FString Text;
		TSharedPtr<FJsonObject> Data;
		FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/radio.json")));
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) || !Data)
			return B;
		Data->TryGetStringArrayField(TEXT("ships"), B.Ships);
		for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("calls")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			const FString Id = O->GetStringField(TEXT("id")), Who = O->GetStringField(TEXT("who"));
			for (int32 I = 0; I < int32(ECall::Num); ++I)
				if (Id == Ids[I])
				{
					B.Calls[I].Who = Who == TEXT("ship") ? ESpeaker::Ship : Who == TEXT("control") ? ESpeaker::Control : ESpeaker::Lane;
					O->TryGetStringArrayField(TEXT("says"), B.Calls[I].Says);
				}
		}
		TArray<TSharedPtr<FJsonValue>> Voices;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/voices.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Voices))
			for (const TSharedPtr<FJsonValue>& V : Voices)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				B.Clips.FindOrAdd(O->GetStringField(TEXT("who")) + TEXT("|") + O->GetStringField(TEXT("text"))).Add({O->GetStringField(TEXT("file")), O->GetNumberField(TEXT("seconds")), O->GetNumberField(TEXT("often"))});
			}
		return B;
	}();
	return Book;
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
	if (Number < 0 || Number > 99)
		return FString::FromInt(Number);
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

void FTalk::Reword(int32 Count, TFunctionRef<bool(int32)> HasVoice)
{
	if (HasVoice(Words))
		return;
	TArray<int32> Others;
	for (int32 W = 0; W < Count; ++W)
		if (W != LastTime && HasVoice(W))
			Others.Add(W);
	if (Others.IsEmpty())
		return;
	Words = Others[Chance.RandHelper(Others.Num())];
	Used[int32(Call)] = uint8(Words + 1);
}

void FTalk::Record(const TArray<FTalkBook::FClip>* Clips)
{
	Take = INDEX_NONE;
	const bool bBefore = bHesitated;
	bHesitated = false;
	if (!Clips)
		return;
	TArray<int32> Plain, With;
	for (int32 I = 0; I < Clips->Num(); ++I)
		((*Clips)[I].Often > 0 ? With : Plain).Add(I);
	bHesitated = !With.IsEmpty() && (Plain.IsEmpty() || (!bBefore && Chance.FRand() < (*Clips)[With[0]].Often));
	const TArray<int32>& Of = bHesitated ? With : Plain;
	Take = Of[Chance.RandHelper(Of.Num())];
	Wait = (*Clips)[Take].Seconds;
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
		Wait = Chance.FRandRange(Quick, Slow);
		return;
	}
	Call = Soon[0];
	Soon.RemoveAt(0);
	bSpeaks = true;
	Gone = 0;
	++Number;
	const TArray<FString>& Says = FTalkBook::Get().Calls[int32(Call)].Says;
	uint8& Last = Used[int32(Call)];  // 0: none yet
	LastTime = int32(Last) - 1;
	if (Says.Num() > 1)
	{
		Words = Last == 0 ? Chance.RandHelper(Says.Num()) : (Last - 1 + 1 + Chance.RandHelper(Says.Num() - 1)) % Says.Num();
		Last = uint8(Words + 1);
	}
	else
		Words = 0;
	Wait = Says.IsValidIndex(Words) ? 0.6 + Says[Words].Len() / Letters : 3;
}
