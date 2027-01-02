#pragma once

#include "CoreMinimal.h"

/** Who talks on the radio: the ship, control of the station, or the one who looks after the lane, the dock and its arm. Every lane has somebody else. */
enum class ESpeaker : uint8 { Ship, Control, Lane };

/** What can be said, in the order of a voyage. The words are in Data/sentences.md. */
enum class ECall : uint8 { AskDock, GiveDock, TakeDock, CallLane, LaneAnswers, LaneBack, DriveOff, ComeIn, ComesIn, Got, ThrustersOff, Locked, Docked, AskLeave, MayLeave, ReadyForArm, Free, AskDrive, MayDrive, DriveBack, LaneFree, Goodbye, Num };

/** A recorded part of a sentence: somebody speaks From here To there in this file, and in the sentence it begins At. All in seconds. */
struct FPiece
{
	FString File;
	double From = 0, To = 0, At = 0;
	/** What is left out, from where to where: pauses that are too long. */
	TArray<FVector2D> Cuts;
};

/** What is true at the moment when somebody speaks. */
struct FFacts
{
	/** Containers on board, places for them, the good that more than half of them have, and the hour of the day. */
	int32 Count = 0, Places = 0, Good = INDEX_NONE, Hour = 8;
	/** When: a word like "empty" or "morning" from Data/sentences.md. Nothing is always true. Tools/join_voices.py has the same rules. */
	bool Fit(const FString& When) const;
};

/** The names of ships, all sentences, and the recordings of their parts. */
struct FTalkBook
{
	/** A sentence in its parts, with places like {dock}, and when it may be said. */
	struct FLine { FString When; TArray<FString> Parts; };
	struct FCall { ESpeaker Who = ESpeaker::Ship; TArray<FLine> Says; };
	FCall Calls[int32(ECall::Num)];
	/** Hesitations: while somebody looks up a number, and when somebody is nervous. */
	TArray<FString> Looking, Nervous;
	/** By person and words: see Find. From Data/parts.json, made by Tools/join_voices.py. */
	TMap<FString, FPiece> Pieces;
	/** Who speaks for whom, and how often this person hesitates. */
	TMap<FString, FString> People;
	TMap<FString, double> Often;
	TArray<FString> Ships;

	static const FTalkBook& Get();
	/** The recording of this part by this speaker. The sign at its end does not matter. */
	const FPiece* Find(const FString& Speaker, const FString& Part) const;
	/** The word that a ship is called by: every one another, and with a number when there are more ships than words. */
	FString ShipName(int32 Index) const;
	/** 7 is seven, 2300 is two thousand three hundred: numbers as they are spoken. Above 99 only whole hundreds, up to 9900. */
	static FString Spell(int32 Number);
	/** Tons as one says them: to 100, from 3000 on to 500. */
	static int32 Rounded(double Tons);
	/** The parts as one text to read, with capitals where a sentence begins. Of the marks for the voice, <Uhm> can be read and <sigh> cannot. */
	static FString Join(const TArray<FString>& Parts);
};

/**
 * After the rules of aviation (CAP 413) and of harbours (IMO phrases): the ship says who and where it is before it asks, a permission has a word of its own,
 * every permission, height and new frequency is repeated with the name of the ship, and the next permission comes after a report.
 *
 * The conversation of one ship with its station, plain C++ without the engine. Every ship has a frequency for itself, so nobody waits for others.
 * A ship asks early, and does nothing that needs a permission before it has heard the answer: see Heard.
 */
struct FTalk
{
	/** Seconds until somebody answers, at least and at most, and so many letters are spoken in a second. */
	static constexpr double Quick = 1.2, Slow = 2.6, Letters = 15.0;
	/** Seconds until the same one goes on, on another channel. A longer pause sounds as if somebody has to answer. */
	static constexpr double Same = 0.5;

	/** These are said one after the other, after everything that is still to be said. */
	void Say(std::initializer_list<ECall> Calls);
	void Step(double Seconds);
	/** This was said completely on this way out or in. */
	bool Heard(ECall What) const { return Done >> int32(What) & 1; }
	/** A new way out or in begins. */
	void NewLeg() { Done = 0; }
	/** Nobody talks, and nobody is about to. */
	bool IsQuiet() const { return Soon.IsEmpty() && !bSpeaks; }

	/** What is said now, or was said last. Gone: seconds since its beginning. Number counts all calls, so one sees that a new one has begun. */
	bool bSpeaks = false;
	ECall Call = ECall::AskDock;
	int32 Words = 0, Number = 0;
	double Gone = 1000;
	/** What is said, with all numbers, and how it is spoken. Without a voice there are no pieces, it is only written. */
	TArray<FString> Parts;
	TArray<FPiece> Pieces;
	/** Takes one of the sentences for the call that has just begun: one that is true, with a voice if there is any, and not that of last time if there is another. */
	void Choose(const TArray<bool>& True, const TArray<bool>& Voiced);
	/** Somebody who hesitates so often does it now. Never twice in a row. */
	bool Hesitates(double Often);
	/** Speaks these parts. Found are their recordings, with a pause between two of them that fits to the sign; what is said lasts as long as they do. */
	void Speak(const TArray<FString>& Said, const TArray<const FPiece*>& Found, bool bStation = false);
	/** So long one hears only the click and the noise of a station before its first word, and the hiss after its last one. */
	static constexpr double Lead = 0.28, Tail = 0.18;
	/** The numbers of this conversation, measured at the moment when the ship says them: tons, and kilometres to the station. */
	int32 Tons = 0, Away = 0;
	FFacts Facts;
	FRandomStream Chance;

private:
	/** Until the next call begins, or this one ends. */
	double Wait = 0;
	bool bHesitated = false;
	uint32 Done = 0;
	TArray<ECall> Soon;
	/** The last words of every call, so the same ones never come twice in a row. */
	uint8 Used[int32(ECall::Num)] = {};
	int32 LastTime = INDEX_NONE;
};
