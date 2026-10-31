-- SPDX-License-Identifier: GPL-3.0-or-later
-- The committed bindings against their definitions: `luajit tools/bindings/check.lua <repo dir>` with WXL_DBD_DIR
-- (the .dbd folder) and WXL_DB2_DIR (a folder holding dbfilesclient\); exit 77 (skipped) without them.

local root = arg[1] or "."
local dbd, db2 = os.getenv("WXL_DBD_DIR"), os.getenv("WXL_DB2_DIR")
if not dbd or dbd == "" or not db2 or db2 == "" then
    print("skipped: needs WXL_DBD_DIR and WXL_DB2_DIR")
    os.exit(77)
end
local lua = arg[-1] or "luajit"
local failed = 0
for _, t in ipairs({ "LiquidType", "LiquidMaterial", "GroundEffectTexture", "GroundEffectDoodad" }) do
    local cmd = string.format('"%s" "%s/tools/bindings/bind.lua" --map "%s/tools/bindings/maps/%s.lua" --dbd "%s" ' ..
                              '--db2 "%s/dbfilesclient/%s.db2" --types "%s/src/gen/Types.gen.hpp" --out "%s/src/tables/gen/%sBinding.gen.hpp" --check',
                              lua, root, root, t, dbd, db2, t:lower(), root, root, t)
    local ok = os.execute(cmd)
    if ok ~= 0 and ok ~= true then failed = failed + 1 end
end
os.exit(failed == 0 and 0 or 1)
