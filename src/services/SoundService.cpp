// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.sound: a kit as the client's sound engine plays it, the client's own SoundEntries row or a retail kit.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/SoundApi.h"
#include "schemas/sound/KitServer.hpp"
#include "schemas/sound/SoundKits.hpp"

#include "api/Services.hpp"

#include "wxl/wxl.hpp"
#include "wxl/offsets/free/G.hpp"

#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

using namespace wxl;

namespace wxl_db2
{
    namespace
    {
        // SoundEntriesRec (3.3.5, 0x78 bytes): the fields SI2::InitSoundKitLookup (Wow.exe 0x004CD4A0) reads.
        struct SoundEntriesRec
        {
            int32_t id;            // 0x00
            int32_t soundType;     // 0x04
            const char* name;      // 0x08
            const char* files[10]; // 0x0C
            int32_t freq[10];      // 0x34
            const char* directory; // 0x5C
            float volume;          // 0x60
            uint32_t flags;        // 0x64
            float minDistance;     // 0x68
            float distanceCutoff;  // 0x6C
            int32_t eaxDef;        // 0x70
            int32_t advancedId;    // 0x74
        };
        static_assert(sizeof(SoundEntriesRec) == 0x78);

        struct SoundEntriesDb
        {
            void* vftable;
            int32_t loaded, numRecords, maxID, minID;
            const char* strings;
            void* idatabase;
            SoundEntriesRec* records;
            SoundEntriesRec** byId;
        };

        const SoundEntriesRec* ClientRow(int32_t id)
        {
            const auto* db = reinterpret_cast<const SoundEntriesDb*>(offsets::g_soundEntriesDB);
            if (!db->loaded || id < db->minID || id > db->maxID)
                return nullptr;
            return db->byId[id - db->minID];
        }

        struct Known
        {
            int32_t source = WXL_SOUND_KIT_NONE;
            WXL_SoundKitInfo info{};
            std::vector<std::string> files;
        };

        std::mutex g_lock;
        std::map<int32_t, Known> g_known;   // the kits asked about: their paths stay valid for the process

        const Known& Describe(int32_t id)
        {
            if (const auto it = g_known.find(id); it != g_known.end())
                return it->second;
            Known k;
            k.info.structSize = sizeof(WXL_SoundKitInfo);
            if (const SoundEntriesRec* row = id > 0 ? ClientRow(id) : nullptr)
            {
                // As InitSoundKitLookup joins them: the directory, a '\' unless it ends in one, the file.
                k.source = WXL_SOUND_KIT_CLIENT;
                for (int i = 0; i < 10 && row->files[i] && *row->files[i]; ++i)
                {
                    std::string path = row->directory ? row->directory : "";
                    if (!path.empty() && path.back() != '\\')
                        path += '\\';
                    k.files.push_back(path + row->files[i]);
                }
                k.info.flags = row->flags;
                k.info.volume = row->volume;
                k.info.minDistance = row->minDistance;
                k.info.distanceCutoff = row->distanceCutoff;
            }
            else if (sound::Kit kit; id > 0 && sound::FindKit(static_cast<uint32_t>(id), kit))
            {
                sound::ClientKit c;
                sound::FindClientKit(static_cast<uint32_t>(id), c);
                k.source = WXL_SOUND_KIT_RETAIL;
                for (int32_t i = 0; i < c.numFiles; ++i)
                    k.files.push_back(c.files[i]);
                k.info.flags = c.flags;
                k.info.volume = c.volume;
                k.info.minDistance = c.minDistance;
                k.info.distanceCutoff = c.distanceCutoff;
                k.info.soundType = kit.soundType;
            }
            k.info.source = k.source;
            k.info.numFiles = static_cast<int32_t>(k.files.size());
            return g_known.emplace(id, std::move(k)).first->second;
        }

        int __cdecl KitInfo(int32_t id, WXL_SoundKitInfo* out)
        {
            const std::lock_guard<std::mutex> hold(g_lock);
            const Known& k = Describe(id);
            if (out && out->structSize >= sizeof(WXL_SoundKitInfo))
                *out = k.info;
            else if (out && out->structSize >= sizeof(uint32_t) * 2)
                out->source = k.source;
            return k.source != WXL_SOUND_KIT_NONE;
        }

        const char* __cdecl KitFile(int32_t id, int32_t index)
        {
            const std::lock_guard<std::mutex> hold(g_lock);
            const Known& k = Describe(id);
            return index >= 0 && size_t(index) < k.files.size() ? k.files[size_t(index)].c_str() : nullptr;
        }

        uint32_t __cdecl ServedKits() { return sound::ServedKits(); }

        const WXL_SoundApi kApi = {
            sizeof(WXL_SoundApi), WXL_SOUND_API_VERSION, WXL_DB2_ENTRY(KitInfo), WXL_DB2_ENTRY(KitFile), WXL_DB2_ENTRY(ServedKits),
        };
    }

    void PublishSound()
    {
        Publish<WXL_SoundApi>(&kApi);
    }
}
