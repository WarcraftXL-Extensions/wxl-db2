-- SPDX-License-Identifier: GPL-3.0-or-later
-- CharStartKit: the creation kits of a race and class, by the file's relationship block (the race), the class a
-- kept field (character creation scene). Not required: ChrClasses' fallbacks take its place.
return {
    table = "CharStartKit",
    layout = 0xE32C6E42, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\charstartkit.db2",
    fields = {
        { "ChrClassesID", "chrClassesId", "value" },
        { "MaleCharacterCreationVisual", "maleCharacterCreationVisual", "value" },
        { "MaleCharacterCreationIdleVisual", "maleCharacterCreationIdleVisual", "value" },
        { "FemaleCharacterCreationVisual", "femaleCharacterCreationVisual", "value" },
        { "FemaleCharacterCreationIdleVisual", "femaleCharacterCreationIdleVisual", "value" },
        { "CharacterCreationIdleGroundVisual", "characterCreationIdleGroundVisual", "value" },
        { "CharacterCreationGroundVisual", "characterCreationGroundVisual", "value" },
        { "CharacterCreationAnimLoopWaitTimeMs", "characterCreationAnimLoopWaitTimeMs", "value" },
    },
    parent = { column = "ChrRacesID", table = "ChrRaces", name = "chrRacesId" },
}
