#include "MetasoundFrontendModuleRegistrationMacros.h"
#include "Modules/ModuleManager.h"

/** The game has a node of its own for MetaSounds, GroanNode.cpp. */
class FMercatorUnrealModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override { METASOUND_REGISTER_ITEMS_IN_MODULE }
	virtual void ShutdownModule() override { METASOUND_UNREGISTER_ITEMS_IN_MODULE }
};

METASOUND_IMPLEMENT_MODULE_REGISTRATION_LIST
IMPLEMENT_PRIMARY_GAME_MODULE(FMercatorUnrealModule, MercatorUnreal, "MercatorUnreal");
