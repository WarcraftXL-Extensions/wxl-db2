-- SPDX-License-Identifier: GPL-3.0-or-later
-- HelmetGeosetData: the geoset groups a helmet hides for a race, by the file's relationship block (the
-- HelmetGeosetVisData id an item display names). Not required.
return {
    table = "HelmetGeosetData",
    layout = 0x103B3B37, -- 12.1.7
    required = false,
    file = "DBFilesClient\\helmetgeosetdata.db2",
    fields = {
        { "RaceID", "raceId", "value" },
        { "HideGeosetGroup", "hideGeosetGroup", "value" },
    },
    parent = { column = "HelmetGeosetVisDataID", table = "HelmetGeosetVisData", name = "helmetGeosetVisDataId" },
}
