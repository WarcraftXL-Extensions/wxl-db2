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
-- Each table and the header holding its client record.
local tables = {
    { "LiquidType", "src/gen/Types.gen.hpp" },
    { "LiquidMaterial", "src/gen/Types.gen.hpp" },
    { "GroundEffectTexture", "src/gen/Types.gen.hpp" },
    { "GroundEffectDoodad", "src/gen/Types.gen.hpp" },
    { "ZoneMusic", "src/tables/SoundRecords.hpp" },
    { "SoundAmbience", "src/tables/SoundRecords.hpp" },
    { "ZoneIntroMusicTable", "src/tables/SoundRecords.hpp" },
    { "TerrainType", "src/tables/SoundRecords.hpp" },
    { "TerrainTypeSounds", "src/tables/SoundRecords.hpp" },
    { "FootstepTerrainLookup", "src/tables/SoundRecords.hpp" },
    { "CreatureDisplayInfo", "src/tables/DisplayRecords.hpp" },
    { "CreatureDisplayInfoExtra", "src/tables/DisplayRecords.hpp" },
    { "CreatureModelData", "src/tables/DisplayRecords.hpp" },
    { "GameObjectDisplayInfo", "src/tables/DisplayRecords.hpp" },
    { "Emotes", "src/tables/DisplayRecords.hpp" },
}
for _, entry in ipairs(tables) do
    local t, types = entry[1], entry[2]
    local cmd = string.format('"%s" "%s/tools/bindings/bind.lua" --map "%s/tools/bindings/maps/%s.lua" --dbd "%s" ' ..
                              '--db2 "%s/dbfilesclient/%s.db2" --types "%s/%s" --out "%s/src/tables/gen/%sBinding.gen.hpp" --check',
                              lua, root, root, t, dbd, db2, t:lower(), root, types, root, t)
    local ok = os.execute(cmd)
    if ok ~= 0 and ok ~= true then failed = failed + 1 end
end
os.exit(failed == 0 and 0 or 1)
