// SPDX-License-Identifier: GPL-3.0-or-later
// The ground effect tables' bindings applied to the client's own table objects.

#include "tables/GroundEffectTables.hpp"

#include "client/Types.hpp"
#include "native/Natives.hpp"
#include "tables/gen/GroundEffectDoodadBinding.gen.hpp"
#include "tables/gen/GroundEffectTextureBinding.gen.hpp"

#include "wxl/offsets/WowClientDB.hpp"
#include "wxl/offsets/free/G.hpp"

namespace wxl_db2::tables
{
    namespace
    {
        static_assert(sizeof(client::GroundEffectTextureRec) == bindings::kGroundEffectTexture.recordSize);
        static_assert(sizeof(client::GroundEffectDoodadRec) == bindings::kGroundEffectDoodad.recordSize);

        Report g_texture, g_doodad;

        template <class Db>
        ClientTable View(Db* db)
        {
            return {&db->m_loaded, &db->m_numRecords, &db->m_maxID, &db->m_minID, &db->m_strings,
                    reinterpret_cast<void**>(&db->m_records), reinterpret_cast<void***>(&db->m_recordsById)};
        }

        // The slots of WowClientDB<T>'s virtuals a load calls: LoadRecords is the fourth.
        void* g_textureSlots[8] = {};
        void* g_doodadSlots[8] = {};
    }

    bool LoadGroundEffectTexture(void* db, const char* file, int32_t line)
    {
        auto* table = static_cast<client::WowClientDB_GroundEffectTextureRec*>(db);
        return LoadNative(bindings::kGroundEffectTexture, View(table), file, line, g_texture) == Outcome::Loaded;
    }

    bool LoadGroundEffectDoodad(void* db, const char* file, int32_t line)
    {
        auto* table = static_cast<client::WowClientDB_GroundEffectDoodadRec*>(db);
        return LoadNative(bindings::kGroundEffectDoodad, View(table), file, line, g_doodad) == Outcome::Loaded;
    }

    void AddGroundEffectTexture(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        auto* table = static_cast<client::WowClientDB_GroundEffectTextureRec*>(db);
        AddNative(bindings::kGroundEffectTexture, View(table), stringBytes, file, line, g_texture);
    }

    void AddGroundEffectDoodad(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        auto* table = static_cast<client::WowClientDB_GroundEffectDoodadRec*>(db);
        AddNative(bindings::kGroundEffectDoodad, View(table), stringBytes, file, line, g_doodad);
    }

    void LoadGroundEffectTextureTable(void* db, const char* file, int32_t line)
    {
        native::WowClientDB_Common_GroundEffectTextureRec_Load(static_cast<client::WowClientDB_GroundEffectTextureRec*>(db),
                                                               nullptr, file, line);
    }

    void LoadGroundEffectDoodadTable(void* db, const char* file, int32_t line)
    {
        native::WowClientDB_Common_GroundEffectDoodadRec_Load(static_cast<client::WowClientDB_GroundEffectDoodadRec*>(db),
                                                              nullptr, file, line);
    }

    void LoadStockImageGroundEffectTables(const char* file, int32_t line)
    {
        namespace off = wxl::offsets;
        auto* texture = reinterpret_cast<client::WowClientDB_GroundEffectTextureRec*>(off::g_groundEffectTextureDB);
        auto* doodad = reinterpret_cast<client::WowClientDB_GroundEffectDoodadRec*>(off::g_groundEffectDoodadDB);
        g_textureSlots[3] = reinterpret_cast<void*>(off::WowClientDB_GroundEffectTextureRec::LoadRecords);
        g_doodadSlots[3] = reinterpret_cast<void*>(off::WowClientDB_GroundEffectDoodadRec::LoadRecords);
        client::WowClientDB_Base* bases[2] = {texture, doodad};
        void** slots[2] = {g_textureSlots, g_doodadSlots};
        for (int k = 0; k < 2; ++k)
            if (!bases[k]->vftable)
                bases[k]->vftable = slots[k], bases[k]->m_minID = 0xFFFFFFF, bases[k]->m_maxID = -1;
        LoadGroundEffectTextureTable(texture, file, line);
        LoadGroundEffectDoodadTable(doodad, file, line);
    }

    const Report& GroundEffectTextureReport() { return g_texture; }
    const Report& GroundEffectDoodadReport() { return g_doodad; }
}
