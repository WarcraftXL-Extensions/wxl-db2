-- SPDX-License-Identifier: GPL-3.0-or-later
-- BoneWindModifierModel: the BoneWindModifiers row of a model file, looked up by the model's FileDataID
-- (FindByFileDataID). Not required.
return {
    table = "BoneWindModifierModel",
    layout = 0xF84A16EF, -- 12.1.7
    required = false,
    file = "DBFilesClient\\bonewindmodifiermodel.db2",
    fields = {
        { "BoneWindModifierID", "boneWindModifierId", "value" },
    },
    relations = { { column = "FileDataID", table = "FileData" } },
}
