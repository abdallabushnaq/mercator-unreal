#include "Strike.h"
#include "MetasoundAudioBuffer.h"
#include "MetasoundExecutableOperator.h"
#include "MetasoundFacade.h"
#include "MetasoundNodeRegistrationMacro.h"
#include "MetasoundParamHelper.h"
#include "MetasoundPrimitives.h"
#include "MetasoundTrigger.h"

#define LOCTEXT_NAMESPACE "MercatorStrike"

/** FStrike as a node for a MetaSound: Mercator, Strike. */
namespace Metasound
{
	namespace StrikeNames
	{
		METASOUND_PARAM(Start, "Trigger", "Starts a blow.");
		METASOUND_PARAM(Force, "Force", "How loud, 0 to 1.");
		METASOUND_PARAM(Kind, "Kind", "0 a container, 1 the claws of an arm.");
		METASOUND_PARAM(Audio, "Audio", "The blow.");
	}

	class FStrikeOperator : public TExecutableOperator<FStrikeOperator>
	{
	public:
		FStrikeOperator(const FBuildOperatorParams& Params, const FTriggerReadRef& InStart, const FFloatReadRef& InForce, const FInt32ReadRef& InKind)
			: Start(InStart), Force(InForce), Kind(InKind), Audio(FAudioBufferWriteRef::CreateNew(Params.OperatorSettings)), Rate(Params.OperatorSettings.GetSampleRate())
		{
		}

		static const FVertexInterface& DeclareVertexInterface()
		{
			using namespace StrikeNames;
			static const FVertexInterface Interface(
				FInputVertexInterface(
					TInputDataVertex<FTrigger>(METASOUND_GET_PARAM_NAME_AND_METADATA(Start)),
					TInputDataVertex<float>(METASOUND_GET_PARAM_NAME_AND_METADATA(Force), 1.0f),
					TInputDataVertex<int32>(METASOUND_GET_PARAM_NAME_AND_METADATA(Kind), 0)),
				FOutputVertexInterface(TOutputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(Audio))));
			return Interface;
		}

		static const FNodeClassMetadata& GetNodeInfo()
		{
			static const FNodeClassMetadata Info{
				FNodeClassName{"Mercator", "Strike", "Audio"}, 1, 0,
				METASOUND_LOCTEXT("Name", "Strike"), METASOUND_LOCTEXT("About", "Something heavy of metal that touches the ship."),
				TEXT("mercator"), METASOUND_LOCTEXT("Missing", "This node is part of the game."),
				DeclareVertexInterface(), {METASOUND_LOCTEXT("Group", "Mercator")}, {}, FNodeDisplayStyle()};
			return Info;
		}

		virtual void BindInputs(FInputVertexInterfaceData& Data) override
		{
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(StrikeNames::Start), Start);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(StrikeNames::Force), Force);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(StrikeNames::Kind), Kind);
		}

		virtual void BindOutputs(FOutputVertexInterfaceData& Data) override { Data.BindReadVertex(METASOUND_GET_PARAM_NAME(StrikeNames::Audio), Audio); }

		static TUniquePtr<IOperator> CreateOperator(const FBuildOperatorParams& Params, FBuildResults&)
		{
			const FInputVertexInterfaceData& Data = Params.InputData;
			return MakeUnique<FStrikeOperator>(Params,
				Data.GetOrCreateDefaultDataReadReference<FTrigger>(METASOUND_GET_PARAM_NAME(StrikeNames::Start), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<float>(METASOUND_GET_PARAM_NAME(StrikeNames::Force), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<int32>(METASOUND_GET_PARAM_NAME(StrikeNames::Kind), Params.OperatorSettings));
		}

		void Reset(const IOperator::FResetParams&)
		{
			Audio->Zero();
			for (FStrike& G : Strikes)
				G = FStrike();
		}

		void Execute()
		{
			Audio->Zero();
			Start->ExecuteBlock([&](int32 From, int32 To) { Fill(From, To); }, [&](int32 From, int32 To)
			{
				Last = 1 - Last;  // the one before may still fade away
				Strikes[Last].Start(*Kind == 1 ? FStrike::Claws : FStrike::Box, FMath::Clamp(*Force, 0.0f, 1.0f), -1, Rate, FMath::Rand());
				Fill(From, To);
			});
		}

	private:
		void Fill(int32 From, int32 To)
		{
			for (FStrike& G : Strikes)
				G.Render(MakeArrayView(Audio->GetData() + From, To - From));
		}

		FTriggerReadRef Start;
		FFloatReadRef Force;
		FInt32ReadRef Kind;
		FAudioBufferWriteRef Audio;
		double Rate;
		FStrike Strikes[2];
		int32 Last = 0;
	};

	using FStrikeNode = TNodeFacade<FStrikeOperator>;
	METASOUND_REGISTER_NODE(FStrikeNode)
}

#undef LOCTEXT_NAMESPACE
