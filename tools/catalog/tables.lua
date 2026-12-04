-- SPDX-License-Identifier: GPL-3.0-or-later
-- The catalogue: every table once, with its id at the wxl.db2 entry point. An id never changes and is never reused
-- (a table that leaves keeps its number retired); a new table takes the next number. Each table has its map in
-- maps/<Table>.lua.
return {
    { id = 1, table = "ChrRaces" },
    { id = 2, table = "TextureFileData" },
    { id = 3, table = "SoundKit" },
}
