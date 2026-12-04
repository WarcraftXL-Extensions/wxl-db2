-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualKit: a spell visual kit; its effects are SpellVisualKitEffect rows (schemas/spellvisual). The store reads
-- only its rows' ids.
return {
    table = "SpellVisualKit",
    layout = 0xC069D9C4, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualkit.db2",
    fields = {},
}
