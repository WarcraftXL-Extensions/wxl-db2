// SPDX-License-Identifier: GPL-3.0-or-later
// ModelFileData, loaded whole on first use and answered by FileDataID.

#include "ModelStore.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/gen/ModelFileData.gen.hpp"

#include "wxl/Log.hpp"

#include <bit>
#include <mutex>

using namespace wxl;

namespace wxl_db2::model
{
    namespace
    {
        /// Field positions, resolved once so a lookup does no name search. The file data id is the row's id.
        struct Columns
        {
            size_t geoBox, flags, lodCount, modelResourcesId;
        };

        StoreStatus g_status;
        // Held for the session: every lookup reads it.
        catalog::Held g_table;
        Columns g_columns{};
        std::once_flag g_loadOnce;

        void Load()
        {
            const Stopwatch watch;
            std::string error;
            g_table = catalog::Hold(catalog::kModelFileData, &error);
            if (!g_table)
            {
                g_status.failed = true;
                g_status.error = error;
                Log::Warn("db2-modeldata: {}", error.c_str());
                return;
            }
            g_columns = { g_table->FieldIndex("GeoBox"), g_table->FieldIndex("Flags"), g_table->FieldIndex("LodCount"),
                          g_table->FieldIndex("ModelResourcesID") };
            g_status.loaded = true;
            g_status.rows = static_cast<uint32_t>(g_table->Rows().size());
            Log::Info("db2-modeldata: ModelFileData loaded ({} rows, layout=0x{:08x}) in {:.2f} ms", g_status.rows,
                     g_table->LayoutHash(), watch.Ms());
        }

        // An exception out of the load marks the table failed, once (std::call_once would run it again and rethrow).
        void EnsureLoaded()
        {
            std::call_once(g_loadOnce, [] {
                guard::Contained(Load, [](const char* what) {
                    g_status.loaded = false;
                    g_status.failed = true;
                    Log::Warn("db2-modeldata: ModelFileData.db2 is refused ({})", what);
                });
            });
        }
    }

    const StoreStatus& Status()
    {
        EnsureLoaded();
        return g_status;
    }

    bool Lookup(uint32_t fileDataId, ModelFileData& out)
    {
        EnsureLoaded();
        if (!g_status.loaded || fileDataId == 0) return false;
        const wdc5::Row* row = g_table->Find(fileDataId);
        if (!row) return false;

        out.fileDataId = row->id;
        out.flags = g_table->Value(*row, g_columns.flags);
        out.lodCount = g_table->Value(*row, g_columns.lodCount);
        out.modelResourcesId = g_table->Value(*row, g_columns.modelResourcesId);
        for (size_t i = 0; i < kGeoBoxValues; ++i) out.geoBox[i] = std::bit_cast<float>(g_table->Value(*row, g_columns.geoBox, i));
        return true;
    }
}
