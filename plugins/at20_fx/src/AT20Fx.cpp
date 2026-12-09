// AT20 FX — Standalone Akai MPC Effect Variant (Live Audio -> ESP / Vocoder / Ext Signal In)
// Based on Audio Tools AT20V (GNU AGPLv3).

#include "../../../bridge/AT20Plugin.h"

extern "C" MPC_EXPORT AEffect* VSTPluginMain (audioMasterCallback host)
{
    return at20::createAT20Effect<true> (host);
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho (audioMasterCallback host)
{
    return VSTPluginMain (host);
}
#endif
