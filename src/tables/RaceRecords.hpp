// SPDX-License-Identifier: GPL-3.0-or-later
// The client's ChrRaces record (3.3.5a): ChrRacesRec::Read, Wow.exe 0x008AC3D0, 69 file columns read into 0x54 bytes
// (each localized name the client's language alone; wowdecomp WoW/Source/DB/Rec/ChrRacesRec.cpp).

#pragma once

#include "tables/DisplayRecords.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::gen
{
    struct ChrRacesRec
    {
        int32_t m_id; // 0x000
        int32_t m_flags; // 0x004
        int32_t m_factionID; // 0x008
        int32_t m_explorationSoundID; // 0x00C
        int32_t m_maleDisplayID; // 0x010
        int32_t m_femaleDisplayID; // 0x014
        const char* m_clientPrefix; // 0x018
        int32_t m_baseLanguage; // 0x01C
        int32_t m_creatureType; // 0x020
        int32_t m_resSicknessSpellID; // 0x024
        int32_t m_splashSoundID; // 0x028
        const char* m_clientFileString; // 0x02C
        int32_t m_cinematicSequenceID; // 0x030
        int32_t m_alliance; // 0x034
        const char* m_name; // 0x038
        const char* m_nameFemale; // 0x03C
        const char* m_nameMale; // 0x040
        const char* m_facialHairCustomization[2]; // 0x044
        const char* m_hairCustomization; // 0x04C
        int32_t m_requiredExpansion; // 0x050
    };

    static_assert(sizeof(ChrRacesRec) == 0x54);
    static_assert(offsetof(ChrRacesRec, m_clientPrefix) == 0x18);
    static_assert(offsetof(ChrRacesRec, m_clientFileString) == 0x2C);
    static_assert(offsetof(ChrRacesRec, m_name) == 0x38);
    static_assert(offsetof(ChrRacesRec, m_hairCustomization) == 0x4C);
}
