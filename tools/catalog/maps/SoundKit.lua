-- SPDX-License-Identifier: GPL-3.0-or-later
-- SoundKit: a sound kit's settings (schemas/sound/SoundKits.cpp).
return {
    table = "SoundKit",
    layout = 0xA7FB0451, -- 12.1.7
    -- Any layout of these fields: a map's export rewrites the tables (its layout hash may differ).
    anyLayout = true,
    file = "soundkit.db2",
    fields = {
        { "SoundType", "soundType", "value" },
        { "VolumeFloat", "volume", "float" },
        { "Flags", "flags", "value" },
        { "MinDistance", "minDistance", "float" },
        { "DistanceCutoff", "distanceCutoff", "float" },
        { "EAXDef", "eaxDef", "value" },
        { "SoundKitAdvancedID", "soundKitAdvancedId", "value" },
        { "VolumeVariationPlus", "volumeVariationPlus", "float" },
        { "VolumeVariationMinus", "volumeVariationMinus", "float" },
        { "PitchVariationPlus", "pitchVariationPlus", "float" },
        { "PitchVariationMinus", "pitchVariationMinus", "float" },
        { "DialogType", "dialogType", "value" },
        { "PitchAdjust", "pitchAdjust", "float" },
        { "BusOverwriteID", "busOverwriteId", "value" },
        { "MaxInstances", "maxInstances", "value" },
        { "SoundMixGroupID", "soundMixGroupId", "value" },
    },
}
