-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualKitEffect: an effect of a kit, by the file's relationship block (schemas/spellvisual/SpellVisualKits.cpp).
return {
    table = "SpellVisualKitEffect",
    layout = 0xE3206CA2, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualkiteffect.db2",
    fields = {
        { "EffectType", "effectType", "value" },
        { "Effect", "effect", "value" },
    },
    parent = { column = "ParentSpellVisualKitID", table = "SpellVisualKit", name = "parentSpellVisualKitId" },
}
