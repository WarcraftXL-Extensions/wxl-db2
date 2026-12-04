-- SPDX-License-Identifier: GPL-3.0-or-later
-- Writes the catalogue (tools/catalog/catalog.lua, map format in wxl_docs/extensions/wxl-db2/catalog-generator.md):
--
--   luajit tools/catalog/gen.lua --dbd <WoWDBDefs definitions folder> --sdk <SDK include folder> [--root <repo dir>]
--          [--list <tables.lua>] [--maps <folder of <Table>.lua>] [--check]
--
-- The tables' C APIs go to <sdk>/wxl/db2/<Table>.h (the folder holding wxl/, which must hold wxl/db2), the decoder's
-- declarations to <root>/src/catalog/gen. The root defaults to the repository holding this script, the list to
-- <root>/tools/catalog/tables.lua and the maps to <root>/tools/catalog/maps. --check writes nothing and exits 1 when a
-- file in either folder is not what the definitions give.

local here = (arg[0]:match("^(.*)[/\\]") or ".")
package.path = here .. "/?.lua;" .. here .. "/../bindings/?.lua;" .. package.path
local catalog = require("catalog")

local function usage(why)
    io.stderr:write("catalog: " .. why .. "\n")
    os.exit(2)
end

local opts = { root = here .. "/../.." }
local i = 1
while i <= #arg do
    local a = arg[i]
    if a == "--check" then
        opts.check = true
    elseif a == "--dbd" or a == "--sdk" or a == "--root" or a == "--list" or a == "--maps" then
        opts[a:sub(3)] = arg[i + 1] or usage(a .. " needs a value")
        i = i + 1
    else
        usage("unexpected " .. a)
    end
    i = i + 1
end
if not opts.dbd then
    usage("--dbd is required")
end
if not opts.sdk then
    usage("--sdk is required (the SDK's include folder)")
end
local list = opts.list or (opts.root .. "/tools/catalog/tables.lua")
local maps = opts.maps or (opts.root .. "/tools/catalog/maps")

local ok, files = pcall(function()
    return catalog.Generate({
        list = catalog.LoadFile(list),
        dbd = opts.dbd,
        map = function(name)
            return catalog.LoadFile(maps .. "/" .. name .. ".lua")
        end,
    })
end)
if not ok then
    io.stderr:write(tostring(files) .. "\n")
    os.exit(1)
end
local roots = { repo = opts.root, sdk = opts.sdk }
if opts.check then
    local stale = catalog.Stale(roots, files)
    for _, path in ipairs(stale) do
        io.stderr:write("catalog --check: " .. path .. " is not what the definitions give\n")
    end
    if #stale > 0 then
        os.exit(1)
    end
    print(string.format("catalog --check: %d files current", #files))
else
    local written, err = pcall(catalog.Write, roots, files)
    if not written then
        io.stderr:write(tostring(err) .. "\n")
        os.exit(1)
    end
    print(string.format("catalog: wrote %d files", #files))
end
