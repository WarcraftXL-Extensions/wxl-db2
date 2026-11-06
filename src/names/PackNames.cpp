// SPDX-License-Identifier: GPL-3.0-or-later
// Names by FileDataID (names/PackNames.hpp): the listfiles read through the client's file layer, one pack each.

#include "names/PackNames.hpp"
#include "names/DiskFiles.hpp"
#include "names/FdidPacks.hpp"

#include "wxl/Log.hpp"
#include "wxl/offsets/CMap.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace wxl_db2::names
{
    namespace
    {
        namespace stock
        {
            inline const auto SFileOpenFile = reinterpret_cast<::wxl::offsets::SFileOpenFileFn>(::wxl::offsets::SFileOpenFile);
            inline const auto SFileGetFileSize = reinterpret_cast<::wxl::offsets::SFileGetFileSizeFn>(::wxl::offsets::SFileGetFileSize);
            inline const auto SFileReadFile = reinterpret_cast<::wxl::offsets::SFileReadFileFn>(::wxl::offsets::SFileReadFile);
            inline const auto SFileCloseFile = reinterpret_cast<::wxl::offsets::SFileCloseFileFn>(::wxl::offsets::SFileCloseFile);
            // Read through a pointer: MSVC 14.51 binds a reference to a fixed-address array to the wrong object.
            inline const char* const CMap_mapName = reinterpret_cast<const char*>(::wxl::offsets::CMap::mapName);
        }

        constexpr const char* kRootListfile = "listfile.csv";
        constexpr uint32_t kPiece = 1u << 20;

        wxl::mem::Account g_account("db2.fdid");
        wxl::mem::Account g_modelAccount("db2.fdid.models");
        FdidPacks g_packs(g_account);
        std::recursive_mutex g_lock;
        char g_map[256] = {};
        char g_mapListfile[FdidPacks::kSourceSize] = {};
        char g_cacheFolder[kPathSize] = {};
        bool g_started = false;
        bool g_fullTold = false;

        /// A file of the client's archives (or folder archives), open while this lives.
        class ClientFile
        {
        public:
            explicit ClientFile(const char* name)
            {
                if (!stock::SFileOpenFile(name, &m_file))
                    m_file = nullptr;
            }
            ~ClientFile()
            {
                if (m_file)
                    stock::SFileCloseFile(m_file);
            }
            ClientFile(const ClientFile&) = delete;
            ClientFile& operator=(const ClientFile&) = delete;

            bool Open() const { return m_file != nullptr; }

            /// Its size; false past 4 GB or when the layer cannot tell.
            bool Size(uint32_t& size) const
            {
                uint32_t high = 0;
                size = stock::SFileGetFileSize(m_file, &high);
                return high == 0 && size != 0xFFFFFFFFu;
            }

            /// `size` bytes in order into `to`.
            bool Read(uint8_t* to, uint32_t size) const
            {
                for (uint32_t at = 0; at < size;)
                {
                    const uint32_t want = size - at < kPiece ? size - at : kPiece;
                    uint32_t got = 0;
                    stock::SFileReadFile(m_file, to + at, want, &got, nullptr, 0);
                    if (got == 0)
                        return false;
                    at += got;
                }
                return true;
            }

        private:
            void* m_file = nullptr;
        };

        /// The hash naming a listfile's cache, read in pieces (the whole listfile is read only to build).
        bool HashOf(const char* name, uint64_t& hash, uint32_t& size)
        {
            const ClientFile file(name);
            if (!file.Open() || !file.Size(size))
                return false;
            std::vector<uint8_t> piece(size < kPiece ? size : kPiece);
            hash = kFnvStart;
            for (uint32_t at = 0; at < size;)
            {
                const uint32_t want = size - at < kPiece ? size - at : kPiece;
                if (!file.Read(piece.data(), want))
                    return false;
                hash = Fnv1a64Piece(hash, {piece.data(), want});
                at += want;
            }
            return true;
        }

        bool ReadWhole(const char* name, std::vector<uint8_t>& out)
        {
            const ClientFile file(name);
            uint32_t size = 0;
            if (!file.Open() || !file.Size(size))
                return false;
            out.resize(size);
            return file.Read(out.data(), size);
        }

        /// One listfile's pack, from the cache when it holds this listfile's index, else built and cached.
        void AddPack(const char* name)
        {
            uint64_t hash = 0;
            uint32_t size = 0;
            if (!HashOf(name, hash, size))
                return;
            const char* folder = g_cacheFolder[0] ? g_cacheFolder : nullptr;
            PackInfo info;
            PackAdded added = g_packs.AddCached(name, hash, size, folder, info);
            if (added == PackAdded::NoCache)
            {
                std::vector<uint8_t> listfile;
                if (!ReadWhole(name, listfile))
                    return wxl::Log::Warn("names: {} could not be read", name);
                added = g_packs.AddBuilt(name, listfile, folder, info);
            }
            switch (added)
            {
            case PackAdded::Cached:
                return wxl::Log::Info("names: {}: {} rows from the cache, {} bytes kept", name, info.rows, info.keptBytes);
            case PackAdded::Built:
                return wxl::Log::Info("names: {}: {} rows built{}, {} bytes kept", name, info.rows,
                                      info.written ? " and cached" : " (cache not written)", info.keptBytes);
            case PackAdded::Known:
                return wxl::Log::Debug("names: {}: the same listfile as a pack already kept", name);
            case PackAdded::Full:
                if (!g_fullTold)
                    wxl::Log::Warn("names: {}: {} packs already kept, left out", name, FdidPacks::kPacks);
                g_fullTold = true;
                return;
            default:
                return wxl::Log::Warn("names: {}: its index did not open", name);
            }
        }

        /// Packs found on the first lookup after a map loads: the map's own listfile, then (once a session) the
        /// data's root one. The current map's pack is looked in first, then the root's, then the other maps'.
        void FindPacks()
        {
            const char* map = stock::CMap_mapName;
            if (g_started && std::strncmp(map, g_map, sizeof g_map) == 0)
                return;
            const bool first = !g_started;
            g_started = true;
            if (first)
            {
                char folder[kPathSize];
                if (ModuleFolder(folder))
                    std::snprintf(g_cacheFolder, sizeof g_cacheFolder, "%s\\cache", folder);
                else
                    wxl::Log::Warn("names: the extension's folder is unknown: indexes are not cached");
            }
            std::snprintf(g_map, sizeof g_map, "%s", map);
            g_mapListfile[0] = '\0';
            if (g_map[0])
            {
                std::snprintf(g_mapListfile, sizeof g_mapListfile, "World\\Maps\\%s\\listfile.csv", g_map);
                if (!g_packs.Has(g_mapListfile))
                    AddPack(g_mapListfile);
            }
            if (first)
                AddPack(kRootListfile);
            const char* const order[] = {g_mapListfile, kRootListfile};
            g_packs.Order(order);
        }

        // --- model and map object paths back to their ids, for the callers that hold a path ---

        using StemMap = std::unordered_map<std::string, uint32_t>;
        StemMap g_models;
        uint32_t g_modelsFrom = ~0u;   // the pack count the stems were built from
        size_t g_modelBytes = 0;

        /// Lowercase, backslashes, no extension: every spelling of one path gives the same key.
        void Stem(std::string_view path, std::string& out)
        {
            out.clear();
            for (char c : path)
                out.push_back(c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            const size_t dot = out.find_last_of('.');
            const size_t sep = out.find_last_of('\\');
            if (dot != std::string::npos && (sep == std::string::npos || dot > sep))
                out.resize(dot);
        }

        bool IsModel(std::string_view path)
        {
            const size_t dot = path.find_last_of('.');
            if (dot == std::string_view::npos)
                return false;
            std::string ext(path.substr(dot + 1));
            for (char& c : ext)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return ext == "m2" || ext == "mdx" || ext == "mdl" || ext == "wmo";
        }

        void IndexModels()
        {
            if (g_modelsFrom == g_packs.Packs())
                return;
            g_modelAccount.Free(g_modelBytes);
            g_models.clear();
            std::string stem;
            // The first pack naming a stem wins; packs as added, so the first map's own names come first.
            g_packs.ForEachName([&](uint32_t id, const char* path) {
                if (IsModel(path))
                {
                    Stem(path, stem);
                    g_models.emplace(stem, id);
                }
            });
            g_modelBytes = 0;
            for (const auto& [key, id] : g_models)
                g_modelBytes += key.capacity() + sizeof(id) + 2 * sizeof(void*);
            g_modelAccount.Load(0, g_modelBytes);
            g_modelsFrom = g_packs.Packs();
            wxl::Log::Info("names: {} model paths indexed back to their ids, {} bytes", g_models.size(), g_modelBytes);
        }
    }

    const char* Name(uint32_t id)
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        return g_packs.Name(id);
    }

    bool NameOr(uint32_t id, const char* extension, char* out, uint32_t size)
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        return g_packs.NameOrFallback(id, extension, out, size);
    }

    uint32_t ModelId(const char* path)
    {
        if (!path || !*path)
            return 0;
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        IndexModels();
        std::string stem;
        Stem(path, stem);
        const auto it = g_models.find(stem);
        return it == g_models.end() ? 0 : it->second;
    }

    uint32_t Packs()
    {
        const std::lock_guard<std::recursive_mutex> hold(g_lock);
        FindPacks();
        return g_packs.Packs();
    }
}
