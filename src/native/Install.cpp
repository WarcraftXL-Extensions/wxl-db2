// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced whole by the native ones (low_level): the hooks' next links are never called.

#include "native/Install.hpp"

#include "native/Natives.hpp"
#include "schemas/sound/KitServer.hpp"
#include "tables/NativeTable.hpp"
#include "tables/DisplayTables.hpp"
#include "tables/SoundTables.hpp"

#include "wxl/Hook.hpp"
#include "wxl/Log.hpp"
#include "wxl/offsets/SI2.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"

namespace wxl_db2
{
    namespace
    {
        wxl::Hook<decltype(&native::WowClientDB_Common_LiquidTypeRec_Load)> g_liquidType;
        wxl::Hook<decltype(&native::WowClientDB_Common_LiquidMaterialRec_Load)> g_liquidMaterial;
        wxl::Hook<decltype(&native::WowClientDB_Common_GroundEffectTextureRec_Load)> g_groundTexture;
        wxl::Hook<decltype(&native::WowClientDB_Common_GroundEffectDoodadRec_Load)> g_groundDoodad;
        using SoundLoad = decltype(&native::WowClientDB_Common_ZoneMusicRec_Load);
        wxl::Hook<SoundLoad> g_soundTables[6];
        wxl::Hook<SoundLoad> g_displayTables[5];
        wxl::Hook<decltype(&sound::GetSoundKitDef)> g_getSoundKitDef;
        wxl::Hook<void(__cdecl*)()> g_initZoneIntros;

        // SI2::InitZoneIntros sizes the intro delays by SoundEntries' largest id: widened again to the kits served.
        void __cdecl InitZoneIntros()
        {
            g_initZoneIntros();
            sound::WidenIntroDelays();
        }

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

        // The sound tables: the client's rows, then the retail rows of the ids its files lack.
        tables::SetFootstepLog(&LogLoad);
        struct SoundHook
        {
            const char* name;
            uintptr_t address;
            SoundLoad with;
        };
        const SoundHook sounds[] = {
            {"WowClientDB_Common<ZoneMusicRec>::Load", off::WowClientDB_Common_ZoneMusicRec::Load,
             &native::WowClientDB_Common_ZoneMusicRec_Load},
            {"WowClientDB_Common<SoundAmbienceRec>::Load", off::WowClientDB_Common_SoundAmbienceRec::Load,
             &native::WowClientDB_Common_SoundAmbienceRec_Load},
            {"WowClientDB_Common<ZoneIntroMusicTableRec>::Load", off::WowClientDB_Common_ZoneIntroMusicTableRec::Load,
             &native::WowClientDB_Common_ZoneIntroMusicTableRec_Load},
            {"WowClientDB_Common<TerrainTypeRec>::Load", off::WowClientDB_Common_TerrainTypeRec::Load,
             &native::WowClientDB_Common_TerrainTypeRec_Load},
            {"WowClientDB_Common<TerrainTypeSoundsRec>::Load", off::WowClientDB_Common_TerrainTypeSoundsRec::Load,
             &native::WowClientDB_Common_TerrainTypeSoundsRec_Load},
            {"WowClientDB_Common<FootstepTerrainLookupRec>::Load", off::WowClientDB_Common_FootstepTerrainLookupRec::Load,
             &native::WowClientDB_Common_FootstepTerrainLookupRec_Load},
        };
        for (size_t i = 0; i < 6; ++i)
            Replace(g_soundTables[i], sounds[i].name, sounds[i].address, sounds[i].with);

        // The display tables and Emotes: the client's rows, then the retail rows of the ids its files lack; an added
        // display or extra row the client could not draw leaves the index (tables/DisplayTables.hpp).
        tables::SetDisplayLog(&LogLoad);
        const SoundHook displays[] = {
            {"WowClientDB_Common<CreatureDisplayInfoRec>::Load", off::WowClientDB_Common_CreatureDisplayInfoRec::Load,
             &native::WowClientDB_Common_CreatureDisplayInfoRec_Load},
            {"WowClientDB_Common<CreatureDisplayInfoExtraRec>::Load", off::WowClientDB_Common_CreatureDisplayInfoExtraRec::Load,
             &native::WowClientDB_Common_CreatureDisplayInfoExtraRec_Load},
            {"WowClientDB_Common<CreatureModelDataRec>::Load", off::WowClientDB_Common_CreatureModelDataRec::Load,
             &native::WowClientDB_Common_CreatureModelDataRec_Load},
            {"WowClientDB_Common<GameObjectDisplayInfoRec>::Load", off::WowClientDB_Common_GameObjectDisplayInfoRec::Load,
             &native::WowClientDB_Common_GameObjectDisplayInfoRec_Load},
            {"WowClientDB_Common<EmotesRec>::Load", off::WowClientDB_Common_EmotesRec::Load,
             &native::WowClientDB_Common_EmotesRec_Load},
        };
        for (size_t i = 0; i < 5; ++i)
            Replace(g_displayTables[i], displays[i].name, displays[i].address, displays[i].with);

        // A sound id the client's SoundEntries lacks: the retail kit of that id, built into the engine's own kits.
        Replace(g_getSoundKitDef, "SI2::GetSoundKitDef", off::SI2::GetSoundKitDef, &sound::GetSoundKitDef);
        Replace(g_initZoneIntros, "SI2::InitZoneIntros", off::SI2::InitZoneIntros, &InitZoneIntros);
        wxl::Log::Info("sound: ids SoundEntries lacks are served from SoundKit.db2 and SoundKitEntry.db2 "
                       "(loaded on the first such id); the sound tables add their retail rows as they load");
    }
}
