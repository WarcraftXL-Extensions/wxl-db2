-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrClasses: a class's creation screen background and its fallback creation kits (character creation and its
-- scene). Not required.
return {
    table = "ChrClasses",
    layout = 0xAFC9B0C2, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrclasses.db2",
    fields = {
        { "CreateScreenFileDataID", "createScreenFileDataId", "value" },
        { "MaleCharacterCreationVisualFallback", "maleCharacterCreationVisualFallback", "value" },
        { "MaleCharacterCreationIdleVisualFallback", "maleCharacterCreationIdleVisualFallback", "value" },
        { "FemaleCharacterCreationVisualFallback", "femaleCharacterCreationVisualFallback", "value" },
        { "FemaleCharacterCreationIdleVisualFallback", "femaleCharacterCreationIdleVisualFallback", "value" },
        { "CharacterCreationIdleGroundVisualFallback", "characterCreationIdleGroundVisualFallback", "value" },
        { "CharacterCreationGroundVisualFallback", "characterCreationGroundVisualFallback", "value" },
        { "CharacterCreationAnimLoopWaitTimeMsFallback", "characterCreationAnimLoopWaitTimeMsFallback", "value" },
    },
}
