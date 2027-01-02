#pragma once

#include "CoreMinimal.h"

/** Who talks on the radio: the ship, control of the station, or the one who looks after the lane, the dock and its arm. Every lane has somebody else. */
enum class ESpeaker : uint8 { Ship, Control, Lane };

/** What can be said, in the order of a voyage. The words are in Data/radio.json. */
enum class ECall : uint8 { AskDock, GiveDock, TakeDock, CallLane, LaneAnswers, LaneBack, DriveOff, ComeIn, ComesIn, Got, ThrustersOff, Locked, Docked, AskLeave, MayLeave, ReadyForArm, Free, AskDrive, MayDrive, Goodbye, Num };

/** The names of ships and all sentences, four for every call. */
struct FTalkBook
{
	struct FCall { ESpeaker Who = ESpeaker::Ship; TArray<FString> Says; };
	/** A recorded sentence. Often: with a hesitation, and so often the speaker has one. 0 for the plain one. */
	struct FClip { FString File; double Seconds = 0, Often = 0; };
	/** All takes, by who speaks and what: "Hauler Heron|Thrusters are off. Heron." From Data/voices.json, made by Tools/make_voices.py. */
	TMap<FString, TArray<FClip>> Clips;
	TArray<FString> Ships;
	FCall Calls[int32(ECall::Num)];

	static const FTalkBook& Get();
	/** The word that a ship is called by: every one another, and with a number when there are more ships than words. */
	FString ShipName(int32 Index) const;
	/** 7 is seven: numbers are written as they are spoken. Up to 99. */
	static FString Spell(int32 Number);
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
	/** Which recording is heard, INDEX_NONE for none. */
	int32 Take = INDEX_NONE;
	/** Other words for the call that has just begun, when these have no voice yet but others of its Count wordings do. Not those of last time, if possible. */
	void Reword(int32 Count, TFunctionRef<bool(int32)> HasVoice);
	/** Takes one of these: seldom one with a hesitation, and never twice in a row. What is said lasts as long as the recording. */
	void Record(const TArray<FTalkBook::FClip>* Clips);
	/** The numbers of this conversation, measured at the moment when the ship says them: tons, kilometres to the station, containers. */
	int32 Tons = 0, Away = 0, Load = 0;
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
