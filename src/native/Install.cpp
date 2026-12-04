// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced whole by the native ones (low_level): the hooks' next links are never called.

#include "native/Install.hpp"

#include "Guard.hpp"
#include "decode/Stopwatch.hpp"
#include "native/Natives.hpp"
#include "schemas/sound/KitServer.hpp"
#include "tables/NativeTable.hpp"
#include "tables/DisplayTables.hpp"
#include "tables/ItemVisualTables.hpp"
#include "tables/LightTables.hpp"
#include "tables/ParticleColorTables.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceTables.hpp"
#include "tables/SoundTables.hpp"
#include "tables/SpellVisualTables.hpp"

#include "wxl/Hook.hpp"
#include "wxl/Log.hpp"
#include "wxl/offsets/SI2.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"
#include "wxl/offsets/free/S.hpp"
#include "wxl/offsets/free/T.hpp"

#include <cstdio>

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
        wxl::Hook<SoundLoad> g_raceTable;
        wxl::Hook<SoundLoad> g_spellVisualTables[4];
        wxl::Hook<SoundLoad> g_itemVisualTables[3];
        wxl::Hook<SoundLoad> g_particleColorTable;
        wxl::Hook<void(__cdecl*)()> g_spellVisualsInitialize;
        wxl::Hook<void(__cdecl*)(int32_t)> g_transformLights;
        wxl::Hook<decltype(&sound::GetSoundKitDef)> g_getSoundKitDef;
        wxl::Hook<void(__cdecl*)()> g_initZoneIntros;

        // SI2::InitZoneIntros sizes the intro delays by SoundEntries' largest id: widened again to the kits served.
        void __cdecl InitZoneIntros()
        {
            g_initZoneIntros();
            sound::WidenIntroDelays();
        }

        // SpellVisualsInitialize (WowClientInit 0x004042A7, after StaticDBLoadAll) builds the model attach list of each
        // kit from SpellVisualKitModelAttach (SpellVisualsInitializeModelAttachLookup 0x007FBE90): the retail kits'
        // lists counted after it, as PlaySpellVisualKit reads them (SpellVisualsGetModelAttachRecCount 0x007FA9F0).
        void __cdecl SpellVisualsInitialize()
        {
            g_spellVisualsInitialize();
            const tables::RetailKits kits = tables::JoinedRetailKits();
            if (!kits.count)
                return;
            const auto count = reinterpret_cast<uint32_t(__cdecl*)(uint32_t)>(wxl::offsets::SpellVisualsGetModelAttachRecCount);
            uint32_t listed = 0, rows = 0;
            for (uint32_t i = 0; i < kits.count; ++i)
                if (const uint32_t n = count(static_cast<uint32_t>(kits.ids[i])))
                    ++listed, rows += n;
            const bool ready = listed == kits.withAttaches && rows == kits.attaches;
            char text[256];
            std::snprintf(text, sizeof text, "spell visuals: SpellVisualsInitialize listed the model attaches of %u of the %u "
                          "retail kits (%u rows; the join made %u kits with %u rows): %s", listed, kits.count, rows,
                          kits.withAttaches, kits.attaches, ready ? "the tables were ready" : "NOT the joined tables");
            if (ready)
                wxl::Log::Info("{}", text);
            else
                wxl::Log::Warn("{}", text);
        }

        // TransformLights (0x007EB010, cdecl; InitLights 0x007EB060 at the end of ClientDBInitialize jumps to it) turns the
        // table coordinates of every Light record into game coordinates in place, once, after the client loaded its tables:
        // the retail Light, LightParams and LightSkybox rows, in game coordinates already, join after it (tables/LightTables.hpp).
        void __cdecl TransformLights(int32_t transform)
        {
            g_transformLights(transform);
            tables::JoinClientLights();
        }

        void LogLoad(bool warning, const char* text)
        {
            if (warning)
                wxl::Log::Warn("{}", text);
            else
                wxl::Log::Info("{}", text);
        }

        // Each replacement is attached as its guarded entry (Guard.hpp): the client calls it and unwinds nothing, an
        // exception out of a load would end the game where the client's own table could have stayed.
        template <class H, class F>
        void Replace(H& hook, const char* name, uintptr_t address, F* with)
        {
            if (!hook.Attach(name, address, with))
                wxl::Log::Warn("{}: not replaced", name);
        }

        // The replaced loads' times, in the order the client calls them (StaticDBLoadAll 0x006337D0, its main thread).
        double g_loadsMs = 0;
        uint32_t g_loads = 0;

        /// A replaced table load timed whole: the client's own file, the retail rows and the tables they need (their
        /// own lines come first), one line after it.
        template <auto Fn>
        struct Timed;

        template <class... A, void(__fastcall* Fn)(A...)>
        struct Timed<Fn>
        {
            static inline const char* name = "";

            static void __fastcall Call(A... args)
            {
                const Stopwatch watch;
                Fn(args...);
                const double ms = watch.Ms();
                g_loadsMs += ms;
                ++g_loads;
                wxl::Log::Info("time: {} took {:.2f} ms (the client's file, the retail rows and the tables they need); "
                               "{:.2f} ms in the {} replaced loads so far", name, ms, g_loadsMs, g_loads);
            }
        };

        /// The entry Replace attaches for `fn`: guarded (Guard.hpp), then timed under the hook's name.
        template <auto Guarded>
        auto TimedEntry(const char* name)
        {
            Timed<Guarded>::name = name;
            return &Timed<Guarded>::Call;
        }
    }

/// `fn` (a replaced load) guarded, then timed under `name`.
#define WXL_DB2_TIMED(fn, name) (TimedEntry<WXL_DB2_ENTRY(fn)>(name))

    void InstallNative(const Db2Settings& s)
    {
        namespace off = wxl::offsets;
        if (!s.NativeTables)
            return;
        tables::SetLog(&LogLoad);
        // Engine stage: in place before the client's static tables load (StaticDBLoadAll, after the archives open).
        Replace(g_liquidType, "WowClientDB_Common<LiquidTypeRec>::Load", off::WowClientDB_Common_LiquidTypeRec::Load,
                WXL_DB2_TIMED(native::WowClientDB_Common_LiquidTypeRec_Load,
                              "WowClientDB_Common<LiquidTypeRec>::Load"));
        Replace(g_liquidMaterial, "WowClientDB_Common<LiquidMaterialRec>::Load", off::WowClientDB_Common_LiquidMaterialRec::Load,
                WXL_DB2_TIMED(native::WowClientDB_Common_LiquidMaterialRec_Load,
                              "WowClientDB_Common<LiquidMaterialRec>::Load"));
        Replace(g_groundTexture, "WowClientDB_Common<GroundEffectTextureRec>::Load",
                off::WowClientDB_Common_GroundEffectTextureRec::Load,
                WXL_DB2_TIMED(native::WowClientDB_Common_GroundEffectTextureRec_Load,
                              "WowClientDB_Common<GroundEffectTextureRec>::Load"));
        Replace(g_groundDoodad, "WowClientDB_Common<GroundEffectDoodadRec>::Load",
                off::WowClientDB_Common_GroundEffectDoodadRec::Load,
                WXL_DB2_TIMED(native::WowClientDB_Common_GroundEffectDoodadRec_Load,
                              "WowClientDB_Common<GroundEffectDoodadRec>::Load"));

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
             WXL_DB2_TIMED(native::WowClientDB_Common_ZoneMusicRec_Load, "WowClientDB_Common<ZoneMusicRec>::Load")},
            {"WowClientDB_Common<SoundAmbienceRec>::Load", off::WowClientDB_Common_SoundAmbienceRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SoundAmbienceRec_Load,
                           "WowClientDB_Common<SoundAmbienceRec>::Load")},
            {"WowClientDB_Common<ZoneIntroMusicTableRec>::Load", off::WowClientDB_Common_ZoneIntroMusicTableRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_ZoneIntroMusicTableRec_Load,
                           "WowClientDB_Common<ZoneIntroMusicTableRec>::Load")},
            {"WowClientDB_Common<TerrainTypeRec>::Load", off::WowClientDB_Common_TerrainTypeRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_TerrainTypeRec_Load, "WowClientDB_Common<TerrainTypeRec>::Load")},
            {"WowClientDB_Common<TerrainTypeSoundsRec>::Load", off::WowClientDB_Common_TerrainTypeSoundsRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_TerrainTypeSoundsRec_Load,
                           "WowClientDB_Common<TerrainTypeSoundsRec>::Load")},
            {"WowClientDB_Common<FootstepTerrainLookupRec>::Load", off::WowClientDB_Common_FootstepTerrainLookupRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_FootstepTerrainLookupRec_Load,
                           "WowClientDB_Common<FootstepTerrainLookupRec>::Load")},
        };
        for (size_t i = 0; i < 6; ++i)
            Replace(g_soundTables[i], sounds[i].name, sounds[i].address, sounds[i].with);

        // The display tables and Emotes: the client's rows, then the retail rows of the ids its files lack (with
        // RetailDisplayOverrides, retail rows in CreatureDisplayInfo and CreatureModelData replace the client's rows of
        // the same ids); an added display or extra row the client could not draw leaves the index (tables/DisplayTables.hpp).
        tables::SetDisplayLog(&LogLoad);
        tables::SetRetailDisplayOverrides(s.RetailDisplayOverrides);
        const SoundHook displays[] = {
            {"WowClientDB_Common<CreatureDisplayInfoRec>::Load", off::WowClientDB_Common_CreatureDisplayInfoRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_CreatureDisplayInfoRec_Load,
                           "WowClientDB_Common<CreatureDisplayInfoRec>::Load")},
            {"WowClientDB_Common<CreatureDisplayInfoExtraRec>::Load", off::WowClientDB_Common_CreatureDisplayInfoExtraRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_CreatureDisplayInfoExtraRec_Load,
                           "WowClientDB_Common<CreatureDisplayInfoExtraRec>::Load")},
            {"WowClientDB_Common<CreatureModelDataRec>::Load", off::WowClientDB_Common_CreatureModelDataRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_CreatureModelDataRec_Load,
                           "WowClientDB_Common<CreatureModelDataRec>::Load")},
            {"WowClientDB_Common<GameObjectDisplayInfoRec>::Load", off::WowClientDB_Common_GameObjectDisplayInfoRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_GameObjectDisplayInfoRec_Load,
                           "WowClientDB_Common<GameObjectDisplayInfoRec>::Load")},
            {"WowClientDB_Common<EmotesRec>::Load", off::WowClientDB_Common_EmotesRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_EmotesRec_Load, "WowClientDB_Common<EmotesRec>::Load")},
        };
        for (size_t i = 0; i < 5; ++i)
            Replace(g_displayTables[i], displays[i].name, displays[i].address, displays[i].with);

        // ChrRaces: the client's rows, then the retail races it lacks, those past 32 by their PlayableRaceBit
        // (tables/RaceTables.hpp). It loads before the display tables (StaticDBLoadAll 0x006337D0), so an added race's
        // extra rows stay usable, and before the character component sizes its variations by its largest id
        // (WowClientInit: ClientDBInitialize 0x0040414B, then CVar::RegisterCharacterComponent 0x0040417C).
        // WowClientDB_Common<ChrRacesRec>::Load: 0x0063AB00 (binana). Then CharBaseInfo, loaded before it: the retail
        // classes of the races its file has no row for (tables/RaceClassTables.hpp).
        tables::SetRetailRaces(s.RetailRaces, s.RetailRacesPast32);
        tables::SetRaceLog(&LogLoad);
        tables::SetRetailRaceClasses(s.RetailRaces && s.RetailRaceClasses);
        tables::SetRaceClassLog(&LogLoad);
        Replace(g_raceTable, "WowClientDB_Common<ChrRacesRec>::Load", 0x0063AB00,
                WXL_DB2_TIMED(native::WowClientDB_Common_ChrRacesRec_Load, "WowClientDB_Common<ChrRacesRec>::Load"));

        // The spell visual tables: the client's rows, the retail rows of the retail visuals replacing those of their ids
        // (tables/SpellVisualTables.hpp); then the check after the client built its model attach lists.
        tables::SetRetailSpellVisuals(s.RetailSpellVisuals);
        tables::SetRetailSpellMissiles(s.RetailSpellMissiles);
        tables::SetRetailSpellAnimations(s.RetailSpellAnimations);
        tables::SetRetailSpellAttachments(s.RetailSpellAttachments);
        tables::SetRetailSpellMoments(s.RetailSpellMoments);
        tables::SetRetailLoneKits(s.RetailLoneKits);
        tables::SetSpellVisualLog(&LogLoad);
        const SoundHook visuals[] = {
            {"WowClientDB_Common<SpellVisualRec>::Load", off::WowClientDB_Common_SpellVisualRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SpellVisualRec_Load, "WowClientDB_Common<SpellVisualRec>::Load")},
            {"WowClientDB_Common<SpellVisualKitRec>::Load", off::WowClientDB_Common_SpellVisualKitRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SpellVisualKitRec_Load,
                           "WowClientDB_Common<SpellVisualKitRec>::Load")},
            {"WowClientDB_Common<SpellVisualEffectNameRec>::Load", off::WowClientDB_Common_SpellVisualEffectNameRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SpellVisualEffectNameRec_Load,
                           "WowClientDB_Common<SpellVisualEffectNameRec>::Load")},
            {"WowClientDB_Common<SpellVisualKitModelAttachRec>::Load", off::WowClientDB_Common_SpellVisualKitModelAttachRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SpellVisualKitModelAttachRec_Load,
                           "WowClientDB_Common<SpellVisualKitModelAttachRec>::Load")},
        };
        if (s.RetailSpellVisuals)
        {
            for (size_t i = 0; i < 4; ++i)
                Replace(g_spellVisualTables[i], visuals[i].name, visuals[i].address, visuals[i].with);
            Replace(g_spellVisualsInitialize, "SpellVisualsInitialize", off::SpellVisualsInitialize,
                    WXL_DB2_ENTRY(SpellVisualsInitialize));
        }

        // The weapon enchantment visual tables: the client's rows, the retail visuals and enchantments winning over those
        // of their ids (tables/ItemVisualTables.hpp).
        tables::SetRetailItemVisuals(s.RetailItemVisuals, static_cast<uint32_t>(s.ItemVisualMaxEmitters));
        tables::SetItemVisualLog(&LogLoad);
        const SoundHook items[] = {
            {"WowClientDB_Common<ItemVisualEffectsRec>::Load", off::WowClientDB_Common_ItemVisualEffectsRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_ItemVisualEffectsRec_Load,
                           "WowClientDB_Common<ItemVisualEffectsRec>::Load")},
            {"WowClientDB_Common<ItemVisualsRec>::Load", off::WowClientDB_Common_ItemVisualsRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_ItemVisualsRec_Load, "WowClientDB_Common<ItemVisualsRec>::Load")},
            {"WowClientDB_Common<SpellItemEnchantmentRec>::Load", off::WowClientDB_Common_SpellItemEnchantmentRec::Load,
             WXL_DB2_TIMED(native::WowClientDB_Common_SpellItemEnchantmentRec_Load,
                           "WowClientDB_Common<SpellItemEnchantmentRec>::Load")},
        };
        if (s.RetailItemVisuals)
            for (size_t i = 0; i < 3; ++i)
                Replace(g_itemVisualTables[i], items[i].name, items[i].address, items[i].with);

        // ParticleColor: the client's rows, the retail rows winning over those of their ids (tables/ParticleColorTables.hpp),
        // for the ParticleColorID of a retail item display (ReplaceParticleColor 0x004EA9E0 paints an id the table lacks
        // green).
        tables::SetRetailParticleColors(s.RetailParticleColors);
        tables::SetParticleColorLog(&LogLoad);
        if (s.RetailParticleColors)
            Replace(g_particleColorTable, "WowClientDB_Common<ParticleColorRec>::Load",
                    off::WowClientDB_Common_ParticleColorRec::Load,
                    WXL_DB2_TIMED(native::WowClientDB_Common_ParticleColorRec_Load,
                                  "WowClientDB_Common<ParticleColorRec>::Load"));

        // Light, LightParams and LightSkybox: the client's rows, the retail rows of the ids it lacks joined after its
        // TransformLights (tables/LightTables.hpp): the lights of the maps its Light.dbc lights none of, their sets and
        // skyboxes.
        tables::SetRetailLights(s.RetailLights);
        tables::SetLightLog(&LogLoad);
        if (s.RetailLights)
            Replace(g_transformLights, "TransformLights", off::TransformLights, WXL_DB2_ENTRY(TransformLights));

        // A sound id the client's SoundEntries lacks: the retail kit of that id, built into the engine's own kits.
        Replace(g_getSoundKitDef, "SI2::GetSoundKitDef", off::SI2::GetSoundKitDef, WXL_DB2_ENTRY(sound::GetSoundKitDef));
        Replace(g_initZoneIntros, "SI2::InitZoneIntros", off::SI2::InitZoneIntros, WXL_DB2_ENTRY(InitZoneIntros));
        wxl::Log::Info("sound: ids SoundEntries lacks are served from SoundKit.db2 and SoundKitEntry.db2 "
                       "(loaded on the first such id); the sound tables add their retail rows as they load");
    }
}
