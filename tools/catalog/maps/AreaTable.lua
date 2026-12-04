-- SPDX-License-Identifier: GPL-3.0-or-later
-- AreaTable: an area's WindSettings row and its parent area (an area of no row takes its parent's, walking up). Not
-- required.
return {
    table = "AreaTable",
    layout = 0x9995B797, -- 12.1.7
    required = false,
    file = "DBFilesClient\\areatable.db2",
    fields = {
        { "ParentAreaID", "parentAreaId", "value" },
        { "WindSettingsID", "windSettingsId", "value" },
    },
}
