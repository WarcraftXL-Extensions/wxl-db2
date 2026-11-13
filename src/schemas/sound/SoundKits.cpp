// SPDX-License-Identifier: GPL-3.0-or-later
// SoundKit and SoundKitEntry: declarations, the entries by kit, and a kit translated to the client's.

#include "SoundKits.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "names/PackNames.hpp"

#include "wxl/Log.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <mutex>

namespace wxl_db2::sound
{
    namespace
    {
        // 12.1.7 (layout A7FB0451): the id in the id list, then 16 fields.
        constexpr Field kKitFields[] = {
            { "SoundType" }, { "VolumeFloat" }, { "Flags" }, { "MinDistance" }, { "DistanceCutoff" }, { "EAXDef" },
            { "SoundKitAdvancedID" }, { "VolumeVariationPlus" }, { "VolumeVariationMinus" }, { "PitchVariationPlus" },
            { "PitchVariationMinus" }, { "DialogType" }, { "PitchAdjust" }, { "BusOverwriteID" }, { "MaxInstances" },
            { "SoundMixGroupID" },
        };
        // 12.1.7 (layout 8F82FF7D): the id in the id list, then 5 fields.
        constexpr Field kEntryFields[] = {
            { "SoundKitID" }, { "FileDataID" }, { "Frequency" }, { "Volume" }, { "PlayerConditionID" },
        };
        // Any layout of these fields: a map's export rewrites the tables (its layout hash may differ).
        constexpr Definition kKitTable = { "soundkit", "soundkit.db2", 0, kKitFields };
        constexpr Definition kEntryTable = { "soundkitentry", "soundkitentry.db2", 0, kEntryFields };

        float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }
    }

    bool KitTables::Load(std::string* error)
    {
        if (!m_kits.Load(kKitTable, error) || !m_entries.Load(kEntryTable, error))
            return false;
        Index();
        return InRange(error);
    }

    bool KitTables::LoadBytes(const void* kits, size_t kitBytes, const void* entries, size_t entryBytes, std::string* error)
    {
        if (!m_kits.LoadBytes(kKitTable, kits, kitBytes, error) || !m_entries.LoadBytes(kEntryTable, entries, entryBytes, error))
            return false;
        Index();
        return InRange(error);
    }

    // A kit id past kMaxKitId (a damaged row) would size the client's kit array past what its allocator gives.
    bool KitTables::InRange(std::string* error)
    {
        if (m_maxId <= kMaxKitId)
            return true;
        if (error)
            *error = "soundkit.db2: a kit id of " + std::to_string(m_maxId) + " is past the " + std::to_string(kMaxKitId) +
                     " the client's kit array may hold";
        m_byKit.clear();
        m_maxId = 0;
        return false;
    }

    void KitTables::Index()
    {
        m_byKit.clear();
        const auto& rows = m_entries.Rows();
        m_byKit.reserve(rows.size());
        for (uint32_t r = 0; r < rows.size(); ++r)
            m_byKit.emplace_back(m_entries.Value(rows[r], size_t(0)), r);
        // A kit's entries by entry id: the same order whatever order a file (a map's export) lists them in.
        std::sort(m_byKit.begin(), m_byKit.end(), [&](const auto& a, const auto& b) {
            return a.first != b.first ? a.first < b.first : rows[a.second].id < rows[b.second].id;
        });
        m_byKit.shrink_to_fit();
        m_maxId = 0;
        for (const wdc5::Row& row : m_kits.Rows())
            m_maxId = std::max(m_maxId, row.id);
    }

    size_t KitTables::Bytes() const
    {
        return m_byKit.capacity() * sizeof(m_byKit[0]);
    }

    bool KitTables::Find(uint32_t id, Kit& out) const
    {
        const wdc5::Row* row = m_kits.Find(id);
        if (!row)
            return false;
        out = Kit{};
        out.id = id;
        out.soundType = m_kits.Value(*row, size_t(0));
        out.volume = AsFloat(m_kits.Value(*row, size_t(1)));
        out.flags = m_kits.Value(*row, size_t(2));
        out.minDistance = AsFloat(m_kits.Value(*row, size_t(3)));
        out.distanceCutoff = AsFloat(m_kits.Value(*row, size_t(4)));
        out.advancedId = m_kits.Value(*row, size_t(6));
        auto it = std::lower_bound(m_byKit.begin(), m_byKit.end(), id, [](const auto& p, uint32_t k) { return p.first < k; });
        const auto& rows = m_entries.Rows();
        for (; it != m_byKit.end() && it->first == id; ++it)
        {
            const wdc5::Row& e = rows[it->second];
            KitFile f;
            f.entryId = e.id;
            f.fileDataId = m_entries.Value(e, size_t(1));
            // Frequency<u8>: a pallet stores 32 bits, other bits may lie above the 8 (12.1.7: 0x0082FE01 for 1).
            f.frequency = m_entries.Value(e, size_t(2)) & 0xFF;
            f.volume = AsFloat(m_entries.Value(e, size_t(3)));
            f.condition = m_entries.Value(e, size_t(4));
            out.files.push_back(f);
        }
        return true;
    }

    ClientKit Translate(const Kit& kit, NameFn name)
    {
        ClientKit c;
        c.id = static_cast<int32_t>(kit.id);
        c.minDistance = kit.minDistance;
        c.distanceCutoff = kit.distanceCutoff;
        c.flags = kit.flags & kClientFlags;
        // The entries under no player condition; all of them when every entry has one (the client has no conditions).
        const bool anyFree = std::any_of(kit.files.begin(), kit.files.end(), [](const KitFile& f) { return f.condition == 0; });
        float volumes = 0.0f;
        for (const KitFile& f : kit.files)
        {
            if (anyFree && f.condition)
            {
                ++c.conditional;
                continue;
            }
            if (c.numFiles == static_cast<int32_t>(kClientFiles))
            {
                ++c.leftOut;
                continue;
            }
            const char* path = name ? name(f.fileDataId) : nullptr;
            if (path && *path)
                c.files[c.numFiles] = path;
            else
            {
                char fallback[32];
                std::snprintf(fallback, sizeof fallback, "fdid\\%u.ogg", f.fileDataId);
                c.files[c.numFiles] = fallback;
                ++c.unnamed;
            }
            // A weight of 0 never wins the client's weighted pick (VSOUNDKITDEF::SelectFile): 1 at least.
            c.frequencies[c.numFiles] = f.frequency ? static_cast<int32_t>(f.frequency) : 1;
            volumes += f.volume;
            ++c.numFiles;
        }
        // One volume a kit in the client: the kit's, times its kept entries' mean.
        c.volume = kit.volume * (c.numFiles ? volumes / static_cast<float>(c.numFiles) : 1.0f);
        return c;
    }

    namespace
    {
        KitTables g_tables;
        bool g_loaded = false;
        std::once_flag g_once;

        void LoadOnce()
        {
            // An exception out of the load leaves no retail kit, once (std::call_once would run it again and rethrow).
            std::call_once(g_once, [] {
                guard::Contained(
                    [] {
                        const Stopwatch watch;
                        std::string error;
                        g_loaded = g_tables.Load(&error);
                        if (g_loaded)
                            wxl::Log::Info("sound: SoundKit.db2 {} kits (ids up to {}), SoundKitEntry.db2 {} entries; {} bytes of index; "
                                           "read, decoded and indexed in {:.2f} ms", g_tables.Kits(), g_tables.MaxId(),
                                           g_tables.Entries(), g_tables.Bytes(), watch.Ms());
                        else
                            wxl::Log::Info("sound: no retail kits ({}): only the client's SoundEntries play", error.c_str());
                    },
                    [](const char* what) {
                        g_loaded = false;
                        wxl::Log::Warn("sound: the retail kits are refused ({}): only the client's SoundEntries play", what);
                    });
            });
        }

        const char* NameOf(uint32_t id) { return names::Name(id); }
    }

    bool FindKit(uint32_t id, Kit& out)
    {
        LoadOnce();
        return g_loaded && g_tables.Find(id, out);
    }

    bool FindClientKit(uint32_t id, ClientKit& out)
    {
        Kit kit;
        if (!FindKit(id, kit))
            return false;
        out = Translate(kit, &NameOf);
        return true;
    }

    uint32_t MaxKitId()
    {
        LoadOnce();
        return g_loaded ? g_tables.MaxId() : 0;
    }

    bool KitsLoaded()
    {
        LoadOnce();
        return g_loaded;
    }
}
