-- SPDX-License-Identifier: GPL-3.0-or-later
-- Widget: a sparse table (strings inline), its id not inline; Scale an array of floats.
return {
    table = "Widget",
    layout = 0x0000AA01,
    sparse = true,
    file = "DBFilesClient\\widget.db2",
    fields = {
        { "Name_lang", "name", "sparse_string" },
        { "Scale", "scale", "float", 3 },
        { "Flags", "flags", "value" },
        { "IconFileDataID", "iconFileDataId", "value" },
    },
}
