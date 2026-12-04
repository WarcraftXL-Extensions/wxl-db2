-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrRaces: the retail races (tables/RaceTables.cpp joins them to the client's own; the appearance store reads the race
-- bits the customization requirements name; character creation reads the allied flag, the background file and the
-- race bit; the item models read the model and texture fallback races).
return {
    table = "ChrRaces",
    layout = 0x4F44C796, -- 12.1.7
    file = "DBFilesClient\\chrraces.db2",
    fields = {
        { "ClientPrefix", "clientPrefix", "string" },
        { "ClientFileString", "clientFileString", "string" },
        { "Name_lang", "name", "string" },
        { "Name_female_lang", "nameFemale", "string" },
        { "Flags", "flags", "value" },
        { "FactionID", "factionId", "value" },
        { "CinematicSequenceID", "cinematicSequenceId", "value" },
        { "ResSicknessSpellID", "resSicknessSpellId", "value" },
        { "SplashSoundID", "splashSoundId", "value" },
        { "CreateScreenFileDataID", "createScreenFileDataId", "value" },
        { "SelectScreenFileDataID", "selectScreenFileDataId", "value" },
        { "LowResScreenFileDataID", "lowResScreenFileDataId", "value" },
        { "AlteredFormStartVisualKitID", "alteredFormStartVisualKitId", "value", 3 },
        { "AlteredFormFinishVisualKitID", "alteredFormFinishVisualKitId", "value", 3 },
        { "StartingLevel", "startingLevel", "value" },
        { "UiDisplayOrder", "uiDisplayOrder", "value" },
        { "PlayableRaceBit", "playableRaceBit", "value" },
        { "TransmogrifyDisabledSlotMask", "transmogrifyDisabledSlotMask", "value" },
        { "AlteredFormCustomizeOffsetFallback", "alteredFormCustomizeOffsetFallback", "float", 3 },
        { "AlteredFormCustomizeRotationFallback", "alteredFormCustomizeRotationFallback", "float" },
        { "BaseLanguage", "baseLanguage", "value" },
        { "CreatureType", "creatureType", "value" },
        { "Alliance", "alliance", "value" },
        { "UnalteredVisualRaceID", "unalteredVisualRaceId", "value" },
        { "DefaultClassID", "defaultClassId", "value" },
        { "NeutralRaceID", "neutralRaceId", "value" },
        { "MaleModelFallbackRaceID", "maleModelFallbackRaceId", "value" },
        { "FemaleModelFallbackRaceID", "femaleModelFallbackRaceId", "value" },
        { "MaleTextureFallbackRaceID", "maleTextureFallbackRaceId", "value" },
        { "FemaleTextureFallbackRaceID", "femaleTextureFallbackRaceId", "value" },
    },
}
