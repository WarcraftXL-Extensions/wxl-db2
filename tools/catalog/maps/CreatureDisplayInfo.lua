-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureDisplayInfo: a creature display: its model (schemas/appearance).
return {
    table = "CreatureDisplayInfo",
    layout = 0x7275F5F6, -- 12.1.7
    file = "DBFilesClient\\creaturedisplayinfo.db2",
    fields = {
        { "ModelID", "modelId", "value" },
    },
}
