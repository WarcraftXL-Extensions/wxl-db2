-- SPDX-License-Identifier: GPL-3.0-or-later
-- ComponentTextureFileData: the sex, class and race a texture file is for. The row id is the texture's FileDataID.
-- Not required.
return {
    table = "ComponentTextureFileData",
    layout = 0xB32B030A, -- 12.1.7
    required = false,
    file = "DBFilesClient\\componenttexturefiledata.db2",
    fields = {
        { "GenderIndex", "genderIndex", "value" },
        { "ClassID", "classId", "value" },
        { "RaceID", "raceId", "value" },
    },
}
