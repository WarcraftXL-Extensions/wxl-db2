-- SPDX-License-Identifier: GPL-3.0-or-later
-- The committed bindings against their definitions: `luajit tools/bindings/check.lua <repo dir>` with WXL_DBD_DIR
-- (the .dbd folder), WXL_DB2_DIR (a folder holding dbfilesclient\) and WXL_SDK_INCLUDE (the SDK's include folder,
-- holding wxl/offsets with the client records); exit 77 (skipped) without them.

local root = arg[1] or "."
local dbd, db2, sdk = os.getenv("WXL_DBD_DIR"), os.getenv("WXL_DB2_DIR"), os.getenv("WXL_SDK_INCLUDE")
if not dbd or dbd == "" or not db2 or db2 == "" or not sdk or sdk == "" then
    print("skipped: needs WXL_DBD_DIR, WXL_DB2_DIR and WXL_SDK_INCLUDE")
    os.exit(77)
end
local lua = arg[-1] or "luajit"
local failed = 0
local tables = {
    "LiquidType", "LiquidMaterial", "GroundEffectTexture", "GroundEffectDoodad",
    "ZoneMusic", "SoundAmbience", "ZoneIntroMusicTable", "TerrainType", "TerrainTypeSounds", "FootstepTerrainLookup",
    "CreatureDisplayInfo", "CreatureDisplayInfoExtra", "CreatureModelData", "GameObjectDisplayInfo", "Emotes",
}
for _, t in ipairs(tables) do
    local cmd = string.format('"%s" "%s/tools/bindings/bind.lua" --map "%s/tools/bindings/maps/%s.lua" --dbd "%s" ' ..
                              '--db2 "%s/dbfilesclient/%s.db2" --sdk "%s" ' ..
                              '--out "%s/src/tables/gen/%sBinding.gen.hpp" --check',
                              lua, root, root, t, dbd, db2, t:lower(), sdk, root, t)
    -- cmd.exe drops the first and the last quote of a command that holds several: one more pair keeps them.
    if package.config:sub(1, 1) == "\\" then
        cmd = '"' .. cmd .. '"'
    end
    local ok = os.execute(cmd)
    if ok ~= 0 and ok ~= true then failed = failed + 1 end
end
os.exit(failed == 0 and 0 or 1)
