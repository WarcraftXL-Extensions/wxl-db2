-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationBoneSet: a face's bone set (schemas/appearance/Recipes.cpp). Not required.
return {
    table = "ChrCustomizationBoneSet",
    layout = 0xCC2CFF6E, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustomizationboneset.db2",
    fields = {
        { "BoneFileDataID", "boneFileDataId", "value" },
        { "ModelFileDataID", "modelFileDataId", "value" },
    },
}
