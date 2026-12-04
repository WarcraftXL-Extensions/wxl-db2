-- SPDX-License-Identifier: GPL-3.0-or-later
-- The catalogue: every table once, with its id at the wxl.db2 entry point. An id never changes and is never reused
-- (a table that leaves keeps its number retired); a new table takes the next number. Each table has its map in
-- maps/<Table>.lua.
return {
    { id = 1, table = "ChrRaces" },
    { id = 2, table = "TextureFileData" },
    { id = 3, table = "SoundKit" },

    -- Appearance (schemas/appearance, tables/RaceTables.cpp).
    { id = 4, table = "ChrRaceXChrModel" },
    { id = 5, table = "ChrModel" },
    { id = 6, table = "ChrCustomizationOption" },
    { id = 7, table = "ChrCustomizationChoice" },
    { id = 8, table = "ChrCustomizationElement" },
    { id = 9, table = "ChrCustomizationGeoset" },
    { id = 10, table = "ChrCustomizationSkinnedModel" },
    { id = 11, table = "ChrCustomizationMaterial" },
    { id = 12, table = "CharComponentTextureLayouts" },
    { id = 13, table = "ChrModelTextureLayer" },
    { id = 14, table = "CharComponentTextureSections" },
    { id = 15, table = "CreatureDisplayInfo" },
    { id = 16, table = "CreatureModelData" },
    { id = 17, table = "CreatureDisplayInfoGeosetData" },
    { id = 18, table = "ChrCustomizationReq" },
    { id = 19, table = "ChrCustomizationReqChoice" },
    { id = 20, table = "ChrCustomizationConversion" },
    { id = 21, table = "CreatureDisplayInfoOption" },
    { id = 22, table = "ChrCustomizationBoneSet" },
    { id = 23, table = "ChrCustItemGeoModify" },
    { id = 24, table = "ChrCustomizationCondModel" },

    -- Client tables joined to retail rows (tables/RaceClassTables.cpp, tables/ParticleColorTables.cpp).
    { id = 25, table = "CharBaseInfo" },
    { id = 26, table = "ParticleColor" },

    -- Models (schemas/model).
    { id = 27, table = "ModelFileData" },

    -- Light (schemas/light).
    { id = 28, table = "Light" },
    { id = 29, table = "LightData" },
    { id = 30, table = "LightParams" },
    { id = 31, table = "LightSkybox" },
    { id = 32, table = "ZoneLight" },
    { id = 33, table = "ZoneLightPoint" },

    -- Sound (schemas/sound).
    { id = 34, table = "SoundKitEntry" },

    -- Spell visuals (schemas/spellvisual).
    { id = 35, table = "SpellVisual" },
    { id = 36, table = "SpellVisualEvent" },
    { id = 37, table = "SpellVisualKit" },
    { id = 38, table = "SpellVisualKitEffect" },
    { id = 39, table = "SpellVisualKitModelAttach" },
    { id = 40, table = "SpellVisualEffectName" },
    { id = 41, table = "SpellVisualAnim" },
    { id = 42, table = "SpellVisualMissile" },
    { id = 43, table = "AnimKitSegment" },
    { id = 44, table = "AnimationData" },
    { id = 45, table = "Positioner" },
    { id = 46, table = "PositionerState" },
    { id = 47, table = "PositionerStateEntry" },

    -- Item visuals (schemas/itemvisual).
    { id = 48, table = "ItemVisuals" },
    { id = 49, table = "SpellItemEnchantment" },
}
