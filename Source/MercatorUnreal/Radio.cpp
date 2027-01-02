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
