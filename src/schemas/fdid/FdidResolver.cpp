// SPDX-License-Identifier: GPL-3.0-or-later
// The path tables, loaded once; lookups afterwards only read them.

#include "FdidResolver.hpp"

#include "table/Db2Table.hpp"
#include "table/Wdc123File.hpp"

#include "wxl/Extension.hpp"

#include <cctype>
#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::fdid
{
    namespace
    {
        // Both *FilePath.db2 decode to {id, path string offset}.
        struct PathRow
        {
            uint32_t id;
            int32_t path;
        };
        constexpr uint32_t kPathSlots[] = { offsetof(PathRow, path) };

        constexpr Field kTextureFileDataFields[] = {
            { "ID" }, { "UsageType" }, { "MaterialResourcesID" },
        };
        constexpr Definition kTextureFileData{
            "texturefiledata", "DBFilesClient\\texturefiledata.db2", 0xBD7C74C2u, kTextureFileDataFields,
        };

        // TextureFileData.UsageType: 0 a material's base texture, 1 its specular map (_s), 2 its emissive map (_e).
        constexpr uint32_t kEmissiveUsageType = 2; // tried when the hinted usage type is absent

        using UsageList = std::vector<std::pair<uint32_t, uint32_t>>; // usage type, FileDataID
        using StemMap = std::unordered_map<std::string, uint32_t, TransparentStringHash, std::equal_to<>>;

        Wdc123Table<PathRow> g_texturePaths{kPathSlots};
        Wdc123Table<PathRow> g_modelPaths{kPathSlots};
        Table g_textureData;
        std::unordered_map<uint32_t, UsageList> g_texturesByMaterial;
        StemMap g_modelIdByStem;
        std::once_flag g_loadOnce;
        bool g_ready = false;

        /// Lowercase, backslashes, no extension: every spelling of one path gives the same key.
        void NormalizeStem(const char* path, std::string& out)
        {
            out.clear();
            for (const char* p = path; *p; ++p)
                out.push_back(*p == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
            const size_t dot = out.find_last_of('.');
            const size_t sep = out.find_last_of('\\');
            if (dot != std::string::npos && (sep == std::string::npos || dot > sep)) out.resize(dot);
        }

        void IndexMaterials()
        {
            std::string error;
            if (!g_textureData.Load(kTextureFileData, &error))
                wxl::Log(WXL_LOG_WARN, "db2-fdid: TextureFileData did not decode (%s); every lookup keyed on a"
                                       " material resource id will resolve to nothing",
                         error.empty() ? "no reason given" : error.c_str());

            const size_t usage = g_textureData.FieldIndex("UsageType");
            const size_t material = g_textureData.FieldIndex("MaterialResourcesID");
            for (const wdc5::Row& row : g_textureData.Rows())
                g_texturesByMaterial[g_textureData.Value(row, material)].push_back({g_textureData.Value(row, usage), row.id});
        }

        void IndexModelStems()
        {
            g_modelIdByStem.reserve(g_modelPaths.RowCount());
            for (uint32_t i = 0; i < g_modelPaths.RowCount(); ++i)
            {
                const PathRow* row = g_modelPaths.At(i);
                if (!row) continue;
                const char* path = g_modelPaths.Str(static_cast<uint32_t>(row->path));
                if (!path || !*path) continue;
                // First spelling wins: rows sharing a stem differ only by extension.
                std::string stem;
                NormalizeStem(path, stem);
                g_modelIdByStem.emplace(std::move(stem), row->id);
            }
        }

        void LoadTables()
        {
            g_texturePaths.Load("TextureFilePath.db2");
            g_modelPaths.Load("ModelFilePath.db2");
            IndexMaterials();
            IndexModelStems();

            wxl::Log(WXL_LOG_INFO, "db2-fdid: loaded texpath=%u model=%u texdata=%zu (MRID index=%zu, model stems=%zu)",
                     g_texturePaths.RowCount(), g_modelPaths.RowCount(), g_textureData.Rows().size(),
                     g_texturesByMaterial.size(), g_modelIdByStem.size());

            g_ready = g_texturePaths.RowCount() != 0 || g_modelPaths.RowCount() != 0;
            if (!g_ready) wxl::Log(WXL_LOG_WARN, "db2-fdid: no path tables loaded; FileDataID resolution disabled");
        }

        bool EnsureLoaded()
        {
            std::call_once(g_loadOnce, LoadTables);
            return g_ready;
        }

        const char* PathOf(const Wdc123Table<PathRow>& table, uint32_t fileDataId)
        {
            const PathRow* row = table.Find(static_cast<int32_t>(fileDataId));
            const char* path = row ? table.Str(static_cast<uint32_t>(row->path)) : nullptr;
            return path && *path ? path : nullptr;
        }

        const char* Resolve(uint32_t fileDataId)
        {
            if (fileDataId == 0 || !EnsureLoaded()) return nullptr;
            const char* path = PathOf(g_texturePaths, fileDataId);
            return path ? path : PathOf(g_modelPaths, fileDataId);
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

    const char* ResolveTexture(uint32_t fileDataId) { return Resolve(fileDataId); }
    const char* ResolveModel(uint32_t fileDataId) { return Resolve(fileDataId); }

    const char* ResolveMaterialTexture(uint32_t materialResourcesId, uint32_t usageHint)
    {
        if (!EnsureLoaded()) return nullptr;
        const uint32_t fileDataId = TextureForMaterial(materialResourcesId, usageHint);
        return fileDataId ? Resolve(fileDataId) : nullptr;
    }

    uint32_t ResolveModelId(const char* modelPath)
    {
        if (!modelPath || !*modelPath || !EnsureLoaded()) return 0;
        thread_local std::string t_stem; // keeps its capacity between calls
        NormalizeStem(modelPath, t_stem);
        const auto it = g_modelIdByStem.find(std::string_view(t_stem));
        return it == g_modelIdByStem.end() ? 0 : it->second;
    }
}
