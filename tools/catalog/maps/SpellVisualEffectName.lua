-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualEffectName: the model of a kit's effect (schemas/spellvisual/SpellVisuals.cpp, SpellVisualMissiles.cpp)
-- and of a footstep spray, with its texture; the character creation scene reads GenericID.
return {
    table = "SpellVisualEffectName",
    layout = 0x2245CEE6, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualeffectname.db2",
    fields = {
        { "ModelFileDataID", "modelFileDataId", "value" },
        { "Scale", "scale", "float" },
        { "MinAllowedScale", "minAllowedScale", "float" },
        { "MaxAllowedScale", "maxAllowedScale", "float" },
        { "EffectRadius", "effectRadius", "float" },
        { "Type", "type", "value" },
        { "TextureFileDataID", "textureFileDataId", "value" },
        { "GenericID", "genericId", "value" },
    },
}
