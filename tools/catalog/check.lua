-- SPDX-License-Identifier: GPL-3.0-or-later
-- The committed catalogue against its definitions: `luajit tools/catalog/check.lua <repo dir>` with WXL_DBD_DIR (the
-- .dbd folder) and WXL_SDK_INCLUDE (the SDK's include folder, holding wxl/db2); exit 77 (skipped) without them.

local here = (arg[0]:match("^(.*)[/\\]") or ".")
package.path = here .. "/?.lua;" .. here .. "/../bindings/?.lua;" .. package.path
local catalog = require("catalog")

local root = arg[1] or "."
local dbd, sdk = os.getenv("WXL_DBD_DIR"), os.getenv("WXL_SDK_INCLUDE")
if not dbd or dbd == "" or not sdk or sdk == "" then
    print("skipped: needs WXL_DBD_DIR and WXL_SDK_INCLUDE")
    os.exit(77)
end
local ok, files = pcall(function()
    return catalog.Generate({
        list = catalog.LoadFile(root .. "/tools/catalog/tables.lua"),
        dbd = dbd,
        map = function(name)
            return catalog.LoadFile(root .. "/tools/catalog/maps/" .. name .. ".lua")
        end,
    })
end)
if not ok then
    io.stderr:write(tostring(files) .. "\n")
    os.exit(1)
end
local stale = catalog.Stale({ repo = root, sdk = sdk }, files)
for _, path in ipairs(stale) do
    io.stderr:write("catalog check: " .. path .. " is not what the definitions give\n")
end
if #stale > 0 then
    os.exit(1)
end
print(string.format("catalog check: %d files current", #files))
