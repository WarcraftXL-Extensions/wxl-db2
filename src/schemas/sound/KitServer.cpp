// SPDX-License-Identifier: GPL-3.0-or-later
// Retail kits built into the client's own kit array on first use (schemas/sound/KitServer.hpp).

#include "KitServer.hpp"

#include "SoundKits.hpp"

#include "wxl/Log.hpp"
#include "wxl/offsets/SI2.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_set>

namespace wxl_db2::sound
{
    namespace
    {
        namespace off = wxl::offsets;

        // Wow.exe 12340, read in SI2::InitSoundKitLookup (0x004CD4A0) and the functions named beside each.
        constexpr uintptr_t kSoundKitDefs = 0x00B4AD3C;          // TSGrowableArray<VSOUNDKITDEF*> s_soundKitDefs
        constexpr uintptr_t kKitDefConstructor = 0x004CBA50;     // VSOUNDKITDEF::VSOUNDKITDEF (thiscall)
        constexpr uintptr_t kCalloc = 0x00416A56;                // the client's CRT calloc, which its free() pairs with
        constexpr uintptr_t kCreateSoundGroup = 0x00878AD0;      // SE2::CreateSoundGroup(name, maxAudible)
        constexpr uintptr_t kSoundEngineSystem = 0x00D43814;     // SE2's FMOD system, null until SE2::Init (0x00878CB0)
        constexpr const char* kDefFile = ".\\SoundInterface2Internal.cpp";
        constexpr int32_t kDefLine = 0x146;                      // where InitSoundKitLookup allocates a kit
        constexpr const char* kArrayTag = ".PAVSOUNDKITDEF@@";   // the array's tag in its ReallocData (0x004CB930)
        constexpr const char* kIntroTag = ".I";                  // TSFixedArray<uint32_t>::ReallocData (0x00466910)

        ClientArray& Kits() { return *reinterpret_cast<ClientArray*>(kSoundKitDefs); }
        ClientArray& IntroDelays() { return *reinterpret_cast<ClientArray*>(off::SI2::sm_aIntroMusicNextValidPlayTime); }

        void* Alloc(size_t bytes, const char* file, int32_t line)
        {
            return reinterpret_cast<off::SMemAllocFn>(off::SMemAlloc)(bytes, file, line, 0);
        }

        void Free(void* p, const char* file)
        {
            if (p)
                reinterpret_cast<off::SMemFreeFn>(off::SMemFree)(p, file, -2, 0);
        }

        /// The array holds `count` elements, the new ones zero (what ReallocData then the client's memset give).
        bool Grow(ClientArray& a, uint32_t count, const char* tag)
        {
            if (count <= a.count)
                return true;
            if (count > a.alloc)
            {
                auto** data = static_cast<void**>(Alloc(size_t(count) * sizeof(void*), tag, -2));
                if (!data)
                    return false;
                if (a.data)
                    std::memcpy(data, a.data, size_t(a.count) * sizeof(void*));
                Free(a.data, tag);
                a.data = data;
                a.alloc = count;
            }
            std::memset(a.data + a.count, 0, size_t(count - a.count) * sizeof(void*));
            a.count = count;
            return true;
        }

        std::mutex g_lock;
        std::unordered_set<int32_t> g_unknown;   // ids no table holds, asked for once
        std::deque<std::string> g_names;         // the kits' names, alive for the process (as the client's DBC strings)
        uint32_t g_served = 0;

        char* Copy(const std::string& path)
        {
            const auto calloc = reinterpret_cast<void*(__cdecl*)(size_t, size_t)>(kCalloc);
            auto* out = static_cast<char*>(calloc(1, path.size() + 1));
            if (out)
                std::memcpy(out, path.c_str(), path.size() + 1);
            return out;
        }

        VSoundKitDef* Build(const ClientKit& kit)
        {
            auto* def = static_cast<VSoundKitDef*>(Alloc(sizeof(VSoundKitDef), kDefFile, kDefLine));
            if (!def)
                return nullptr;
            std::memset(def, 0, sizeof *def);
            reinterpret_cast<void(__fastcall*)(void*, void*)>(kKitDefConstructor)(def, nullptr);
            for (int32_t i = 0; i < kit.numFiles; ++i)
            {
                def->m_files[i] = Copy(kit.files[i]);
                def->m_frequencies[i] = kit.frequencies[i];
            }
            def->m_numFiles = kit.numFiles;
            def->m_flags = kit.flags;
            g_names.push_back("SoundKit " + std::to_string(kit.id));
            def->m_name = g_names.back().c_str();
            def->m_minDistance = kit.minDistance;
            def->m_distanceCutoff = kit.distanceCutoff;
            def->m_volume = kit.volume;
            def->m_id = kit.id;
            def->m_advancedId = 0;
            def->m_advanced = nullptr;
            // SI2::CreateSoundGroups (0x004CBDB0) gives every named kit its two groups once the engine is up; a kit
            // served before then gets them there, as the engine's own.
            if (*reinterpret_cast<void* const*>(kSoundEngineSystem))
            {
                const auto create = reinterpret_cast<void*(__cdecl*)(const char*, int32_t)>(kCreateSoundGroup);
                def->m_loadSoundGroup = create(def->m_name, 3);
                def->m_soundGroup = create(def->m_name, 3);
            }
            return def;
        }

        VSoundKitDef* Serve(int32_t id)
        {
            const std::lock_guard<std::mutex> hold(g_lock);
            ClientArray& kits = Kits();
            if (uint32_t(id) < kits.count && kits.data[id])
                return static_cast<VSoundKitDef*>(kits.data[id]);
            if (g_unknown.count(id))
                return nullptr;
            ClientKit kit;
            if (!FindClientKit(static_cast<uint32_t>(id), kit))
            {
                g_unknown.insert(id);
                return nullptr;
            }
            // Room for every retail id at once: the array moves once, not once a kit.
            const uint32_t count = std::max<uint32_t>(uint32_t(id) + 1, MaxKitId() + 1);
            if (!Grow(kits, count, kArrayTag) || !Grow(IntroDelays(), kits.count, kIntroTag))
            {
                g_unknown.insert(id);
                wxl::Log::Warn("sound: no memory for the kit array ({} ids): kit {} not served", count, id);
                return nullptr;
            }
            VSoundKitDef* def = Build(kit);
            if (!def)
                return nullptr;
            kits.data[id] = def;
            ++g_served;
            if (g_served <= kServedLines)
                wxl::Log::Info("sound: kit {} served from retail ({} files{}{}{})", id, kit.numFiles,
                               kit.leftOut ? ", " + std::to_string(kit.leftOut) + " past the client's ten left out" : "",
                               kit.conditional ? ", " + std::to_string(kit.conditional) + " under a player condition left out" : "",
                               kit.unnamed ? ", " + std::to_string(kit.unnamed) + " without a name" : "");
            if (g_served == kServedLines)
                wxl::Log::Info("sound: {} kits served from retail; the next ones are not logged", g_served);
            return def;
        }
    }

    VSoundKitDef* __cdecl GetSoundKitDef(int32_t id)
    {
        if (id <= 0)
            return nullptr;
        const ClientArray& kits = Kits();
        if (uint32_t(id) < kits.count && kits.data[id])
            return static_cast<VSoundKitDef*>(kits.data[id]);
        return Serve(id);
    }

    void WidenIntroDelays()
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        Grow(IntroDelays(), Kits().count, kIntroTag);
    }

    uint32_t ServedKits()
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        return g_served;
    }

    uint32_t UnknownKits()
    {
        const std::lock_guard<std::mutex> hold(g_lock);
        return static_cast<uint32_t>(g_unknown.size());
    }
}
