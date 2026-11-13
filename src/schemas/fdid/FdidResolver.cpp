// SPDX-License-Identifier: GPL-3.0-or-later
// Names from the content packs; TextureFileData's materials loaded once, lookups afterwards only read them.

#include "FdidResolver.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "names/PackNames.hpp"
#include "table/Db2Table.hpp"

#include "wxl/Log.hpp"

#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace wxl;

namespace wxl_db2::fdid
{
    namespace
    {
        constexpr Field kTextureFileDataFields[] = {
            { "ID" }, { "UsageType" }, { "MaterialResourcesID" },
        };
        constexpr Definition kTextureFileData{
            "texturefiledata", "DBFilesClient\\texturefiledata.db2", 0xBD7C74C2u, kTextureFileDataFields,
        };

        // TextureFileData.UsageType: 0 a material's base texture, 1 its specular map (_s), 2 its emissive map (_e).
        constexpr uint32_t kEmissiveUsageType = 2; // tried when the hinted usage type is absent

        using UsageList = std::vector<std::pair<uint32_t, uint32_t>>; // usage type, FileDataID

        Table g_textureData;
        std::unordered_map<uint32_t, UsageList> g_texturesByMaterial;
        std::once_flag g_loadOnce;

        void IndexMaterials()
        {
            const Stopwatch watch;
            std::string error;
            if (!g_textureData.Load(kTextureFileData, &error))
            {
                Log::Warn("db2-fdid: TextureFileData did not decode ({}); every lookup keyed on a material resource id"
                          " will resolve to nothing", error.empty() ? "no reason given" : error.c_str());
                return;
            }
            const size_t usage = g_textureData.FieldIndex("UsageType");
            const size_t material = g_textureData.FieldIndex("MaterialResourcesID");
            for (const wdc5::Row& row : g_textureData.Rows())
                g_texturesByMaterial[g_textureData.Value(row, material)].push_back({g_textureData.Value(row, usage), row.id});
            Log::Info("db2-fdid: TextureFileData {} rows, {} materials; read, decoded and indexed in {:.2f} ms",
                      g_textureData.Rows().size(), g_texturesByMaterial.size(), watch.Ms());
        }

        uint32_t TextureForMaterial(uint32_t materialResourcesId, uint32_t usageHint)
        {
            const auto it = g_texturesByMaterial.find(materialResourcesId);
            if (it == g_texturesByMaterial.end()) return 0;
            for (uint32_t usage : { usageHint, kEmissiveUsageType })
                for (const auto& [type, fileDataId] : it->second)
                    if (type == usage) return fileDataId;
            return it->second[0].second;
        }
    }

    const char* Name(uint32_t fileDataId) { return fileDataId ? names::Name(fileDataId) : nullptr; }

    int NameOr(uint32_t fileDataId, const char* extension, char* out, uint32_t size)
    {
        return names::NameOr(fileDataId, extension, out, size) ? 1 : 0;
    }

    const char* ResolveMaterialTexture(uint32_t materialResourcesId, uint32_t usageHint)
    {
        // An exception out of the load leaves no material indexed, once (std::call_once would run it again and rethrow).
        std::call_once(g_loadOnce, [] {
            guard::Contained(IndexMaterials, [](const char* what) {
                g_texturesByMaterial.clear();
                Log::Warn("db2-fdid: TextureFileData.db2 is refused ({}); every lookup keyed on a material resource id"
                          " will resolve to nothing", what);
            });
        });
        const uint32_t fileDataId = TextureForMaterial(materialResourcesId, usageHint);
        return fileDataId ? Name(fileDataId) : nullptr;
    }

    uint32_t ResolveModelId(const char* modelPath) { return names::ModelId(modelPath); }
}
