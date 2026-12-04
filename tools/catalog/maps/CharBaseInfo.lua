-- SPDX-License-Identifier: GPL-3.0-or-later
-- CharBaseInfo: the retail race and class pairs (tables/RaceClassTables.cpp).
return {
    table = "CharBaseInfo",
    layout = 0xFEC46FB7, -- 12.1.7
    file = "DBFilesClient\\charbaseinfo.db2",
    fields = {
        { "RaceID", "raceId", "value" },
        { "ClassID", "classId", "value" },
    },
}
