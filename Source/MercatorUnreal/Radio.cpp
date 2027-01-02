#include "Radio.h"
#include "AudioDecompress.h"
#include "Decoders/VorbisAudioInfo.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Interfaces/IAudioFormat.h"

FRadio FRadio::Load()
{
	FRadio R;
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Data;
	FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/music.json")));
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
		return R;
	for (const TSharedPtr<FJsonValue>& V : Data)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FAlbum& A = R.Albums.AddDefaulted_GetRef();
		A.Name = O->GetStringField(TEXT("album"));
		for (const TSharedPtr<FJsonValue>& T : O->GetArrayField(TEXT("tracks")))
			A.Tracks.Add({T->AsObject()->GetStringField(TEXT("title")), T->AsObject()->GetStringField(TEXT("file")), T->AsObject()->GetNumberField(TEXT("seconds"))});
	}
	return R;
}

TSharedPtr<const FMusic, ESPMode::ThreadSafe> FMusic::Load(const FString& File)
{
	TArray<uint8> Packed;
	// the decoder of the engine stops the game when a file is no ogg
	if (!FFileHelper::LoadFileToArray(Packed, *(FPaths::ProjectDir() / File), FILEREAD_Silent) || Packed.Num() < 1000 || FMemory::Memcmp(Packed.GetData(), "OggS", 4) != 0)
		return nullptr;
	LoadVorbisLibraries();
	FVorbisAudioInfo Ogg;
	FSoundQualityInfo Kind = {};
	if (!Ogg.ReadCompressedInfo(Packed.GetData(), Packed.Num(), &Kind) || Kind.NumChannels != 1 || Kind.SampleRate == 0)
		return nullptr;
	TSharedRef<FMusic, ESPMode::ThreadSafe> Music = MakeShared<FMusic, ESPMode::ThreadSafe>();
	Music->Rate = Kind.SampleRate;
	Music->Samples.SetNumZeroed(Kind.SampleDataSize / sizeof(int16));
	// not ExpandFile: that never ends when there is less in a file than its head says
	Ogg.ReadCompressedData(reinterpret_cast<uint8*>(Music->Samples.GetData()), false, Music->Samples.Num() * sizeof(int16));
	return Music;
}

TSharedPtr<const FMusic, ESPMode::ThreadSafe> FMusic::Join(const TArray<FPiece>& Pieces)
{
	TSharedRef<FMusic, ESPMode::ThreadSafe> All = MakeShared<FMusic, ESPMode::ThreadSafe>();
	for (const FPiece& P : Pieces)
	{
		const TSharedPtr<const FMusic, ESPMode::ThreadSafe> One = Load(P.File);
		if (!One)
			return nullptr;
		All->Rate = One->Rate;
		const int32 From = FMath::Clamp(FMath::RoundToInt32(P.From * One->Rate), 0, One->Samples.Num()), Num = FMath::Clamp(FMath::RoundToInt32(P.To * One->Rate), From, One->Samples.Num()) - From;
		const int32 At = FMath::RoundToInt32(P.At * One->Rate), Soft = FMath::RoundToInt32(0.004 * One->Rate);  // no click where it is cut
		All->Samples.SetNumZeroed(FMath::Max(All->Samples.Num(), At + Num));
		for (int32 I = 0; I < Num; ++I)
			All->Samples[At + I] = int16(One->Samples[From + I] * FMath::Min(1.0, double(FMath::Min(I, Num - 1 - I)) / Soft));
	}
	return Pieces.IsEmpty() ? nullptr : TSharedPtr<const FMusic, ESPMode::ThreadSafe>(All);
}

/** A filter of second order (RBJ cookbook) that lets only the high or the low sounds through. */
struct FNarrow
{
	double B0, B1, B2, A1, A2, X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;
	FNarrow(double Hertz, double Rate, bool bLow)
	{
		const double W = UE_DOUBLE_TWO_PI * Hertz / Rate, C = FMath::Cos(W), Alpha = FMath::Sin(W) / UE_DOUBLE_SQRT_2, A0 = 1 + Alpha;
		B1 = (bLow ? 1 - C : -1 - C) / A0;
		B0 = B2 = FMath::Abs(B1) / 2;
		A1 = -2 * C / A0;
		A2 = (1 - Alpha) / A0;
	}
	double Step(double X)
	{
		const double Y = B0 * X + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2;
		X2 = X1, X1 = X, Y2 = Y1, Y1 = Y;
		return Y;
	}
};

void FMusic::ThroughRadio(double Strength, bool bStation)
{
	if (Strength <= 0 || Samples.IsEmpty())
		return;
	auto Loudness = [](const TArray<double>& Of) { double Sum = 0; int32 N = 0; for (double V : Of) if (FMath::Abs(V) > 0.01) { Sum += V * V; ++N; } return N ? FMath::Sqrt(Sum / N) : 0.0; };
	if (bStation)
		Samples.AddZeroed(FMath::RoundToInt32(FTalk::Tail * Rate));
	TArray<double> Voice;
	for (int16 V : Samples)
		Voice.Add(V / 32768.0);
	const double Before = Loudness(Voice);
	// the small microphone, the amplifier that is too weak, and the small loudspeaker
	const double Much = Strength * (bStation ? 1.6 : 1.0);  // it is far away
	const double Low = 350 + 200 * Much, High = FMath::Max(1500.0, 3000 - 600 * Much), Push = 1 + 4 * Much;
	FNarrow Cut[] = {{Low, Rate, false}, {Low, Rate, false}, {High, Rate, true}, {High, Rate, true}};
	for (double& V : Voice)
	{
		V = Cut[1].Step(Cut[0].Step(V));
		V = FMath::Tanh(V * Push / FMath::Max(0.01, Before) * 0.3);
		V = Cut[3].Step(Cut[2].Step(V));
	}
	const double After = Loudness(Voice);
	for (double& V : Voice)
		V *= After > 0 ? Before / After : 0;
	if (bStation)
	{
		FRandomStream Chance(Samples.Num());
		FNarrow Air[] = {{500, Rate, false}, {2600, Rate, true}};
		const int32 Off = Voice.Num() - FMath::RoundToInt32(FTalk::Tail * Rate);
		for (int32 I = 0; I < Voice.Num(); ++I)
		{
			const double T = I / Rate, Since = (I - Off) / Rate;
			const double Noise = Air[1].Step(Air[0].Step(Chance.FRandRange(-1.0f, 1.0f)));
			// the click of the key, then the noise of an open channel that crackles a little, and the hiss at the end
			const double Click = T < 0.05 ? 0.35 * FMath::Exp(-T / 0.006) * FMath::Sin(UE_DOUBLE_TWO_PI * 1300 * T) : 0;
			const double Level = Since < 0 ? 0.033 * FMath::Min(1.0, T / 0.02) * (1 + 0.3 * FMath::Sin(T * 23) * FMath::Sin(T * 7.3)) : 0.13 * FMath::Exp(-Since / 0.05);
			Voice[I] += Strength * (Click + Level * Noise);
		}
	}
	for (int32 I = 0; I < Samples.Num(); ++I)
		Samples[I] = int16(FMath::Clamp(Voice[I], -0.99, 0.99) * 32767);
}

static FCriticalSection Door;
static TSharedPtr<const FMusic, ESPMode::ThreadSafe> Given[FLoudspeaker::Channels];

void FLoudspeaker::Give(const TSharedPtr<const FMusic, ESPMode::ThreadSafe>& Music, int32 Channel)
{
	FScopeLock Lock(&Door);
	Given[Channel] = Music;
}

TSharedPtr<const FMusic, ESPMode::ThreadSafe> FLoudspeaker::Take(int32 Channel)
{
	FScopeLock Lock(&Door);
	return Given[FMath::Clamp(Channel, 0, Channels - 1)];
}
