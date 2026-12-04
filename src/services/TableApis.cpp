// SPDX-License-Identifier: GPL-3.0-or-later
// The function tables of every catalogue table, by table id: one TableApi per table of the generated list.

#include "TableApis.hpp"

#include "TableApi.hpp"
#include "catalog/gen/Catalog.gen.hpp"

#include <iterator>

namespace wxl_db2
{
    namespace
    {
        /// One table: its entry and the way to its function table.
        struct Slot
        {
            const catalog::Entry* entry;
            const void* (*get)();
        };

        template <const catalog::Entry* E, class Api>
        const void* ApiOf()
        {
            return &TableApi<E, Api>::Get();
        }

#define WXL_DB2_TABLE_SLOT(Table, Api, Row) { &catalog::k##Table, &ApiOf<&catalog::k##Table, Api> },
        constexpr Slot kSlots[] = { WXL_DB2_CATALOG_TABLES(WXL_DB2_TABLE_SLOT) };
#undef WXL_DB2_TABLE_SLOT

        static_assert(std::size(kSlots) == std::size(catalog::kTables), "a slot per table of the catalogue");
    }

    const void* FindTableApi(uint32_t id, uint32_t version)
    {
        for (const Slot& slot : kSlots)
            if (slot.entry->id == id) return version > slot.entry->apiVersion ? nullptr : slot.get();
        return nullptr;
    }
}
