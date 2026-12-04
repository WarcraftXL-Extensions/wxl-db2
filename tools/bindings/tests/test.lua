-- SPDX-License-Identifier: GPL-3.0-or-later
-- The binding writer on the fixture (tests/sdk, tests/dbd, tests/maps): the SDK header reader, the committed
-- tests/expected output, a column filling a list of fields, and maps the record refuses. `luajit
-- tools/bindings/tests/test.lua`; exit 0 when every case passes, 1 otherwise. Writes only temporary files
-- (os.tmpname).

local here = (arg[0]:match("^(.*)[/\\]") or ".")
package.path = here .. "/../?.lua;" .. package.path
local rec = require("rec")

local lua = arg[-1] or "luajit"
local sdk, dbdDir = here .. "/sdk", here .. "/dbd"
local failed, passed = 0, 0

local function check(name, ok, why)
    if ok then
        passed = passed + 1
    else
        failed = failed + 1
        io.stderr:write("FAIL " .. name .. (why and (": " .. why) or "") .. "\n")
    end
end

local function slurp(path)
    local f = io.open(path, "rb")
    if not f then return nil end
    local text = f:read("*a")
    f:close()
    return text
end

-- The record's fields by name.
local function byName(r)
    local out = {}
    for _, f in ipairs(r.fields) do out[f.name] = f end
    return out
end

-- The header reader: size, kinds, counts, offsets; folded and untyped members left out; CRLF read as LF.
do
    local r = rec.Read(sdk, "GadgetRec")
    local f = byName(r)
    check("rec size", r.name == "GadgetRec" and r.size == 0x48, tostring(r.size))
    check("rec count", #r.fields == 12, tostring(#r.fields))
    check("rec ptr", f.m_name and f.m_name.type == "string" and f.m_name.offset == 4 and f.m_name.count == 1)
    check("rec array", f.m_boundsMax and f.m_boundsMax.type == "float" and f.m_boundsMax.count == 3
          and f.m_boundsMax.offset == 0x2C)
    check("rec u32", f.m_flags and f.m_flags.type == "int" and f.m_flags.offset == 0x44)
    check("rec folded", f.m_cache == nil)
    check("rec untyped", f.m_pad == nil)
    check("rec layout block ignored", f.m_other == nil)
    check("rec order", r.fields[1].name == "m_id" and r.fields[12].name == "m_flags")
end

-- The reader's refusals: an unbindable type names the member; a missing header; a record name that is no identifier.
do
    local ok, err = pcall(rec.Read, sdk, "BadRec")
    check("rec u8", not ok and err:find("BadRec::m_alpha", 1, true) and err:find("u8", 1, true), tostring(err))
    ok, err = pcall(rec.Read, sdk, "MissingRec")
    check("rec missing", not ok and err:find("MissingRec.hpp", 1, true), tostring(err))
    ok, err = pcall(rec.Read, sdk, "../GadgetRec")
    check("rec name", not ok and err:find("identifier", 1, true), tostring(err))
end

-- Runs bind.lua on `map` (a path); true when it succeeded, and what it wrote to stdout and stderr.
local function bind(map)
    local out, errPath = os.tmpname(), os.tmpname()
    local cmd = string.format('"%s" "%s/../bind.lua" --map "%s" --dbd "%s" --layout 0000BB01 --sdk "%s" >"%s" 2>"%s"',
                              lua, here, map, dbdDir, sdk, out, errPath)
    -- cmd.exe drops the first and the last quote of a command that holds several: one more pair keeps them.
    if package.config:sub(1, 1) == "\\" then
        cmd = '"' .. cmd .. '"'
    end
    local status = os.execute(cmd)
    -- Windows writes stdout in text mode: its line ends come back as CRLF.
    local text, err = (slurp(out) or ""):gsub("\r\n", "\n"), slurp(errPath) or ""
    os.remove(out)
    os.remove(errPath)
    return status == 0 or status == true, text, err
end

-- Runs bind.lua on a map written from `body` (the text after `return `).
local function bindWith(body)
    local path = os.tmpname()
    local f = assert(io.open(path, "wb"))
    f:write('return { table = "Gadget", record = "GadgetRec", file = "DBFilesClient\\\\Gadget.db2", ' .. body .. " }\n")
    f:close()
    local ok, text, err = bind(path)
    os.remove(path)
    return ok, text, err
end

-- The fixture gives the committed expected file.
do
    local ok, text, err = bind(here .. "/maps/Gadget.lua")
    local want = (slurp(here .. "/expected/GadgetBinding.gen.hpp") or ""):gsub("\r\n", "\n")
    check("bind fixture", ok and text == want, err)
end

-- A list shorter than the column: the tail is never decoded, and the report names the fields.
do
    local ok, text, err = bindWith('names = { Box = { "m_boxMinX", "m_boundsMin" } }')
    local last = "{0x028, Kind::Float, 2, 3, Cast::Copy}, // m_boundsMin[2] <- Box[3]"
    local tail = "//   Box[4..5]: GadgetRec::m_boxMinX, m_boundsMin hold 4"
    check("bind short list", ok and text:find(last, 1, true) and text:find(tail, 1, true), err)
end

-- Maps the record refuses: a listed field it lacks, a listed field of another type, a named field it lacks, a list
-- for a column the map marks untranslated, an id field it lacks.
do
    local cases = {
        { "list missing", 'names = { Box = { "m_boxMinX", "m_nope" } }', "m_nope" },
        { "list type", 'names = { Sound = { "m_boxMinX" } }', "Sound is a int column" },
        { "name missing", 'names = { Sound = "m_nope" }', "m_nope" },
        { "list untranslated", 'names = { Sound = { "m_sound" } }, untranslated = { Sound = "x" }', "list of fields" },
        { "id missing", 'id = "m_nope"', "m_nope" },
    }
    for _, c in ipairs(cases) do
        local ok, _, err = bindWith(c[2])
        check("bind refuses " .. c[1], not ok and err:find(c[3], 1, true), err)
    end
end

print(string.format("bindings tool: %d passed, %d failed", passed, failed))
os.exit(failed == 0 and 0 or 1)
