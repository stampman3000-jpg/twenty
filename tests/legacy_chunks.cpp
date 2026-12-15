// Arguments: old native library, new native library, factory chunks in program order.
#include "mpc_vst2_abi.h"
#include <cmath>
#include <cstdio>
#include <dlfcn.h>
#include <fstream>
#include <vector>

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    return op == audioMasterVersion ? 2400 : 0;
}

static AEffect* openPlugin(const char* path)
{
    void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) return nullptr;
    auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(lib, "VSTPluginMain"));
    return entry ? entry(host) : nullptr;
}

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    auto old = openPlugin(argv[1]);
    auto now = openPlugin(argv[2]);
    if (!old || !now || old->uniqueID != now->uniqueID || old->numPrograms != argc - 3 ||
        old->numParams != 182 || now->numParams != 182) return 2;
    int errors = 0;
    for (int i = 0; i < old->numPrograms; ++i)
    {
        old->dispatcher(old, effSetProgram, 0, i, nullptr, 0);
        std::ifstream stream(argv[i+3], std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(stream)), {});
        if (bytes.empty()) return 2;
        auto compare = [&](const char* phase) {
            // Ignore transient actions and live telemetry.
            for (int k = 0; k < 134; ++k)
                if (!(std::fabs(old->getParameter(old,k) - now->getParameter(now,k)) < 0.00001f))
                {
                    std::printf("%s program %d param %d\n", phase, i, k);
                    ++errors;
                }
        };
        now->dispatcher(now, effSetChunk, 0, bytes.size(), bytes.data(), 0);
        compare("XPL");
        old->setParameter(old, 0, 0.314f);
        void* ptr = nullptr;
        auto n = old->dispatcher(old, effGetChunk, 0, 0, &ptr, 0);
        if (n <= 0) return 2;
        // MPC 3.11 restores the program number before the saved project state.
        now->dispatcher(now, effSetProgram, 0, i, nullptr, 0);
        now->dispatcher(now, effSetChunk, 0, n, ptr, 0);
        compare("edited project chunk");
        // Older Sounds browser versions can also send a follow-up program change.
        now->dispatcher(now, effSetProgram, 0, i, nullptr, 0);
        compare("follow-up program selection");
    }
    std::printf("%d programs, %d mismatches\n", old->numPrograms, errors);
    for (auto fx : {old, now}) fx->dispatcher(fx, effClose, 0, 0, nullptr, 0);
    return errors ? 1 : 0;
}
