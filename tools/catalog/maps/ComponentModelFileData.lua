-- SPDX-License-Identifier: GPL-3.0-or-later
-- ComponentModelFileData: the sex, class, race and side (left or right) a model file is for. The row id is the model's
-- FileDataID. Not required.
return {
    table = "ComponentModelFileData",
    layout = 0xAD90D87A, -- 12.1.7
    required = false,
    file = "DBFilesClient\\componentmodelfiledata.db2",
    fields = {
        { "GenderIndex", "genderIndex", "value" },
        { "ClassID", "classId", "value" },
        { "RaceID", "raceId", "value" },
        { "PositionIndex", "positionIndex", "value" },
    },
}
