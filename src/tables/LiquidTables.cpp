// SPDX-License-Identifier: GPL-3.0-or-later
// The liquid tables' bindings applied to the client's own table objects.

#include "tables/LiquidTables.hpp"

#include "client/Types.hpp"
#include "native/Natives.hpp"
#include "tables/gen/LiquidMaterialBinding.gen.hpp"
#include "tables/gen/LiquidTypeBinding.gen.hpp"

#include "wxl/offsets/WowClientDB.hpp"
#include "wxl/offsets/free/G.hpp"

namespace wxl_db2::tables
{
    namespace
    {
        static_assert(sizeof(client::LiquidTypeRec) == bindings::kLiquidType.recordSize);
        static_assert(sizeof(client::LiquidMaterialRec) == bindings::kLiquidMaterial.recordSize);

        Report g_type, g_material;

        template <class Db>
        ClientTable View(Db* db)
        {
            return {&db->m_loaded, &db->m_numRecords, &db->m_maxID, &db->m_minID, &db->m_strings,
                    reinterpret_cast<void**>(&db->m_records), reinterpret_cast<void***>(&db->m_recordsById)};
        }

        // The slots of WowClientDB<T>'s virtuals a load calls: LoadRecords is the fourth.
        void* g_typeSlots[8] = {};
        void* g_materialSlots[8] = {};
    }

    bool LoadLiquidType(void* db, const char* file, int32_t line)
    {
        auto* table = static_cast<client::WowClientDB_LiquidTypeRec*>(db);
        return LoadNative(bindings::kLiquidType, View(table), file, line, g_type) == Outcome::Loaded;
    }

    bool LoadLiquidMaterial(void* db, const char* file, int32_t line)
    {
        auto* table = static_cast<client::WowClientDB_LiquidMaterialRec*>(db);
        return LoadNative(bindings::kLiquidMaterial, View(table), file, line, g_material) == Outcome::Loaded;
    }

    void AddLiquidType(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        auto* table = static_cast<client::WowClientDB_LiquidTypeRec*>(db);
        AddNative(bindings::kLiquidType, View(table), stringBytes, file, line, g_type);
    }

    void AddLiquidMaterial(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        auto* table = static_cast<client::WowClientDB_LiquidMaterialRec*>(db);
        AddNative(bindings::kLiquidMaterial, View(table), stringBytes, file, line, g_material);
    }

    void LoadLiquidTypeTable(void* db, const char* file, int32_t line)
    {
        native::WowClientDB_Common_LiquidTypeRec_Load(static_cast<client::WowClientDB_LiquidTypeRec*>(db), nullptr, file, line);
    }

    void LoadLiquidMaterialTable(void* db, const char* file, int32_t line)
    {
        native::WowClientDB_Common_LiquidMaterialRec_Load(static_cast<client::WowClientDB_LiquidMaterialRec*>(db), nullptr,
                                                          file, line);
    }

    void LoadStockImageLiquidTables(const char* file, int32_t line)
    {
        namespace off = wxl::offsets;
        auto* type = reinterpret_cast<client::WowClientDB_LiquidTypeRec*>(off::g_liquidTypeDB);
        auto* material = reinterpret_cast<client::WowClientDB_LiquidMaterialRec*>(off::g_liquidMaterialDB);
        g_typeSlots[3] = reinterpret_cast<void*>(off::WowClientDB_LiquidTypeRec::LoadRecords);
        g_materialSlots[3] = reinterpret_cast<void*>(off::WowClientDB_LiquidMaterialRec::LoadRecords);
        client::WowClientDB_Base* bases[2] = {type, material};
        void** slots[2] = {g_typeSlots, g_materialSlots};
        for (int k = 0; k < 2; ++k)
            if (!bases[k]->vftable)
                bases[k]->vftable = slots[k], bases[k]->m_minID = 0xFFFFFFF, bases[k]->m_maxID = -1;
        LoadLiquidTypeTable(type, file, line);
        LoadLiquidMaterialTable(material, file, line);
    }

    const Report& LiquidTypeReport() { return g_type; }
    const Report& LiquidMaterialReport() { return g_material; }
}
