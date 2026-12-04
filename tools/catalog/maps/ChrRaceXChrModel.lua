-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrRaceXChrModel: the ChrModel of a race and sex (schemas/appearance/AppearanceTables.cpp, tables/RaceTables.cpp).
return {
    table = "ChrRaceXChrModel",
    layout = 0xA203BC29, -- 12.1.7
    file = "DBFilesClient\\chrracexchrmodel.db2",
    fields = {
        { "ChrModelID", "chrModelId", "value" },
        { "Sex", "sex", "value" },
    },
    parent = { column = "ChrRacesID", table = "ChrRaces", name = "chrRacesId" },
}
