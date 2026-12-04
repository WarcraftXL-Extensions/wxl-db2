-- SPDX-License-Identifier: GPL-3.0-or-later
-- Weather: the WindSettings row of a weather (0: none, the area's wind applies). Not required.
return {
    table = "Weather",
    layout = 0x1628B83C, -- 12.1.7
    required = false,
    file = "DBFilesClient\\weather.db2",
    fields = {
        { "WindSettingsID", "windSettingsId", "value" },
    },
}
