-- SPDX-License-Identifier: GPL-3.0-or-later
-- TerrainType: the retail table into the client's TerrainTypeRec. The client finds a type by its generated id (the
-- index LoadRecords builds from +0x18, Wow.exe 0x00661560), the row number of its own file, where each row's number is
-- its ID: an added row takes its ID as its generated id too.
return {
    table = "TerrainType",
    record = "TerrainTypeRec",
    file = "DBFilesClient\\TerrainType.db2",
    id = "m_terrainID",
    generated = "m_generatedID",
    -- Retail ids into tables the client keys otherwise.
    untranslated = {
        FootstepSprayRun = "a retail spray id, which the client's own table may lack",
        FootstepSprayWalk = "a retail spray id, which the client's own table may lack",
    },
}
