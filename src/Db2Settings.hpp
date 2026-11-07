// SPDX-License-Identifier: GPL-3.0-or-later
// What wxl-db2 turns on (off: the client's own function). Read once at start: a change takes effect on the next launch.

#pragma once

#include <wxl/Annotate.hpp>

struct WXL_SETTINGS("Db2") Db2Settings
{
    /// The liquid types and materials, ground effects and their doodads, sound tables, creature and game object
    /// displays and emotes retail DB2 files add, when the archives hold them, beside the client's own (LiquidType,
    /// LiquidMaterial, GroundEffectTexture, GroundEffectDoodad, the sound tables, CreatureDisplayInfo,
    /// CreatureDisplayInfoExtra, CreatureModelData, GameObjectDisplayInfo, Emotes), whose rows stay as the client
    /// loads them.
    WXL_SETTING() bool NativeTables = true;

    /// With NativeTables: the retail spell visuals the data holds (SpellVisual, SpellVisualEvent, SpellVisualKit,
    /// SpellVisualKitEffect, SpellVisualKitModelAttach, SpellVisualEffectName, SpellVisualAnim) made into the client's
    /// SpellVisual, SpellVisualKit, SpellVisualEffectName and SpellVisualKitModelAttach rows, each replacing the
    /// client's row of its id. Off: the client's own spell visuals.
    WXL_SETTING() bool RetailSpellVisuals = true;

    /// With NativeTables: the races the data's chrraces.db2 holds and the client's ChrRaces lacks, of ids up to 32 (the
    /// client keeps races in 32-bit masks), added as 3.3.5 rows (their displays by ChrRaceXChrModel and ChrModel; the
    /// columns retail has no source for logged as guessed). Off: the client's own races; an NPC of another race
    /// is then drawn without its extra row.
    WXL_SETTING() bool RetailRaces = true;

    /// Developer: also read the content packs' listfile.csv files for the FileDataIDs the TextureFilePath and
    /// ModelFilePath tables do not name. Off: no listfile.csv is read.
    WXL_SETTING() bool ListfileFallback = false;
};
