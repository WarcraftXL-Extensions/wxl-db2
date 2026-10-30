// SPDX-License-Identifier: GPL-3.0-or-later
// The ModelFileData table: per-model facts kept beside the model file (LOD count, bounds, resources).

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace wxl_db2::model
{
    constexpr size_t kGeoBoxValues = 6; // min xyz, max xyz

    struct ModelFileData
    {
        uint32_t fileDataId = 0;
        uint32_t flags = 0;
        uint32_t lodCount = 0; // reduced skin profiles beyond the base one
        uint32_t modelResourcesId = 0;
        float geoBox[kGeoBoxValues]{};
    };

    struct StoreStatus
    {
        bool loaded = false;
        bool failed = false;
        std::string error;
        uint32_t rows = 0;
    };

    /// How the load went; the first call loads the table.
    const StoreStatus& Status();

    /// False when the table is absent or holds no row for this id.
    bool Lookup(uint32_t fileDataId, ModelFileData& out);
}
