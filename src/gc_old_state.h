// gc_old_state.h - a project saved by an older version opens the way it was saved.
// The master copy lives in GreasyCratez-Handbook/shared/; each plugin carries a copy in src/. Change the master, then copy.
//
// The SDK writes only the parameters a state holds. One that a later version appended keeps whatever this instance is set
// to, so an old preset loaded over a busy instance would get, say, snow. Here the missing ones go to their defaults first.
// A default must therefore be the old behaviour.
//
// Use: after gc_preset_report.h, end the plugin with GC_PLUGIN_ENTRY_KEEPING(MyPlugin) instead of GC_PLUGIN_ENTRY.
// Runs on the host's thread; nothing here touches the audio thread.
//
// SPDX-License-Identifier: MIT
#ifndef GC_OLD_STATE_H
#define GC_OLD_STATE_H

#include "gc_preset_report.h"

#include <cstring>

namespace gc {

template <class PluginClass>
struct OldState
{
    static VstIntPtr dispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt)
    {
        if (opcode == effSetChunk && e != nullptr && e->object != nullptr && ptr != nullptr && value >= 12 && std::memcmp(ptr, "MPCP", 4) == 0)
        {
            auto* p = static_cast<mpc::Plugin*>(e->object);
            const uint8_t* b = static_cast<const uint8_t*>(ptr) + 8;                  // how many parameters it holds
            const uint32_t n = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
            for (int i = (int)(n < (uint32_t)p->numParams() ? n : (uint32_t)p->numParams()); i < p->numParams(); ++i) p->set(i, p->param(i).def);
        }
        return PresetReporting<PluginClass>::dispatcher(e, opcode, index, value, ptr, opt);
    }
    static AEffect* create(audioMasterCallback host)
    {
        AEffect* e = PresetReporting<PluginClass>::create(host);
        if (e != nullptr) e->dispatcher = &OldState::dispatcher;
        return e;
    }
};

}  // namespace gc

#ifndef GC_PLUGIN_ENTRY_KEEPING   // a test that includes the plugin's .cpp may define its own empty one first
  #if defined(__APPLE__)
    #define GC_PLUGIN_ENTRY_KEEPING(PluginClass)                                                                     \
      extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)                                         \
      { return gc::OldState<PluginClass>::create(host); }                                                            \
      extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
  #else
    #define GC_PLUGIN_ENTRY_KEEPING(PluginClass)                                                                     \
      extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)                                         \
      { return gc::OldState<PluginClass>::create(host); }
  #endif
#endif

#endif  // GC_OLD_STATE_H
