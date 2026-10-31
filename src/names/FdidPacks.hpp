// SPDX-License-Identifier: GPL-3.0-or-later
// The content packs' FileDataID indexes: one per listfile, cached on disk by its hash, kept for the session.

#pragma once

#include "wxl-formats/FileDataIds.hpp"
#include "wxl-formats/Memory.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace wxl_db2::names
{
    /// FNV-1a 64 carried over pieces: Fnv1a64Piece(Fnv1a64Piece(kFnvStart, a), b) == wxl::formats::Fnv1a64(a + b).
    inline constexpr uint64_t kFnvStart = 0xCBF29CE484222325ULL;
    inline uint64_t Fnv1a64Piece(uint64_t hash, std::span<const uint8_t> bytes)
    {
        for (uint8_t b : bytes)
            hash = (hash ^ b) * 0x100000001B3ULL;
        return hash;
    }

    /// What adding a pack did.
    enum class PackAdded
    {
        Cached,  ///< index read from the cache folder
        Built,   ///< index built from the listfile (and written to the cache folder when `written`)
        Known,   ///< a pack of the same listfile bytes is already kept
        NoCache, ///< AddCached only: no cache of this hash
        Full,    ///< no room for another pack
        Failed,  ///< the built index did not open
    };

    struct PackInfo
    {
        uint32_t rows = 0;
        uint64_t listfileBytes = 0;
        uint64_t keptBytes = 0;
        bool written = false;
    };

    /// Lookups by id across packs, the first pack in the order (Order) naming it winning. Packs are added at load
    /// time (one buffer each, kept); Name() allocates nothing.
    class FdidPacks
    {
    public:
        static constexpr uint32_t kPacks = 8;
        static constexpr uint32_t kSourceSize = 260;

        explicit FdidPacks(wxl::mem::Account& account) : m_account(account) {}
        ~FdidPacks() { Clear(); }
        FdidPacks(const FdidPacks&) = delete;
        FdidPacks& operator=(const FdidPacks&) = delete;

        /// The cache file of a listfile hash: "<folder>\fdid-<hash, 16 hex digits>.idx".
        static bool CachePath(const char* folder, uint64_t hash, char (&out)[kSourceSize]);

        /// A pack from the cache folder when a cache of `hash` is there and its header names that hash.
        PackAdded AddCached(const char* source, uint64_t hash, uint64_t listfileBytes, const char* folder, PackInfo& info);

        /// A pack built from a listfile's bytes, its index written to the cache folder (null: not written).
        PackAdded AddBuilt(const char* source, std::span<const uint8_t> listfile, const char* folder, PackInfo& info);

        /// AddCached, else AddBuilt: the listfile already read whole.
        PackAdded Add(const char* source, std::span<const uint8_t> listfile, const char* folder, PackInfo& info);

        /// Whether a pack came from `source` (the listfile's name in the client's archives).
        bool Has(const char* source) const;

        /// Whether a pack of this listfile hash is kept.
        bool HasHash(uint64_t hash) const;

        /// Lookup order: the packs from `first` sources in that order, then the others as they were added.
        void Order(std::span<const char* const> first);

        /// The path of an id ('\' separators), or null when no pack names it.
        const char* Name(uint32_t id) const { return m_resolver.Name(id); }

        /// The path into `out` (`size` bytes), else the fallback "fdid\<id>.<extension>" and false; a path that
        /// does not fit gives the fallback too.
        bool NameOrFallback(uint32_t id, const char* extension, char* out, uint32_t size) const;

        /// Calls fn(id, path) for every row of every pack, the packs as they were added (an id named twice comes twice).
        template <class F>
        void ForEachName(F&& fn) const
        {
            for (uint32_t i = 0; i < m_count; ++i)
            {
                const auto* header = reinterpret_cast<const wxl::formats::FdidIndexHeader*>(m_packs[i].bytes.data());
                const auto* rows = reinterpret_cast<const wxl::formats::FdidRow*>(header + 1);
                const char* names = reinterpret_cast<const char*>(rows + header->count);
                for (uint32_t r = 0; r < header->count; ++r)
                    if (rows[r].name < header->namesSize)
                        fn(rows[r].id, names + rows[r].name);
            }
        }

        uint32_t Packs() const { return m_count; }

        /// Every pack let go (their bytes given back to the account).
        void Clear();

    private:
        struct Pack
        {
            char source[kSourceSize] = {};
            std::vector<uint8_t> bytes;
            wxl::formats::FdidIndex index;
        };

        PackAdded Keep(const char* source, std::vector<uint8_t>&& bytes, uint64_t listfileBytes, PackInfo& info);

        wxl::mem::Account& m_account;
        Pack m_packs[kPacks];
        uint32_t m_count = 0;
        wxl::formats::FdidResolver<kPacks> m_resolver;
    };
}
