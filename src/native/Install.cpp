// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced whole by the native ones (low_level): the hooks' next links are never called.

#include "native/Install.hpp"

#include "native/Natives.hpp"
#include "tables/NativeTable.hpp"

#include "wxl/Hook.hpp"
#include "wxl/Log.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"

namespace wxl_db2
{
    namespace
    {
        wxl::Hook<decltype(&native::WowClientDB_Common_LiquidTypeRec_Load)> g_liquidType;
        wxl::Hook<decltype(&native::WowClientDB_Common_LiquidMaterialRec_Load)> g_liquidMaterial;
        wxl::Hook<decltype(&native::WowClientDB_Common_GroundEffectTextureRec_Load)> g_groundTexture;
        wxl::Hook<decltype(&native::WowClientDB_Common_GroundEffectDoodadRec_Load)> g_groundDoodad;

        void LogLoad(bool warning, const char* text)
        {
            if (warning)
                wxl::Log::Warn("{}", text);
            else
                wxl::Log::Info("{}", text);
        }

        template <class H, class F>
        void Replace(H& hook, const char* name, uintptr_t address, F* with)
        {
            if (!hook.Attach(name, address, with))
                wxl::Log::Warn("{}: not replaced", name);
        }
    }

    void InstallNative(const Db2Settings& s)
    {
        namespace off = wxl::offsets;
        if (!s.NativeTables)
            return;
        tables::SetLog(&LogLoad);
        // Engine stage: in place before the client's static tables load (StaticDBLoadAll, after the archives open).
        Replace(g_liquidType, "WowClientDB_Common<LiquidTypeRec>::Load", off::WowClientDB_Common_LiquidTypeRec::Load,
                &native::WowClientDB_Common_LiquidTypeRec_Load);
        Replace(g_liquidMaterial, "WowClientDB_Common<LiquidMaterialRec>::Load", off::WowClientDB_Common_LiquidMaterialRec::Load,
                &native::WowClientDB_Common_LiquidMaterialRec_Load);
        Replace(g_groundTexture, "WowClientDB_Common<GroundEffectTextureRec>::Load",
                off::WowClientDB_Common_GroundEffectTextureRec::Load, &native::WowClientDB_Common_GroundEffectTextureRec_Load);
        Replace(g_groundDoodad, "WowClientDB_Common<GroundEffectDoodadRec>::Load",
                off::WowClientDB_Common_GroundEffectDoodadRec::Load, &native::WowClientDB_Common_GroundEffectDoodadRec_Load);
    }
}
