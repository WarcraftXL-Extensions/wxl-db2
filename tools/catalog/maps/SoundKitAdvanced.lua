-- SPDX-License-Identifier: GPL-3.0-or-later
-- SoundKitAdvanced: a sound kit's advanced settings, found by SoundKit.SoundKitAdvancedID (the character creation
-- scene: a kit sound's start delay).
return {
    table = "SoundKitAdvanced",
    layout = 0xF65DB810, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\soundkitadvanced.db2",
    fields = {
        { "DelayMin", "delayMin", "value" },
        { "DelayMax", "delayMax", "value" },
    },
}
