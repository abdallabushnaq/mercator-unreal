#include "Radio.h"
#include "MetasoundAudioBuffer.h"
#include "MetasoundExecutableOperator.h"
#include "MetasoundFacade.h"
#include "MetasoundNodeRegistrationMacro.h"
#include "MetasoundParamHelper.h"
#include "MetasoundPrimitives.h"
#include "MetasoundTrigger.h"

#define LOCTEXT_NAMESPACE "MercatorMusic"

/** The loudspeaker in the cabin as a node for a MetaSound: Mercator, Music. It plays what FLoudspeaker has got from the game. */
namespace Metasound
{
	namespace MusicNames
	{
		METASOUND_PARAM(Start, "Trigger", "Takes the track that the game has given, or none.");
		METASOUND_PARAM(From, "From", "Begins at this second of it.");
		METASOUND_PARAM(Channel, "Channel", "0 is the music, 1 is what is said on the radio.");
		METASOUND_PARAM(Audio, "Audio", "The music.");
	}

	class FMusicOperator : public TExecutableOperator<FMusicOperator>
	{
	public:
		FMusicOperator(const FBuildOperatorParams& Params, const FTriggerReadRef& InStart, const FFloatReadRef& InFrom, const FInt32ReadRef& InChannel)
			: Start(InStart), From(InFrom), Channel(InChannel), Audio(FAudioBufferWriteRef::CreateNew(Params.OperatorSettings)), Rate(Params.OperatorSettings.GetSampleRate())
		{
		}

		static const FVertexInterface& DeclareVertexInterface()
		{
			using namespace MusicNames;
			static const FVertexInterface Interface(
				FInputVertexInterface(
					TInputDataVertex<FTrigger>(METASOUND_GET_PARAM_NAME_AND_METADATA(Start)),
					TInputDataVertex<float>(METASOUND_GET_PARAM_NAME_AND_METADATA(From), 0.0f),
					TInputDataVertex<int32>(METASOUND_GET_PARAM_NAME_AND_METADATA(Channel), 0)),
				FOutputVertexInterface(TOutputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(Audio))));
			return Interface;
		}

		static const FNodeClassMetadata& GetNodeInfo()
		{
			static const FNodeClassMetadata Info{
				FNodeClassName{"Mercator", "Music", "Audio"}, 1, 0,
				METASOUND_LOCTEXT("Name", "Music"), METASOUND_LOCTEXT("About", "The music that the crew hears."),
				TEXT("mercator"), METASOUND_LOCTEXT("Missing", "This node is part of the game."),
				DeclareVertexInterface(), {METASOUND_LOCTEXT("Group", "Mercator")}, {}, FNodeDisplayStyle()};
			return Info;
		}

		virtual void BindInputs(FInputVertexInterfaceData& Data) override
		{
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(MusicNames::Start), Start);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(MusicNames::From), From);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(MusicNames::Channel), Channel);
		}

		virtual void BindOutputs(FOutputVertexInterfaceData& Data) override { Data.BindReadVertex(METASOUND_GET_PARAM_NAME(MusicNames::Audio), Audio); }

		static TUniquePtr<IOperator> CreateOperator(const FBuildOperatorParams& Params, FBuildResults&)
		{
			const FInputVertexInterfaceData& Data = Params.InputData;
			return MakeUnique<FMusicOperator>(Params,
				Data.GetOrCreateDefaultDataReadReference<FTrigger>(METASOUND_GET_PARAM_NAME(MusicNames::Start), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<float>(METASOUND_GET_PARAM_NAME(MusicNames::From), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<int32>(METASOUND_GET_PARAM_NAME(MusicNames::Channel), Params.OperatorSettings));
		}

		void Reset(const IOperator::FResetParams&)
		{
			Audio->Zero();
			Music.Reset();
		}

		void Execute()
		{
			Audio->Zero();
			Start->ExecuteBlock([&](int32 First, int32 Last) { Fill(First, Last); }, [&](int32 First, int32 Last)
			{
				Music = FLoudspeaker::Take(*Channel);
				At = *From;
				Fade = 0;
				Fill(First, Last);
			});
		}

	private:
		void Fill(int32 First, int32 Last)
		{
			if (!Music)
				return;
			float* Out = Audio->GetData();
			for (int32 I = First; I < Last; ++I)
			{
				// from the middle of a track it begins softly, but nobody swallows the first word
				Fade = FMath::Min(1.0, Fade + (*Channel == 0 ? 1.5 : 60.0) / Rate);
				Out[I] = float(Music->At(At) * Fade);
				At += 1 / Rate;
			}
		}

		FTriggerReadRef Start;
		FFloatReadRef From;
		FInt32ReadRef Channel;
		FAudioBufferWriteRef Audio;
		double Rate, At = 0, Fade = 0;
		TSharedPtr<const FMusic, ESPMode::ThreadSafe> Music;
	};

	using FMusicNode = TNodeFacade<FMusicOperator>;
	METASOUND_REGISTER_NODE(FMusicNode)
}

#undef LOCTEXT_NAMESPACE
