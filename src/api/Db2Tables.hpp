// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.db2" service in C++: `Service<wxl_db2::Db2Tables> db2;`, then db2->Get<WXL_Db2ChrRacesApi>(). A consumer keeps a
// copy of it. The consumer includes the header of each table it asks for (api/tables/<Table>Api.h).

#ifndef WXL_DB2_TABLES_HPP
#define WXL_DB2_TABLES_HPP

#include "Db2Api.h"

#include <stdint.h>

namespace wxl_db2
{
    /// The table id and version a table's API is asked for (declared by each api/tables/<Table>Api.h).
    template <class Api>
    struct TableTraits;

    /// The catalogue's tables as typed function tables.
    class Db2Tables
    {
    public:
        Db2Tables() = default;
        explicit Db2Tables(const WXL_Db2Api* api) : m_api(api) {}

        /// Whether the service is there.
        explicit operator bool() const { return m_api != nullptr; }

        /// The function table of `Api` (e.g. WXL_Db2ChrRacesApi), for the version this header knows; null when the service
        /// is absent or does not hold the table at that version. The table stays valid for the process.
        template <class Api>
        const Api* Get() const
        {
            using Traits = TableTraits<Api>;
            if (!m_api || m_api->structSize < sizeof(WXL_Db2Api))
                return nullptr;
            return static_cast<const Api*>(m_api->Table(Traits::kId, Traits::kVersion));
        }

    private:
        const WXL_Db2Api* m_api = nullptr;
    };
}

#endif // WXL_DB2_TABLES_HPP
