#include "ShipRoom.h"
#include "MetasoundAudioBuffer.h"
#include "MetasoundExecutableOperator.h"
#include "MetasoundFacade.h"
#include "MetasoundNodeRegistrationMacro.h"
#include "MetasoundParamHelper.h"

#define LOCTEXT_NAMESPACE "MercatorRoom"

/** FShipRoom as a node for a MetaSound: Mercator, Room. */
namespace Metasound
{
	namespace RoomNames
	{
		METASOUND_PARAM(In, "In", "What sounds in the ship.");
		METASOUND_PARAM(Left, "Left", "What comes back from the walls to the left ear.");
		METASOUND_PARAM(Right, "Right", "What comes back from the walls to the right ear.");
	}

	class FRoomOperator : public TExecutableOperator<FRoomOperator>
	{
	public:
		FRoomOperator(const FBuildOperatorParams& Params, const FAudioBufferReadRef& InSound)
			: In(InSound), Left(FAudioBufferWriteRef::CreateNew(Params.OperatorSettings)), Right(FAudioBufferWriteRef::CreateNew(Params.OperatorSettings)), Rate(Params.OperatorSettings.GetSampleRate())
		{
			Room.Start(Rate);
		}

		static const FVertexInterface& DeclareVertexInterface()
		{
			using namespace RoomNames;
			static const FVertexInterface Interface(
				FInputVertexInterface(TInputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(In))),
				FOutputVertexInterface(
					TOutputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(Left)),
					TOutputDataVertex<FAudioBuffer>(METASOUND_GET_PARAM_NAME_AND_METADATA(Right))));
			return Interface;
		}

		static const FNodeClassMetadata& GetNodeInfo()
		{
			static const FNodeClassMetadata Info{
				FNodeClassName{"Mercator", "Room", "Audio"}, 1, 0,
				METASOUND_LOCTEXT("Name", "Room"), METASOUND_LOCTEXT("About", "The echo and the hall inside a ship."),
				TEXT("mercator"), METASOUND_LOCTEXT("Missing", "This node is part of the game."),
				DeclareVertexInterface(), {METASOUND_LOCTEXT("Group", "Mercator")}, {}, FNodeDisplayStyle()};
			return Info;
		}

		virtual void BindInputs(FInputVertexInterfaceData& Data) override { Data.BindReadVertex(METASOUND_GET_PARAM_NAME(RoomNames::In), In); }

		virtual void BindOutputs(FOutputVertexInterfaceData& Data) override
		{
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(RoomNames::Left), Left);
			Data.BindReadVertex(METASOUND_GET_PARAM_NAME(RoomNames::Right), Right);
		}

		static TUniquePtr<IOperator> CreateOperator(const FBuildOperatorParams& Params, FBuildResults&)
		{
			return MakeUnique<FRoomOperator>(Params, Params.InputData.GetOrCreateDefaultDataReadReference<FAudioBuffer>(METASOUND_GET_PARAM_NAME(RoomNames::In), Params.OperatorSettings));
		}

		void Reset(const IOperator::FResetParams&)
		{
			Left->Zero();
			Right->Zero();
			Room.Start(Rate);
		}

		void Execute() { Room.Render(MakeArrayView(In->GetData(), In->Num()), MakeArrayView(Left->GetData(), Left->Num()), MakeArrayView(Right->GetData(), Right->Num())); }

	private:
		FAudioBufferReadRef In;
		FAudioBufferWriteRef Left, Right;
		double Rate;
		FShipRoom Room;
	};

	using FRoomNode = TNodeFacade<FRoomOperator>;
	METASOUND_REGISTER_NODE(FRoomNode)
}

#undef LOCTEXT_NAMESPACE
