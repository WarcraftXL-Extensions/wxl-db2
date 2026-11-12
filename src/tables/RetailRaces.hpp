// SPDX-License-Identifier: GPL-3.0-or-later
// The retail chrraces.db2 as declared once: the race table joined to the client's own (tables/RaceTables.cpp) and the
// race bits the customization requirements are read with (schemas/appearance) read the same file.

#pragma once

#include "table/Db2Table.hpp"

namespace wxl_db2::tables
{
    // chrraces.db2 12.1.7 (WoWDBDefs ChrRaces.dbd, layout 4F44C796): every physical field in file order, the id
    // not inline.
    inline constexpr Field kRetailChrRacesFields[] = {
        { "ClientPrefix" }, { "ClientFileString" }, { "Name_lang" }, { "Name_female_lang" },
        { "Name_lowercase_lang" }, { "Name_female_lowercase_lang" }, { "Lore_name_lang" },
        { "Lore_name_female_lang" }, { "Lore_name_lower_lang" }, { "Lore_name_lower_female_lang" },
        { "LoreDescription_lang" }, { "Short_name_lang" }, { "Short_name_female_lang" }, { "Short_name_lower_lang" },
        { "Short_name_lower_female_lang" }, { "Flags" }, { "FactionID" }, { "CinematicSequenceID" },
        { "ResSicknessSpellID" }, { "SplashSoundID" }, { "CreateScreenFileDataID" }, { "SelectScreenFileDataID" },
        { "LowResScreenFileDataID" }, { "AlteredFormStartVisualKitID", 3 }, { "AlteredFormFinishVisualKitID", 3 },
        { "HeritageArmorAchievementID" }, { "StartingLevel" }, { "UiDisplayOrder" }, { "PlayableRaceBit" },
        { "TransmogrifyDisabledSlotMask" }, { "AlteredFormCustomizeOffsetFallback", 3 },
        { "AlteredFormCustomizeRotationFallback" }, { "Field_9_1_0_38312_030", 3 }, { "Field_9_1_0_38312_031", 3 },
        { "BaseLanguage" }, { "CreatureType" }, { "Alliance" }, { "Race_related" }, { "UnalteredVisualRaceID" },
        { "DefaultClassID" }, { "NeutralRaceID" }, { "MaleModelFallbackRaceID" }, { "MaleModelFallbackSex" },
        { "FemaleModelFallbackRaceID" }, { "FemaleModelFallbackSex" }, { "MaleTextureFallbackRaceID" },
        { "MaleTextureFallbackSex" }, { "FemaleTextureFallbackRaceID" }, { "FemaleTextureFallbackSex" },
        { "HelmetAnimScalingRaceID" }, { "UnalteredVisualCustomizationRaceID" },
    };
    inline constexpr uint32_t kRetailChrRacesLayout = 0x4F44C796u;
    inline constexpr std::string_view kRetailChrRacesFile = "DBFilesClient\\chrraces.db2";
}
