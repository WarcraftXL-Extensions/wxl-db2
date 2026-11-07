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

    /// Developer: also read the content packs' listfile.csv files for the FileDataIDs the TextureFilePath and
    /// ModelFilePath tables do not name. Off: no listfile.csv is read.
    WXL_SETTING() bool ListfileFallback = false;
};
