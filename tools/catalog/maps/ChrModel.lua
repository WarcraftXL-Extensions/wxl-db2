-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrModel: a character model: its display, skeleton and texture layout (schemas/appearance, tables/RaceTables.cpp).
return {
    table = "ChrModel",
    layout = 0x03FAB755, -- 12.1.7
    file = "DBFilesClient\\chrmodel.db2",
    fields = {
        { "CharComponentTextureLayoutID", "charComponentTextureLayoutId", "value" },
        { "SkeletonFileDataID", "skeletonFileDataId", "value" },
    },
    parent = { column = "DisplayID", table = "CreatureDisplayInfo", name = "displayId" },
}
