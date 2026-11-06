-- Writes small FileDataID -> path tables with DB2Gen's WDC1 writer, for FdidTablesTest.
-- usage: luajit fdid_fixtures.lua <DB2Gen folder> <output folder>
local gen_dir, out_dir = arg[1], arg[2]
assert(gen_dir and out_dir, "usage: fdid_fixtures.lua <DB2Gen folder> <output folder>")
package.path = gen_dir .. "/?.lua;" .. package.path
local wdc1 = require("wdc1")

local function write(name, rows)
  wdc1.write_wdc1(out_dir .. "/" .. name, rows)
end

-- Two rows share one path (the writer dedupes it in the string block).
write("texture_a.db2", {
  { 105, "world\\a\\two.blp" },
  { 100, "world\\a\\one.blp" },
  { 7, "textures\\seven.blp" },
  { 8, "textures\\seven.blp" },
})
-- A later table: renames 105, adds 300 with '/' separators (DB2Gen's --sep slash).
write("model_b.db2", {
  { 105, "world\\b\\two_new.blp" },
  { 300, "world/b/Three.M2" },
  { 301, "world/b/Hall.wmo" },
})
write("empty.db2", {})
