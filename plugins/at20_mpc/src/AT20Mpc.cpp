// AT20 MPC — Standalone Akai MPC Instrument Entry Point
// Based on Audio Tools AT20V (GNU AGPLv3).

#include "../../../bridge/AT20Plugin.h"

extern "C" MPC_EXPORT AEffect* VSTPluginMain (audioMasterCallback host)
{
    return at20::createAT20Effect<false> (host);
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho (audioMasterCallback host)
{
    return VSTPluginMain (host);
}
#endif
