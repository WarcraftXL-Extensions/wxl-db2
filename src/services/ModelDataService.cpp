// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.modeldata: ModelFileData rows by FileDataID or by model path.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/ModelDataApi.h"
#include "schemas/fdid/FdidResolver.hpp"
#include "schemas/model/ModelStore.hpp"

#include "api/Services.hpp"

#include <algorithm>

using namespace wxl;

namespace wxl_db2
{
    namespace
    {
        int __cdecl Loaded() { return model::Status().loaded ? 1 : 0; }
        const char* __cdecl Error() { return model::Status().error.c_str(); }
        uint32_t __cdecl RowCount() { return model::Status().rows; }
        uint32_t __cdecl FileDataIdForPath(const char* modelPath) { return fdid::ResolveModelId(modelPath); }

        int __cdecl Lookup(uint32_t fileDataId, WXL_ModelFileData* out)
        {
            model::ModelFileData row;
            if (!out || !model::Lookup(fileDataId, row)) return 0;
            out->fileDataId = row.fileDataId;
            out->flags = row.flags;
            out->lodCount = row.lodCount;
            out->modelResourcesId = row.modelResourcesId;
            std::copy(std::begin(row.geoBox), std::end(row.geoBox), out->geoBox);
            return 1;
        }

        int __cdecl LookupByPath(const char* modelPath, WXL_ModelFileData* out)
        {
            const uint32_t fileDataId = fdid::ResolveModelId(modelPath);
            return fileDataId ? Lookup(fileDataId, out) : 0;
        }

        static_assert(sizeof(WXL_ModelFileData::geoBox) / sizeof(float) == model::kGeoBoxValues);

        const WXL_ModelDataApi g_api = {
            sizeof(WXL_ModelDataApi), WXL_MODEL_DATA_API_VERSION,
            WXL_DB2_ENTRY(Loaded), WXL_DB2_ENTRY(Error), WXL_DB2_ENTRY(RowCount), WXL_DB2_ENTRY(FileDataIdForPath),
            WXL_DB2_ENTRY(Lookup), WXL_DB2_ENTRY(LookupByPath),
        };
    }

    void PublishModelData() { Publish<WXL_ModelDataApi>(&g_api); }
}
