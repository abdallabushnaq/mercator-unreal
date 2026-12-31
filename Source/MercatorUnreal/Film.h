#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

/**
 * The script of a film, Data/film.json: scenes with the way of the camera and texts. Without the engine.
 * Lengths in metres, angles in degrees, times in seconds of the film since the scene began.
 */

/** Where the camera is at one moment. At is beside what the scene looks at. */
struct FFilmView
{
	double Time = 0;
	FVector At = FVector::ZeroVector;
	double Far = 100, Yaw = 0, Pitch = 30;
};

struct FFilmText
{
	double From = 0, Seconds = 0;
	FString Title;
	TArray<FString> Lines;
	/** In the middle of the picture and large. */
	bool bCard = false;
	static constexpr double Fade = 0.6;
	/** 0 is invisible, 1 is there. */
	double Strength(double Time) const { return FMath::Clamp(FMath::Min(Time - From, From + Seconds - Time) / Fade, 0.0, 1.0); }
	int32 Letters() const { int32 N = Title.Len(); for (const FString& L : Lines) N += L.Len(); return N; }
};

struct FFilmScene
{
	FString Name;
	double Seconds = 10;
	/** Before it begins, time jumps until this ship is so many seconds in this stage. Less than 0: so long before the stage begins. For a tug: so long after it has started. */
	FString Ship, Stage;
	double After = 0;
	/** A station, a ship, or "tug" for one that carries a container of the ship. */
	FString Look;
	/** Has the list, or the way that is drawn. */
	FString Selected;
	bool bNames = false, bList = false, bWay = false;
	/** Time of the game in one second of the film. */
	double Fast = 1;
	/** Name of the line that is shown: power, water ... */
	FString Line;
	/** The picture comes from black and goes to black in so many seconds. */
	double In = 0.5, Out = 0.5;
	/** The picture is so many stops brighter than in the game. */
	double Stops = 0;
	TArray<FFilmView> Camera;
	/** A mouse pointer: time, and the place as a part of the picture. */
	TArray<FVector> Pointer;
	TArray<FFilmText> Texts;

	/** A soft way through all the views; it does not stop at them. Distances change by factors, like with the wheel of the mouse. */
	FFilmView View(double Time) const
	{
		FFilmView V = Camera[0];
		auto Of = [&](auto Get) { return Soft(Camera.Num(), Time, [&](int32 I) { return Camera[I].Time; }, [&](int32 I) { return double(Get(Camera[I])); }); };
		V.Time = Time;
		V.At.X = Of([](const FFilmView& K) { return K.At.X; });
		V.At.Y = Of([](const FFilmView& K) { return K.At.Y; });
		V.At.Z = Of([](const FFilmView& K) { return K.At.Z; });
		V.Far = FMath::Exp(Of([](const FFilmView& K) { return FMath::Loge(K.Far); }));
		V.Yaw = Of([](const FFilmView& K) { return K.Yaw; });
		V.Pitch = Of([](const FFilmView& K) { return K.Pitch; });
		return V;
	}
	/** The pointer stops at every place. */
	bool PointerAt(double Time, FVector2D& Place) const
	{
		if (Pointer.IsEmpty() || Time < Pointer[0].X)
			return false;
		Place = FVector2D(Pointer.Last().Y, Pointer.Last().Z);
		for (int32 I = 0; I + 1 < Pointer.Num(); ++I)
			if (Time < Pointer[I + 1].X)
			{
				const double Part = FMath::SmoothStep(0.0, 1.0, (Time - Pointer[I].X) / (Pointer[I + 1].X - Pointer[I].X));
				Place = FMath::Lerp(FVector2D(Pointer[I].Y, Pointer[I].Z), FVector2D(Pointer[I + 1].Y, Pointer[I + 1].Z), Part);
				break;
			}
		return true;
	}
	/** How black the picture is. */
	double Dark(double Time) const
	{
		return FMath::Max(In > 0 ? FMath::Clamp(1 - Time / In, 0.0, 1.0) : 0.0, Out > 0 ? FMath::Clamp(1 - (Seconds - Time) / Out, 0.0, 1.0) : 0.0);
	}

private:
	/** Hermite: the slope at a point is the one between its neighbours, but it never swings beyond a point where the way turns back or rests. */
	template <typename FTimes, typename FValues>
	static double Soft(int32 Num, double Time, FTimes T, FValues Y)
	{
		if (Num == 1 || Time <= T(0))
			return Y(0);
		if (Time >= T(Num - 1))
			return Y(Num - 1);
		int32 I = 0;
		while (Time >= T(I + 1))
			++I;
		auto Rise = [&](int32 K) { return (Y(K + 1) - Y(K)) / (T(K + 1) - T(K)); };
		auto Slope = [&](int32 K)
		{
			if (K == 0 || K == Num - 1)
				return K == 0 ? Rise(0) : Rise(Num - 2);
			const double A = Rise(K - 1), B = Rise(K);
			return A * B <= 0 ? 0.0 : 2 * A * B / (A + B);
		};
		const double Long = T(I + 1) - T(I), S = (Time - T(I)) / Long, S2 = S * S, S3 = S2 * S;
		return (2 * S3 - 3 * S2 + 1) * Y(I) + (S3 - 2 * S2 + S) * Long * Slope(I) + (3 * S2 - 2 * S3) * Y(I + 1) + (S3 - S2) * Long * Slope(I + 1);
	}
};

struct FFilm
{
	TArray<FFilmScene> Scenes;
	double Seconds() const { double S = 0; for (const FFilmScene& C : Scenes) S += C.Seconds; return S; }

	/** The stages of a voyage by name, in the order of EStage. */
	static int32 StageOf(const FString& Name)
	{
		static const TCHAR* Names[] = {TEXT("Trading"), TEXT("Waiting"), TEXT("Held"), TEXT("Pushing"), TEXT("Letting"), TEXT("Backing"), TEXT("Leaving"), TEXT("Burning"), TEXT("Away"), TEXT("Braking"), TEXT("Arriving"), TEXT("Berthing"), TEXT("Grabbing"), TEXT("Pulling")};
		for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
			if (Name == Names[I])
				return I;
		return INDEX_NONE;
	}

	/** Returns what is wrong, or nothing. */
	FString Load(const FString& Json)
	{
		TSharedPtr<FJsonObject> Root;
		const auto Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root)
			return TEXT("no JSON: ") + Reader->GetErrorMessage();
		Scenes.Reset();
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!Root->TryGetArrayField(TEXT("scenes"), List))
			return TEXT("no scenes");
		auto Number = [](const FJsonObject& O, const TCHAR* Name, double Else) { double V = Else; O.TryGetNumberField(Name, V); return V; };
		auto Word = [](const FJsonObject& O, const TCHAR* Name) { FString V; O.TryGetStringField(Name, V); return V; };
		auto Yes = [](const FJsonObject& O, const TCHAR* Name) { bool V = false; O.TryGetBoolField(Name, V); return V; };
		auto Array = [](const FJsonObject& O, const TCHAR* Name) { const TArray<TSharedPtr<FJsonValue>>* V = nullptr; return O.TryGetArrayField(Name, V) ? *V : TArray<TSharedPtr<FJsonValue>>(); };
		for (const TSharedPtr<FJsonValue>& One : *List)
		{
			const FJsonObject& O = *One->AsObject();
			FFilmScene& C = Scenes.AddDefaulted_GetRef();
			C.Name = Word(O, TEXT("name"));
			C.Seconds = Number(O, TEXT("seconds"), 10);
			C.Ship = Word(O, TEXT("ship"));
			C.Stage = Word(O, TEXT("stage"));
			C.After = Number(O, TEXT("after"), 0);
			C.Look = Word(O, TEXT("look"));
			C.Selected = Word(O, TEXT("selected"));
			C.bNames = Yes(O, TEXT("names"));
			C.bList = Yes(O, TEXT("list"));
			C.bWay = Yes(O, TEXT("way"));
			C.Fast = Number(O, TEXT("fast"), 1);
			C.Line = Word(O, TEXT("line"));
			C.Stops = Number(O, TEXT("stops"), 0);
			C.In = Number(O, TEXT("in"), 0.5);
			C.Out = Number(O, TEXT("out"), 0.5);
			for (const TSharedPtr<FJsonValue>& V : Array(O, TEXT("camera")))
			{
				const FJsonObject& K = *V->AsObject();
				FFilmView& View = C.Camera.AddDefaulted_GetRef();
				View.Time = Number(K, TEXT("t"), 0);
				View.Far = Number(K, TEXT("far"), 100);
				View.Yaw = Number(K, TEXT("yaw"), 0);
				View.Pitch = Number(K, TEXT("pitch"), 30);
				const TArray<TSharedPtr<FJsonValue>> At = Array(K, TEXT("at"));
				if (At.Num() == 3)
					View.At = FVector(At[0]->AsNumber(), At[1]->AsNumber(), At[2]->AsNumber());
			}
			for (const TSharedPtr<FJsonValue>& V : Array(O, TEXT("pointer")))
				if (const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray(); P.Num() == 3)
					C.Pointer.Add(FVector(P[0]->AsNumber(), P[1]->AsNumber(), P[2]->AsNumber()));
			for (const TSharedPtr<FJsonValue>& V : Array(O, TEXT("texts")))
			{
				const FJsonObject& K = *V->AsObject();
				FFilmText& T = C.Texts.AddDefaulted_GetRef();
				T.From = Number(K, TEXT("t"), 0);
				T.Seconds = Number(K, TEXT("for"), 5);
				T.Title = Word(K, TEXT("title"));
				T.bCard = Yes(K, TEXT("card"));
				for (const TSharedPtr<FJsonValue>& L : Array(K, TEXT("lines")))
					T.Lines.Add(L->AsString());
			}
			if (FString Wrong = C.Name.IsEmpty() ? TEXT("a scene without a name") : Check(C); !Wrong.IsEmpty())
				return C.Name + TEXT(": ") + Wrong;
		}
		return FString();
	}

private:
	static FString Check(const FFilmScene& C)
	{
		if (C.Camera.IsEmpty())
			return TEXT("no camera");
		if (C.Look.IsEmpty())
			return TEXT("looks at nothing");
		if (!C.Stage.IsEmpty() && StageOf(C.Stage) == INDEX_NONE)
			return TEXT("unknown stage ") + C.Stage;
		for (int32 I = 0; I < C.Camera.Num(); ++I)
			if (C.Camera[I].Far <= 0 || C.Camera[I].Time > C.Seconds + 0.01 || (I > 0 && C.Camera[I].Time <= C.Camera[I - 1].Time))
				return FString::Printf(TEXT("camera %d"), I);
		for (int32 I = 0; I < C.Texts.Num(); ++I)
		{
			const FFilmText& T = C.Texts[I];
			if (T.From + T.Seconds > C.Seconds + 0.01)
				return TEXT("the scene ends before the text ") + T.Title;
			if (I > 0 && T.From < C.Texts[I - 1].From + C.Texts[I - 1].Seconds)
				return TEXT("covers the text before it: ") + T.Title;
			if (T.Seconds - T.Fade < T.Letters() / 20.0)
				return FString::Printf(TEXT("too short to read, %.1f s: %s"), T.Letters() / 20.0 + T.Fade, *T.Title);
		}
		return FString();
	}
};
