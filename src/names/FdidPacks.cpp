// SPDX-License-Identifier: GPL-3.0-or-later
// The content packs' FileDataID indexes, cached by listfile hash (names/FdidPacks.hpp).

#include "names/FdidPacks.hpp"
#include "names/DiskFiles.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

namespace wxl_db2::names
{
    namespace
    {
        bool SameSource(const char* a, const char* b) { return _stricmp(a, b) == 0; }
    }

    bool FdidPacks::CachePath(const char* folder, uint64_t hash, char (&out)[kSourceSize])
    {
        const int n = std::snprintf(out, sizeof out, "%s\\fdid-%016llx.idx", folder, static_cast<unsigned long long>(hash));
        return n > 0 && n < static_cast<int>(sizeof out);
    }

    bool FdidPacks::Has(const char* source) const
    {
        for (uint32_t i = 0; i < m_count; ++i)
            if (SameSource(m_packs[i].source, source))
                return true;
        return false;
    }

    bool FdidPacks::HasHash(uint64_t hash) const
    {
        for (uint32_t i = 0; i < m_count; ++i)
            if (m_packs[i].index.SourceHash() == hash)
                return true;
        return false;
    }

    PackAdded FdidPacks::Keep(const char* source, std::vector<uint8_t>&& bytes, uint64_t listfileBytes, PackInfo& info)
    {
        Pack& pack = m_packs[m_count];
        pack.bytes = std::move(bytes);
        if (!pack.index.Open(pack.bytes))
        {
            pack.bytes = {};
            return PackAdded::Failed;
        }
        std::snprintf(pack.source, sizeof pack.source, "%s", source);
        ++m_count;
        m_resolver.Add(pack.index);
        info.rows = static_cast<uint32_t>(pack.index.Count());
        info.listfileBytes = listfileBytes;
        info.keptBytes = pack.bytes.size();
        m_account.Load(listfileBytes, pack.bytes.size());
        return PackAdded::Built;
    }

    PackAdded FdidPacks::AddCached(const char* source, uint64_t hash, uint64_t listfileBytes, const char* folder, PackInfo& info)
    {
        info = {};
        if (HasHash(hash))
            return PackAdded::Known;
        if (m_count == kPacks)
            return PackAdded::Full;
        char path[kSourceSize];
        std::vector<uint8_t> bytes;
        if (!folder || !CachePath(folder, hash, path) || !ReadDiskFile(path, bytes))
            return PackAdded::NoCache;
        wxl::formats::FdidIndex probe;
        if (!probe.Open(bytes) || probe.SourceHash() != hash)
            return PackAdded::NoCache;
        const PackAdded kept = Keep(source, std::move(bytes), listfileBytes, info);
        return kept == PackAdded::Built ? PackAdded::Cached : PackAdded::NoCache;
    }

    PackAdded FdidPacks::AddBuilt(const char* source, std::span<const uint8_t> listfile, const char* folder, PackInfo& info)
    {
        info = {};
        const uint64_t hash = wxl::formats::Fnv1a64(listfile);
        if (HasHash(hash))
            return PackAdded::Known;
        if (m_count == kPacks)
            return PackAdded::Full;
        std::vector<uint8_t> bytes = wxl::formats::BuildFdidIndex(
            std::string_view(reinterpret_cast<const char*>(listfile.data()), listfile.size()), hash);
        char path[kSourceSize];
        const bool written = folder && MakeFolder(folder) && CachePath(folder, hash, path) && WriteDiskFile(path, bytes);
        const PackAdded kept = Keep(source, std::move(bytes), listfile.size(), info);
        info.written = kept == PackAdded::Built && written;
        return kept;
    }

    PackAdded FdidPacks::Add(const char* source, std::span<const uint8_t> listfile, const char* folder, PackInfo& info)
    {
        const PackAdded cached = AddCached(source, wxl::formats::Fnv1a64(listfile), listfile.size(), folder, info);
        return cached == PackAdded::NoCache ? AddBuilt(source, listfile, folder, info) : cached;
    }

    bool FdidPacks::NameOrFallback(uint32_t id, const char* extension, char* out, uint32_t size) const
    {
        if (!out || !size)
            return false;
        if (const char* name = Name(id))
        {
            const size_t length = std::strlen(name);
            if (length < size)
                return std::memcpy(out, name, length + 1), true;
        }
        char fallback[32];
        wxl::formats::FallbackName(id, extension ? extension : "", fallback);
        const size_t length = std::strlen(fallback);
        const size_t kept = length < size ? length : size - 1;
        std::memcpy(out, fallback, kept);
        out[kept] = '\0';
        return false;
    }

    void FdidPacks::Order(std::span<const char* const> first)
    {
        bool taken[kPacks] = {};
        m_resolver = {};
        for (const char* source : first)
            for (uint32_t i = 0; i < m_count; ++i)
                if (!taken[i] && SameSource(m_packs[i].source, source))
                    taken[i] = true, m_resolver.Add(m_packs[i].index);
        for (uint32_t i = 0; i < m_count; ++i)
            if (!taken[i])
                m_resolver.Add(m_packs[i].index);
    }

    void FdidPacks::Clear()
    {
        for (uint32_t i = 0; i < m_count; ++i)
        {
            m_account.Free(m_packs[i].bytes.size());
            m_packs[i].bytes = {};
            m_packs[i].index = {};
            m_packs[i].source[0] = '\0';
        }
        m_count = 0;
        m_resolver = {};
    }
}
