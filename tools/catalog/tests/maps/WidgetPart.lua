-- SPDX-License-Identifier: GPL-3.0-or-later
-- WidgetPart: a child of Widget by the file's relationship block, its id inline, any layout read; a relation to a
-- catalogue table (declared to the decoder) and one to a table outside it (the API reads it only); not required.
return {
    table = "WidgetPart",
    layout = 0x0000BB01,
    anyLayout = true,
    required = false,
    file = "widgetpart.db2",
    version = 2,
    fields = {
        { "Slot", "slot", "value" },
        { "Tint", "tint", "float", 2 },
    },
    parent = { column = "WidgetID", table = "Widget", name = "widgetId" },
    relations = {
        { column = "LinkedWidgetID", table = "Widget" },
        { column = "MaterialID", table = "Material" },
    },
}
