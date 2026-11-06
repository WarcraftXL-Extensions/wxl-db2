// SPDX-License-Identifier: GPL-3.0-or-later
// The retail kits served to the client's sound engine: a kit id its SoundEntries lacks is built from SoundKit and
// SoundKitEntry into the engine's own kit (VSOUNDKITDEF) and kept in its own array, as InitSoundKitLookup keeps the
// kits of its SoundEntries rows. Every caller of SI2::GetSoundKitDef (PlaySoundKit, the zone music and ambience, the
// footsteps, Lua's PlaySound) then plays it.

#pragma once

#include <cstddef>
#include <cstdint>

namespace wxl_db2::sound
{
    /// The client's kit (SoundInterface2Internal.h in the recompiled client), 0xB0 bytes.
    struct VSoundKitDef
    {
        const char* m_name;           // 0x000
        char* m_files[10];            // 0x004 calloc'd paths, freed by the client (SoundKitDef__FreeOwnedPointerFields)
        float m_minDistance;          // 0x02C
        float m_distanceCutoff;       // 0x030
        float m_volume;               // 0x034
        int32_t m_id;                 // 0x038
        uint32_t m_flags;             // 0x03C
        int32_t m_numFiles;           // 0x040
        int32_t m_lastIndex;          // 0x044
        int32_t m_frequencies[10];    // 0x048
        int32_t m_weights[10];        // 0x070
        void* m_loadSoundGroup;       // 0x098 FMOD::SoundGroup*
        void* m_soundGroup;           // 0x09C
        int32_t m_pendingIndex;       // 0x0A0
        int32_t m_downloadPending;    // 0x0A4
        int32_t m_advancedId;         // 0x0A8
        void* m_advanced;             // 0x0AC SoundEntriesAdvancedRec*
    };
    static_assert(sizeof(VSoundKitDef) == 0xB0);
    static_assert(offsetof(VSoundKitDef, m_frequencies) == 0x48 && offsetof(VSoundKitDef, m_soundGroup) == 0x9C);

    /// A TSGrowableArray / TSFixedArray of 4-byte elements, as Storm lays it out.
    struct ClientArray
    {
        uint32_t alloc;
        uint32_t count;
        void** data;
        uint32_t chunk;
    };

    /// SI2::GetSoundKitDef (Wow.exe 0x004CC180) replaced: the client's kit, else the retail kit of that id (built
    /// once), else none.
    VSoundKitDef* __cdecl GetSoundKitDef(int32_t id);

    /// After SI2::InitZoneIntros (Wow.exe 0x004C9330, which sizes the intro delays by SoundEntries' largest id): the
    /// delays cover the retail kits too, else the client never plays an intro of a retail kit (IntroMusicOkToPlay).
    void WidenIntroDelays();

    /// How many retail kits were served, and how many ids were asked for that no table holds.
    uint32_t ServedKits();
    uint32_t UnknownKits();

    /// The lines "sound: kit N served from retail (k files)" stop after this many.
    constexpr uint32_t kServedLines = 64;
}
