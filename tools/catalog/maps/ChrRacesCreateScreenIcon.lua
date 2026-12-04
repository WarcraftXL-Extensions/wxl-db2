-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrRacesCreateScreenIcon: a race's icon on the creation screen, per sex, by its race (character creation). Not
-- required.
return {
    table = "ChrRacesCreateScreenIcon",
    layout = 0x244A3430, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrracescreatescreenicon.db2",
    fields = {
        { "Sex", "sex", "value" },
        { "RaceIcon", "raceIcon", "value" },
    },
    parent = { column = "ChrRacesID", table = "ChrRaces", name = "chrRacesId" },
}
