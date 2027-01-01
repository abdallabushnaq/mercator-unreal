#include "Groan.h"
#include "MetasoundAudioBuffer.h"
#include "MetasoundExecutableOperator.h"
#include "MetasoundFacade.h"
#include "MetasoundNodeRegistrationMacro.h"
#include "MetasoundParamHelper.h"
#include "MetasoundPrimitives.h"
#include "MetasoundTrigger.h"

#define LOCTEXT_NAMESPACE "MercatorGroan"

/** FGroan as a node for a MetaSound: Mercator, Groan. */
namespace Metasound
{
	namespace GroanNames
	{
		METASOUND_PARAM(Start, "Trigger", "Starts a groan.");
		METASOUND_PARAM(Force, "Force", "How loud, 0 to 1.");
		METASOUND_PARAM(Heavy, "Heavy", "How much mass hangs on the metal, 0 to 1.");
		METASOUND_PARAM(Press, "Press", "How hard the metal presses: 0 it sings by itself, 1 it bends.");
		METASOUND_PARAM(Audio, "Audio", "The groan.");
	}

	class FGroanOperator : public TExecutableOperator<FGroanOperator>
	{
	public:
		FGroanOperator(const FBuildOperatorParams& Params, const FTriggerReadRef& InStart, const FFloatReadRef& InForce, const FFloatReadRef& InHeavy, const FFloatReadRef& InPress)
			: Start(InStart), Force(InForce), Heavy(InHeavy), Press(InPress), Audio(FAudioBufferWriteRef::CreateNew(Params.OperatorSettings)), Rate(Params.OperatorSettings.GetSampleRate())
		{
		}

		static const FVertexInterface& DeclareVertexInterface()
		{
			using namespace GroanNames;
			static const FVertexInterface Interface(
				FInputVertexInterface(
					TInputDataVertex<FTrigger>(METASOUND_GET_PARAM_NAME_AND_METADATA(Start)),
					TInputDataVertex<float>(METASOUND_GET_PARAM_NAME_AND_METADATA(Force), 1.0f),
					TInputDataVertex<float>(METASOUND_GET_PARAM_NAME_AND_METADATA(Heavy), 0.0f),
					TInputDataVertex<float>(METASOUND_GET_PARAM_NAME_AND_METADATA(Press), 1.0f)),
				FOutputVertexInterface(TOutputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(Audio))));
			return Interface;
		}

		static const FNodeClassMetadata& GetNodeInfo()
		{
			static const FNodeClassMetadata Info{
				FNodeClassName{"Mercator", "Groan", "Audio"}, 1, 0,
				METASOUND_LOCTEXT("Name", "Groan"), METASOUND_LOCTEXT("About", "Heavy metal under stress."),
				TEXT("mercator"), METASOUND_LOCTEXT("Missing", "This node is part of the game."),
				DeclareVertexInterface(), {METASOUND_LOCTEXT("Group", "Mercator")}, {}, FNodeDisplayStyle()};
			return Info;
		}

		virtual void BindInputs(FInputVertexInterfaceData& Data) override
		{
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(GroanNames::Start), Start);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(GroanNames::Force), Force);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(GroanNames::Heavy), Heavy);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(GroanNames::Press), Press);
		}

		virtual void BindOutputs(FOutputVertexInterfaceData& Data) override { Data.BindReadVertex(METASOUND_GET_PARAM_NAME(GroanNames::Audio), Audio); }

		static TUniquePtr<IOperator> CreateOperator(const FBuildOperatorParams& Params, FBuildResults&)
		{
			const FInputVertexInterfaceData& Data = Params.InputData;
			return MakeUnique<FGroanOperator>(Params,
				Data.GetOrCreateDefaultDataReadReference<FTrigger>(METASOUND_GET_PARAM_NAME(GroanNames::Start), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<float>(METASOUND_GET_PARAM_NAME(GroanNames::Force), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<float>(METASOUND_GET_PARAM_NAME(GroanNames::Heavy), Params.OperatorSettings),
				Data.GetOrCreateDefaultDataReadReference<float>(METASOUND_GET_PARAM_NAME(GroanNames::Press), Params.OperatorSettings));
		}

		void Reset(const IOperator::FResetParams&)
		{
			Audio->Zero();
			for (FGroan& G : Groans)
				G = FGroan();
		}

		void Execute()
		{
			Audio->Zero();
			Start->ExecuteBlock([&](int32 From, int32 To) { Fill(From, To); }, [&](int32 From, int32 To)
			{
				Last = 1 - Last;  // the one before may still fade away
				Groans[Last].Start(FMath::Clamp(*Force, 0.0f, 1.0f), FMath::Clamp(*Heavy, 0.0f, 1.0f), FMath::Clamp(*Press, 0.0f, 1.0f), Rate, FMath::Rand());
				Fill(From, To);
			});
		}

	private:
		void Fill(int32 From, int32 To)
		{
			for (FGroan& G : Groans)
				G.Render(MakeArrayView(Audio->GetData() + From, To - From));
		}

		FTriggerReadRef Start;
		FFloatReadRef Force;
		FFloatReadRef Heavy;
		FFloatReadRef Press;
		FAudioBufferWriteRef Audio;
		double Rate;
		FGroan Groans[2];
		int32 Last = 0;
	};

	using FGroanNode = TNodeFacade<FGroanOperator>;
	METASOUND_REGISTER_NODE(FGroanNode)
}

#undef LOCTEXT_NAMESPACE
