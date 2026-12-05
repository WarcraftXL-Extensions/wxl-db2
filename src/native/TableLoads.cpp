// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads wrapped: one descriptor a load (the client's function, its record's file, what runs around
// it) and one wrapper. The wrapper loads the retail table alone when the archives hold no client file, else runs the
// client's own WowClientDB_Common<T>::Load (its reads, checks and fatal errors are the client's) and joins the retail
// rows to the table it filled.

#include "native/Natives.hpp"

#include "client/Types.hpp"
#include "tables/DisplayTables.hpp"
#include "tables/GroundEffectTables.hpp"
#include "tables/ItemVisualTables.hpp"
#include "tables/LiquidTables.hpp"
#include "tables/NativeTable.hpp"
#include "tables/ParticleColorTables.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceTables.hpp"
#include "tables/SoundTables.hpp"
#include "tables/SpellVisualTables.hpp"

#include "wxl/Log.hpp"
#include "wxl/game/Io.hpp"
#include "wxl/offsets/ChrRacesRec.hpp"
#include "wxl/offsets/CreatureDisplayInfoExtraRec.hpp"
#include "wxl/offsets/CreatureDisplayInfoRec.hpp"
#include "wxl/offsets/CreatureModelDataRec.hpp"
#include "wxl/offsets/EmotesRec.hpp"
#include "wxl/offsets/FootstepTerrainLookupRec.hpp"
#include "wxl/offsets/GameObjectDisplayInfoRec.hpp"
#include "wxl/offsets/GroundEffectDoodadRec.hpp"
#include "wxl/offsets/GroundEffectTextureRec.hpp"
#include "wxl/offsets/ItemVisualEffectsRec.hpp"
#include "wxl/offsets/ItemVisualsRec.hpp"
#include "wxl/offsets/LiquidMaterialRec.hpp"
#include "wxl/offsets/LiquidTypeRec.hpp"
#include "wxl/offsets/ParticleColorRec.hpp"
#include "wxl/offsets/SoundAmbienceRec.hpp"
#include "wxl/offsets/SpellItemEnchantmentRec.hpp"
#include "wxl/offsets/SpellVisualEffectNameRec.hpp"
#include "wxl/offsets/SpellVisualKitModelAttachRec.hpp"
#include "wxl/offsets/SpellVisualKitRec.hpp"
#include "wxl/offsets/SpellVisualRec.hpp"
#include "wxl/offsets/TerrainTypeRec.hpp"
#include "wxl/offsets/TerrainTypeSoundsRec.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"
#include "wxl/offsets/ZoneIntroMusicTableRec.hpp"
#include "wxl/offsets/ZoneMusicRec.hpp"
#include "wxl/offsets/free/G.hpp"

#include <cstddef>
#include <iterator>

namespace wxl_db2::native
{
    using client::WowClientDB_Base;

    namespace
    {
        namespace off = ::wxl::offsets;
        namespace io = ::wxl::game::io;
        using tables::DisplayTable;
        using tables::ItemVisualTable;
        using tables::SoundTable;
        using tables::SpellVisualTable;

        /// Without the client's file: fills `db` from the retail table alone; false when the client's load runs instead.
        using AloneFn = bool (*)(void* db, const char* file, int32_t line);
        /// After the client's load: the retail rows joined to `db` (`stringBytes`: the client's string block, 0 when
        /// its file holds no record).
        using JoinFn = void (*)(void* db, const char* file, int32_t line, uint32_t stringBytes);
        /// After every load of the table, whichever way it went.
        using AfterFn = void (*)();

        struct Descriptor
        {
            Load load;
            const char* name;      // the client's function
            uintptr_t address;     // WowClientDB_Common<T>::Load
            uintptr_t getFilename; // T::GetFilename: the client's file of the table
            AloneFn alone;         // null: the client's load runs whether its file exists or not
            JoinFn join;
            AfterFn after;         // null: nothing
        };

        template <SoundTable T>
        bool SoundAlone(void* db, const char* file, int32_t line)
        {
            return tables::LoadSoundTableAlone(T, db, file, line);
        }

        template <SoundTable T>
        void SoundJoin(void* db, const char* file, int32_t line, uint32_t stringBytes)
        {
            tables::AddSoundTable(T, db, file, line, stringBytes);
        }

        template <DisplayTable T>
        bool DisplayAlone(void* db, const char* file, int32_t line)
        {
            return tables::LoadDisplayTableAlone(T, db, file, line);
        }

        template <DisplayTable T>
        void DisplayJoin(void* db, const char* file, int32_t line, uint32_t stringBytes)
        {
            tables::AddDisplayTable(T, db, file, line, stringBytes);
        }

        template <SpellVisualTable T>
        void SpellVisualJoin(void* db, const char* file, int32_t line, uint32_t stringBytes)
        {
            tables::JoinSpellVisualTable(T, db, file, line, stringBytes);
        }

        template <ItemVisualTable T>
        void ItemVisualJoin(void* db, const char* file, int32_t line, uint32_t stringBytes)
        {
            tables::JoinItemVisualTable(T, db, file, line, stringBytes);
        }

        /// The tables whose retail rows join an empty table as they join the client's: the join alone, with no string
        /// block of the client's.
        template <JoinFn Join>
        bool JoinAlone(void* db, const char* file, int32_t line)
        {
            Join(db, file, line, 0);
            return true;
        }

        /// ChrRaces: its retail races, then their classes when `db` is the client's own table (a harness loads a table
        /// of its own and joins the classes itself). CharBaseInfo and ChrClasses load before ChrRaces.
        void RaceJoin(void* db, const char* file, int32_t line, uint32_t stringBytes)
        {
            tables::JoinRaceTable(db, file, line, stringBytes);
            if (reinterpret_cast<uintptr_t>(db) == off::g_chrRacesDB)
                tables::JoinRaceClassTable(reinterpret_cast<void*>(off::g_charBaseInfoDB), db,
                                           reinterpret_cast<const void*>(off::g_chrClassesDB), file, line);
        }

        // The SDK names no WowClientDB_Common<ChrRacesRec>::Load; the table reaches it through its vtable.
        constexpr uintptr_t kChrRacesLoad = 0x0063AB00;

        constexpr Descriptor kLoads[] = {
            {Load::LiquidType, "WowClientDB_Common<LiquidTypeRec>::Load", off::WowClientDB_Common_LiquidTypeRec::Load,
             off::LiquidTypeRec::GetFilename, &tables::LoadLiquidType, &tables::AddLiquidType, nullptr},
            {Load::LiquidMaterial, "WowClientDB_Common<LiquidMaterialRec>::Load",
             off::WowClientDB_Common_LiquidMaterialRec::Load, off::LiquidMaterialRec::GetFilename,
             &tables::LoadLiquidMaterial, &tables::AddLiquidMaterial, nullptr},
            {Load::GroundEffectTexture, "WowClientDB_Common<GroundEffectTextureRec>::Load",
             off::WowClientDB_Common_GroundEffectTextureRec::Load, off::GroundEffectTextureRec::GetFilename,
             &tables::LoadGroundEffectTexture, &tables::AddGroundEffectTexture, nullptr},
            {Load::GroundEffectDoodad, "WowClientDB_Common<GroundEffectDoodadRec>::Load",
             off::WowClientDB_Common_GroundEffectDoodadRec::Load, off::GroundEffectDoodadRec::GetFilename,
             &tables::LoadGroundEffectDoodad, &tables::AddGroundEffectDoodad, nullptr},

            {Load::ZoneMusic, "WowClientDB_Common<ZoneMusicRec>::Load", off::WowClientDB_Common_ZoneMusicRec::Load,
             off::ZoneMusicRec::GetFilename, &SoundAlone<SoundTable::ZoneMusic>, &SoundJoin<SoundTable::ZoneMusic>,
             nullptr},
            {Load::SoundAmbience, "WowClientDB_Common<SoundAmbienceRec>::Load",
             off::WowClientDB_Common_SoundAmbienceRec::Load, off::SoundAmbienceRec::GetFilename,
             &SoundAlone<SoundTable::SoundAmbience>, &SoundJoin<SoundTable::SoundAmbience>, nullptr},
            {Load::ZoneIntroMusicTable, "WowClientDB_Common<ZoneIntroMusicTableRec>::Load",
             off::WowClientDB_Common_ZoneIntroMusicTableRec::Load, off::ZoneIntroMusicTableRec::GetFilename,
             &SoundAlone<SoundTable::ZoneIntroMusicTable>, &SoundJoin<SoundTable::ZoneIntroMusicTable>, nullptr},
            {Load::TerrainType, "WowClientDB_Common<TerrainTypeRec>::Load", off::WowClientDB_Common_TerrainTypeRec::Load,
             off::TerrainTypeRec::GetFilename, &SoundAlone<SoundTable::TerrainType>,
             &SoundJoin<SoundTable::TerrainType>, &tables::CheckClientFootsteps},
            {Load::TerrainTypeSounds, "WowClientDB_Common<TerrainTypeSoundsRec>::Load",
             off::WowClientDB_Common_TerrainTypeSoundsRec::Load, off::TerrainTypeSoundsRec::GetFilename,
             &SoundAlone<SoundTable::TerrainTypeSounds>, &SoundJoin<SoundTable::TerrainTypeSounds>,
             &tables::CheckClientFootsteps},
            {Load::FootstepTerrainLookup, "WowClientDB_Common<FootstepTerrainLookupRec>::Load",
             off::WowClientDB_Common_FootstepTerrainLookupRec::Load, off::FootstepTerrainLookupRec::GetFilename,
             &SoundAlone<SoundTable::FootstepTerrainLookup>, &SoundJoin<SoundTable::FootstepTerrainLookup>,
             &tables::CheckClientFootsteps},

            {Load::CreatureDisplayInfo, "WowClientDB_Common<CreatureDisplayInfoRec>::Load",
             off::WowClientDB_Common_CreatureDisplayInfoRec::Load, off::CreatureDisplayInfoRec::GetFilename,
             &DisplayAlone<DisplayTable::CreatureDisplayInfo>, &DisplayJoin<DisplayTable::CreatureDisplayInfo>,
             &tables::CheckClientDisplays},
            {Load::CreatureDisplayInfoExtra, "WowClientDB_Common<CreatureDisplayInfoExtraRec>::Load",
             off::WowClientDB_Common_CreatureDisplayInfoExtraRec::Load, off::CreatureDisplayInfoExtraRec::GetFilename,
             &DisplayAlone<DisplayTable::CreatureDisplayInfoExtra>, &DisplayJoin<DisplayTable::CreatureDisplayInfoExtra>,
             &tables::CheckClientDisplays},
            {Load::CreatureModelData, "WowClientDB_Common<CreatureModelDataRec>::Load",
             off::WowClientDB_Common_CreatureModelDataRec::Load, off::CreatureModelDataRec::GetFilename,
             &DisplayAlone<DisplayTable::CreatureModelData>, &DisplayJoin<DisplayTable::CreatureModelData>,
             &tables::CheckClientDisplays},
            {Load::GameObjectDisplayInfo, "WowClientDB_Common<GameObjectDisplayInfoRec>::Load",
             off::WowClientDB_Common_GameObjectDisplayInfoRec::Load, off::GameObjectDisplayInfoRec::GetFilename,
             &DisplayAlone<DisplayTable::GameObjectDisplayInfo>, &DisplayJoin<DisplayTable::GameObjectDisplayInfo>,
             nullptr},
            {Load::Emotes, "WowClientDB_Common<EmotesRec>::Load", off::WowClientDB_Common_EmotesRec::Load,
             off::EmotesRec::GetFilename, &DisplayAlone<DisplayTable::Emotes>, &DisplayJoin<DisplayTable::Emotes>,
             nullptr},

            {Load::ChrRaces, "WowClientDB_Common<ChrRacesRec>::Load", kChrRacesLoad, off::ChrRacesRec::GetFilename,
             nullptr, &RaceJoin, nullptr},

            {Load::SpellVisual, "WowClientDB_Common<SpellVisualRec>::Load", off::WowClientDB_Common_SpellVisualRec::Load,
             off::SpellVisualRec::GetFilename, &JoinAlone<&SpellVisualJoin<SpellVisualTable::SpellVisual>>,
             &SpellVisualJoin<SpellVisualTable::SpellVisual>, nullptr},
            {Load::SpellVisualKit, "WowClientDB_Common<SpellVisualKitRec>::Load",
             off::WowClientDB_Common_SpellVisualKitRec::Load, off::SpellVisualKitRec::GetFilename,
             &JoinAlone<&SpellVisualJoin<SpellVisualTable::SpellVisualKit>>,
             &SpellVisualJoin<SpellVisualTable::SpellVisualKit>, nullptr},
            {Load::SpellVisualEffectName, "WowClientDB_Common<SpellVisualEffectNameRec>::Load",
             off::WowClientDB_Common_SpellVisualEffectNameRec::Load, off::SpellVisualEffectNameRec::GetFilename,
             &JoinAlone<&SpellVisualJoin<SpellVisualTable::SpellVisualEffectName>>,
             &SpellVisualJoin<SpellVisualTable::SpellVisualEffectName>, nullptr},
            {Load::SpellVisualKitModelAttach, "WowClientDB_Common<SpellVisualKitModelAttachRec>::Load",
             off::WowClientDB_Common_SpellVisualKitModelAttachRec::Load, off::SpellVisualKitModelAttachRec::GetFilename,
             &JoinAlone<&SpellVisualJoin<SpellVisualTable::SpellVisualKitModelAttach>>,
             &SpellVisualJoin<SpellVisualTable::SpellVisualKitModelAttach>, nullptr},

            {Load::ItemVisualEffects, "WowClientDB_Common<ItemVisualEffectsRec>::Load",
             off::WowClientDB_Common_ItemVisualEffectsRec::Load, off::ItemVisualEffectsRec::GetFilename,
             &JoinAlone<&ItemVisualJoin<ItemVisualTable::ItemVisualEffects>>,
             &ItemVisualJoin<ItemVisualTable::ItemVisualEffects>, nullptr},
            {Load::ItemVisuals, "WowClientDB_Common<ItemVisualsRec>::Load", off::WowClientDB_Common_ItemVisualsRec::Load,
             off::ItemVisualsRec::GetFilename, &JoinAlone<&ItemVisualJoin<ItemVisualTable::ItemVisuals>>,
             &ItemVisualJoin<ItemVisualTable::ItemVisuals>, nullptr},
            {Load::SpellItemEnchantment, "WowClientDB_Common<SpellItemEnchantmentRec>::Load",
             off::WowClientDB_Common_SpellItemEnchantmentRec::Load, off::SpellItemEnchantmentRec::GetFilename,
             &JoinAlone<&ItemVisualJoin<ItemVisualTable::SpellItemEnchantment>>,
             &ItemVisualJoin<ItemVisualTable::SpellItemEnchantment>, nullptr},

            {Load::ParticleColor, "WowClientDB_Common<ParticleColorRec>::Load",
             off::WowClientDB_Common_ParticleColorRec::Load, off::ParticleColorRec::GetFilename,
             &JoinAlone<&tables::JoinParticleColorTable>, &tables::JoinParticleColorTable, nullptr},
        };

        constexpr bool InOrder()
        {
            for (size_t i = 0; i < std::size(kLoads); ++i)
                if (static_cast<size_t>(kLoads[i].load) != i)
                    return false;
            return std::size(kLoads) == static_cast<size_t>(Load::Count);
        }
        static_assert(InOrder(), "one descriptor a load, in the order of Load");
        static_assert(static_cast<size_t>(Load::ZoneMusic) + static_cast<size_t>(SoundTable::Count) ==
                      static_cast<size_t>(Load::FootstepTerrainLookup) + 1, "the sound loads follow SoundTable");
        static_assert(static_cast<size_t>(Load::CreatureDisplayInfo) + static_cast<size_t>(DisplayTable::Count) ==
                      static_cast<size_t>(Load::Emotes) + 1, "the display loads follow DisplayTable");

        /// The links the entries call, the core keeping each at the next link of its chain once attached; null: the
        /// client's function at its address, unhooked.
        LoadFn g_links[static_cast<size_t>(Load::Count)] = {};

        const Descriptor& Of(Load load) { return kLoads[static_cast<size_t>(load)]; }

        LoadFn Original(const Descriptor& d)
        {
            const LoadFn hooked = g_links[static_cast<size_t>(d.load)];
            return hooked ? hooked : reinterpret_cast<LoadFn>(d.address);
        }

        /// The size of the string block of the client's file `name`, the fifth dword of its 20-byte header (signature,
        /// records, fields, record size, string block): the size the client's load allocated and read. False when the
        /// file does not answer again.
        bool StringBlockBytes(const char* name, uint32_t& bytes)
        {
            void* handle = nullptr;
            if (!io::FileOpen(name, 0, &handle) || !handle)
                return false;
            uint32_t header[5] = {};
            uint32_t got = 0;
            const bool read = io::FileRead(handle, header, sizeof header, &got) != 0 && got == sizeof header;
            io::FileClose(handle);
            if (!read)
                return false;
            bytes = header[4];
            return true;
        }

        /// The wrapper: the retail table alone without the client's file, else the client's load and the join.
        void Wrapped(const Descriptor& d, WowClientDB_Base* self, const char* file, int32_t line)
        {
            // A table loaded already: the client's load reports it and returns, nothing joins twice.
            if (self->m_loaded)
            {
                Original(d)(self, nullptr, file, line);
                return;
            }
            const char* name = reinterpret_cast<const char*(__cdecl*)()>(d.getFilename)();
            if (d.alone && !tables::FileExists(name) && d.alone(self, file, line))
                return;
            Original(d)(self, nullptr, file, line);
            // A file of no record leaves the table unloaded and its string block unread.
            uint32_t stringBytes = 0;
            if (self->m_loaded && !StringBlockBytes(name, stringBytes))
            {
                wxl::Log::Warn("db2: {}: the header of {} does not read again: the client's table stays as it loaded it",
                               d.name, name);
                return;
            }
            d.join(self, file, line, stringBytes);
        }

        void Run(Load load, WowClientDB_Base* self, const char* file, int32_t line)
        {
            const Descriptor& d = Of(load);
            Wrapped(d, self, file, line);
            if (d.after)
                d.after();
        }
    }

    const char* Name(Load load)
    {
        return Of(load).name;
    }

    uintptr_t Address(Load load)
    {
        return Of(load).address;
    }

    LoadFn& Link(Load load)
    {
        return g_links[static_cast<size_t>(load)];
    }

    void __fastcall WowClientDB_Common_LiquidTypeRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::LiquidType, self, file, line);
    }

    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::LiquidMaterial, self, file, line);
    }

    void __fastcall WowClientDB_Common_GroundEffectTextureRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                   int32_t line)
    {
        Run(Load::GroundEffectTexture, self, file, line);
    }

    void __fastcall WowClientDB_Common_GroundEffectDoodadRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                  int32_t line)
    {
        Run(Load::GroundEffectDoodad, self, file, line);
    }

    void __fastcall WowClientDB_Common_ZoneMusicRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::ZoneMusic, self, file, line);
    }

    void __fastcall WowClientDB_Common_SoundAmbienceRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::SoundAmbience, self, file, line);
    }

    void __fastcall WowClientDB_Common_ZoneIntroMusicTableRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                   int32_t line)
    {
        Run(Load::ZoneIntroMusicTable, self, file, line);
    }

    void __fastcall WowClientDB_Common_TerrainTypeRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::TerrainType, self, file, line);
    }

    void __fastcall WowClientDB_Common_TerrainTypeSoundsRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::TerrainTypeSounds, self, file, line);
    }

    void __fastcall WowClientDB_Common_FootstepTerrainLookupRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                     int32_t line)
    {
        Run(Load::FootstepTerrainLookup, self, file, line);
    }

    void __fastcall WowClientDB_Common_CreatureDisplayInfoRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                   int32_t line)
    {
        Run(Load::CreatureDisplayInfo, self, file, line);
    }

    void __fastcall WowClientDB_Common_CreatureDisplayInfoExtraRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                        int32_t line)
    {
        Run(Load::CreatureDisplayInfoExtra, self, file, line);
    }

    void __fastcall WowClientDB_Common_CreatureModelDataRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::CreatureModelData, self, file, line);
    }

    void __fastcall WowClientDB_Common_GameObjectDisplayInfoRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                     int32_t line)
    {
        Run(Load::GameObjectDisplayInfo, self, file, line);
    }

    void __fastcall WowClientDB_Common_EmotesRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::Emotes, self, file, line);
    }

    void __fastcall WowClientDB_Common_ChrRacesRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::ChrRaces, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellVisualRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::SpellVisual, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellVisualKitRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::SpellVisualKit, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellVisualEffectNameRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                     int32_t line)
    {
        Run(Load::SpellVisualEffectName, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellVisualKitModelAttachRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                         int32_t line)
    {
        Run(Load::SpellVisualKitModelAttach, self, file, line);
    }

    void __fastcall WowClientDB_Common_ItemVisualEffectsRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::ItemVisualEffects, self, file, line);
    }

    void __fastcall WowClientDB_Common_ItemVisualsRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::ItemVisuals, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellItemEnchantmentRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                    int32_t line)
    {
        Run(Load::SpellItemEnchantment, self, file, line);
    }

    void __fastcall WowClientDB_Common_ParticleColorRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Run(Load::ParticleColor, self, file, line);
    }
}

namespace wxl_db2::tables
{
    // The wrapper of a sound or display table, without the check its entry runs after it.
    void LoadSoundTable(SoundTable table, void* db, const char* file, int32_t line)
    {
        const auto load = static_cast<native::Load>(static_cast<size_t>(native::Load::ZoneMusic) + static_cast<size_t>(table));
        native::Wrapped(native::Of(load), static_cast<client::WowClientDB_Base*>(db), file, line);
    }

    void LoadDisplayTable(DisplayTable table, void* db, const char* file, int32_t line)
    {
        const auto load =
            static_cast<native::Load>(static_cast<size_t>(native::Load::CreatureDisplayInfo) + static_cast<size_t>(table));
        native::Wrapped(native::Of(load), static_cast<client::WowClientDB_Base*>(db), file, line);
    }
}
