-- SPDX-License-Identifier: GPL-3.0-or-later
-- What the catalogue generator's tests share: the fixture (tests/dbd, tests/maps, tests/tables.lua), the folders of its
-- expected outputs, the check counter, and the generator run on the fixture with a change. Each test script puts
-- tests/ on package.path and requires this module.

local here = (arg[0]:match("^(.*)[/\\]") or ".")
package.path = here .. "/../?.lua;" .. here .. "/../../bindings/?.lua;" .. package.path
local catalog = require("catalog")

local dbdDir, expected = here .. "/dbd", here .. "/expected"
local roots = { repo = expected, sdk = expected .. "/include" }
local failed, passed = 0, 0

local function check(name, ok, why)
    if ok then
        passed = passed + 1
    else
        failed = failed + 1
        io.stderr:write("FAIL " .. name .. (why and (": " .. why) or "") .. "\n")
    end
end

local function copy(t)
    if type(t) ~= "table" then
        return t
    end
    local out = {}
    for k, v in pairs(t) do
        out[k] = copy(v)
    end
    return out
end

local list = catalog.LoadFile(here .. "/tables.lua")
local maps = {
    Widget = catalog.LoadFile(here .. "/maps/Widget.lua"),
    WidgetPart = catalog.LoadFile(here .. "/maps/WidgetPart.lua"),
}

-- Generates with `maps` changed by `change(maps, list)`; the outputs, or nil and the error.
local function generate(change)
    local m, l = copy(maps), copy(list)
    if change then
        change(m, l)
    end
    local ok, files = pcall(catalog.Generate, {
        list = l,
        dbd = dbdDir,
        map = function(name)
            return m[name]
        end,
    })
    if ok then
        return files
    end
    return nil, files
end

-- Prints the counts under `label` and exits: 0 when every case passed, 1 otherwise.
local function finish(label)
    print(string.format("%s: %d passed, %d failed", label, passed, failed))
    os.exit(failed == 0 and 0 or 1)
end

return {
    here = here,
    catalog = catalog,
    dbdDir = dbdDir,
    expected = expected,
    roots = roots,
    check = check,
    copy = copy,
    generate = generate,
    finish = finish,
}
