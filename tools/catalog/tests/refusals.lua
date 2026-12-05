-- SPDX-License-Identifier: GPL-3.0-or-later
-- The maps and lists the catalogue generator refuses: each change to the fixture, and a part of the message it must
-- give. `luajit tools/catalog/tests/refusals.lua`; exit 0 when every case passes, 1 otherwise. Writes nothing.

package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local harness = require("harness")
local check, generate = harness.check, harness.generate

-- Refusals: each change, and a part of the message it must give.
local refusals = {
    {
        "kind against the layout",
        function(m)
            m.Widget.fields[2][3] = "value"
        end,
        "Scale is declared value, the layout makes it float",
    },
    {
        "string in a sparse table",
        function(m)
            m.Widget.fields[1][3] = "string"
        end,
        "the layout makes it sparse_string",
    },
    {
        "unknown kind",
        function(m)
            m.Widget.fields[3][3] = "int"
        end,
        "kind int is unknown",
    },
    {
        "array count",
        function(m)
            m.Widget.fields[2][4] = 2
        end,
        "Scale holds 3 elements",
    },
    {
        "array not declared",
        function(m)
            m.Widget.fields[2][4] = nil
        end,
        "Scale holds 3 elements",
    },
    {
        "unknown column",
        function(m)
            m.Widget.fields[3][1] = "Retired"
        end,
        "no column Retired in layout 0000AA01",
    },
    {
        "id column kept",
        function(m)
            m.WidgetPart.fields[1][1] = "ID"
        end,
        "ID is the row id",
    },
    {
        "relationship block kept",
        function(m)
            m.WidgetPart.fields[1][1] = "WidgetID"
        end,
        "name it as the parent",
    },
    {
        "exposed name twice",
        function(m)
            m.Widget.fields[4][2] = "flags"
        end,
        "flags is exposed twice",
    },
    {
        "column twice",
        function(m)
            m.Widget.fields[4][1] = "Flags"
        end,
        "Flags is named twice",
    },
    {
        "parent also kept",
        function(m)
            m.WidgetPart.fields[1][1] = "LinkedWidgetID"
            m.WidgetPart.parent = { column = "LinkedWidgetID", table = "Widget", name = "linked" }
        end,
        "LinkedWidgetID is named twice",
    },
    {
        "reserved name",
        function(m)
            m.Widget.fields[3][2] = "id"
        end,
        "id is not an exposed name",
    },
    {
        "keyword",
        function(m)
            m.Widget.fields[3][2] = "float"
        end,
        "float is not an exposed name",
    },
    {
        "name style",
        function(m)
            m.Widget.fields[3][2] = "Flags"
        end,
        "Flags is not an exposed name",
    },
    {
        "unknown map key",
        function(m)
            m.Widget.layoutHash = 1
        end,
        "unknown map key layoutHash",
    },
    {
        "layout absent",
        function(m)
            m.Widget.layout = 0x1234
        end,
        "has no block for layout 00001234",
    },
    {
        "path",
        function(m)
            m.Widget.file = '.."/x.db2'
        end,
        "file must be a .db2 path",
    },
    {
        "version",
        function(m)
            m.Widget.version = 0
        end,
        "version must be",
    },
    {
        "parent array",
        function(m)
            m.WidgetPart.parent = { column = "Tint", table = "Widget", name = "tintParent" }
            m.WidgetPart.fields[2] = nil
        end,
        "the parent Tint is not a single value",
    },
    {
        "relation float",
        function(m)
            m.WidgetPart.relations[1].column = "Tint"
            m.WidgetPart.fields[2] = nil
        end,
        "the relation Tint is not a single value",
    },
    {
        "relation twice",
        function(m)
            m.WidgetPart.relations[2].column = "LinkedWidgetID"
        end,
        "the relation LinkedWidgetID is declared twice",
    },
    {
        "relation target name",
        function(m)
            m.WidgetPart.relations[1].table = "widget"
        end,
        "widget is not a table name",
    },
    {
        "list id twice",
        function(_, l)
            l[2].id = 7
        end,
        "id 7 names WidgetPart and Widget",
    },
    {
        "list table twice",
        function(_, l)
            l[2].table = "WidgetPart"
        end,
        "WidgetPart is listed twice",
    },
    {
        "list id range",
        function(_, l)
            l[1].id = 0
        end,
        "id must be 1 to",
    },
    {
        "required not a boolean",
        function(m)
            m.Widget.required = 0
        end,
        "Widget: required must be a boolean",
    },
    {
        "map of another table",
        function(m)
            m.Widget = m.WidgetPart
        end,
        "Widget: its map names another table",
    },
    {
        "no map",
        function(m)
            m.Widget = nil
        end,
        "Widget: has no map",
    },
    {
        "table name",
        function(_, l)
            l[2].table = "Widget.dbd"
        end,
        "is not a table name",
    },
}
for _, r in ipairs(refusals) do
    local files, err = generate(r[2])
    check("refuses: " .. r[1], files == nil and tostring(err):find(r[3], 1, true) ~= nil, tostring(err))
end

harness.finish("catalog refusals")
