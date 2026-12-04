-- SPDX-License-Identifier: GPL-3.0-or-later
-- Writes a table's binding: which client record field each retail column fills, from a .dbd, the file's layout
-- and the client's record layout in the SDK's offsets headers (<include dir>/wxl/offsets/<Rec>.hpp).
--
--   luajit tools/bindings/bind.lua --map tools/bindings/maps/LiquidType.lua --dbd <dir or file.dbd>
--          (--db2 <file.db2> | --layout <hex>) --sdk <include dir> [--out <file>] [--check]
--
-- A record field takes the column of its name by rule (`MaxDarkenDepth` fills `m_maxDarkenDepth`), or the map's
-- name; arrays bind element by element up to the shorter. A map may name a list of fields for one column: the
-- column's elements fill the fields' elements in turn (`GeoBox[6]` into six scalars, or into two arrays of 3).
-- A field the map names must exist in the record. A record field without a column, or whose column the
-- map marks as meaning something else in the client, keeps the record constructor's value; a column no field
-- takes is never decoded. Both are listed in the output. A FileDataID column the map names in `files` fills a
-- path field with the id's canonical name (its extension, and the folder the client puts in front of the field).
-- A map's `id` names the record field holding the row id (m_id by default), its `generated` the generated id a table
-- the client indexes by row number holds (filled with the row id as well).

local here = (arg[0]:match("^(.*)[/\\]") or ".")
package.path = here .. "/?.lua;" .. package.path
local dbd = require("dbd")
local rec = require("rec")

local function usage(why)
    io.stderr:write("bind: " .. why .. "\n")
    os.exit(2)
end

local opts = {}
local i = 1
while i <= #arg do
    local a = arg[i]
    if a == "--check" then
        opts.check = true
    elseif a:match("^%-%-") then
        opts[a:sub(3)] = arg[i + 1] or usage(a .. " needs a value")
        i = i + 1
    else
        usage("unexpected " .. a)
    end
    i = i + 1
end
if not opts.map then usage("--map is required") end
local map = dofile(opts.map)

local function layoutOf(path)
    local f = assert(io.open(path, "rb"))
    local head = f:read(160)
    f:close()
    if not head or #head < 160 or head:sub(1, 3) ~= "WDC" then usage(path .. " is not a WDC file") end
    local b1, b2, b3, b4 = head:byte(157, 160)
    return ((b4 * 256 + b3) * 256 + b2) * 256 + b1
end

local layout = opts.layout and tonumber(opts.layout, 16) or (opts.db2 and layoutOf(opts.db2))
if not layout then usage("--db2 or --layout is required") end
if not opts.dbd then usage("--dbd is required") end
if not opts.sdk then usage("--sdk is required (the folder holding wxl/offsets)") end
local dbdPath = opts.dbd:match("%.dbd$") and opts.dbd or (opts.dbd .. "/" .. map.table .. ".dbd")
local def = dbd.Read(dbdPath, layout)
local record = rec.Read(opts.sdk, map.record)

local function ruleName(column)
    return "m_" .. column:sub(1, 1):lower() .. column:sub(2)
end

-- Physical fields: the record's columns in file order (a non-inline id or relation is not in the record).
local physical, idColumn = {}, nil
for _, f in ipairs(def.fields) do
    if f.id then idColumn = f.name end
    if not f.noninline then
        f.index = #physical
        physical[#physical + 1] = f
    end
end

local byField = {}
for _, f in ipairs(record.fields) do byField[f.name] = f end

local function cast(f)
    if f.type == "int" and not f.unsigned and f.bits == 8 then return "Sign8" end
    if f.type == "int" and not f.unsigned and f.bits == 16 then return "Sign16" end
    if f.type == "int" and f.unsigned and f.bits == 8 then return "Unsigned8" end
    if f.type == "int" and f.unsigned and f.bits == 16 then return "Unsigned16" end
    return "Copy"
end

local bound, untranslated, unread, filled, files = {}, {}, {}, {}, {}
local idField = map.id or "m_id"
if map.id and not byField[map.id] then error("bind: no field " .. map.id .. " in " .. record.name) end
if byField[idField] then
    bound[#bound + 1] = { offset = byField[idField].offset, kind = "Id", field = 0, element = 0, cast = "Copy",
                          what = idField .. " <- " .. (idColumn or "the row id") }
    filled[idField] = { [0] = true }
end
-- A table the client indexes by a generated id (its own file's row number) takes the row's id there too.
if map.generated then
    local g = byField[map.generated] or error("bind: no field " .. map.generated .. " in " .. record.name)
    bound[#bound + 1] = { offset = g.offset, kind = "Id", field = 0, element = 0, cast = "Copy",
                          what = map.generated .. " <- " .. (idColumn or "the row id") }
    filled[map.generated] = { [0] = true }
end

-- The record elements a bound column fills in order: each element of each named field in turn.
local function slotsOf(column, names)
    local slots = {}
    for _, name in ipairs(names) do
        local t = type(name) == "string" and byField[name]
        if not t then error(string.format("bind: %s names %s, no field of %s", column, tostring(name), record.name)) end
        for e = 0, t.count - 1 do slots[#slots + 1] = { field = t, element = e } end
    end
    return slots
end

for _, f in ipairs(physical) do
    if f.id then goto continue end
    local file = (map.files or {})[f.name]
    local mapped = (map.names or {})[f.name]
    local name = file and file.field or mapped or ruleName(f.name)
    local listed = type(name) == "table"
    local target = not listed and byField[name] or nil
    local why = (map.untranslated or {})[f.name]
    if listed and (file or why or #name == 0) then
        error(string.format("bind: %s names a list of fields, which only a bound column can", f.name))
    end
    if mapped and not listed and not target then
        error(string.format("bind: the map names %s for %s, no field of %s", tostring(mapped), f.name, record.name))
    end
    if file then
        if not target or target.type ~= "string" or f.type ~= "int" then
            error(string.format("bind: %s is not an id column filling the path %s::%s", f.name, record.name, name))
        end
        -- An array of ids fills an array of paths element by element, up to the shorter. Several columns may fill one
        -- field: a later one marked `overrides` writes only the rows where it names a file.
        local n = math.min(f.count, target.count)
        filled[name] = filled[name] or {}
        for e = 0, n - 1 do
            local el = target.count > 1 and ("[" .. e .. "]") or ""
            local src = f.count > 1 and ("[" .. e .. "]") or ""
            bound[#bound + 1] = { offset = target.offset + e * 4, kind = "FileName", field = f.index, element = e,
                                  cast = "Copy", what = string.format("%s%s <- the name of %s%s", name, el, f.name, src) }
            files[#files + 1] = { offset = target.offset + e * 4, extension = file.extension, folder = file.folder or "",
                                  column = f.index, baseName = file.baseName, material = file.material,
                                  overrides = file.overrides, what = name .. el .. " <- " .. f.name .. src }
            filled[name][e] = true
        end
        if f.count > n then
            unread[#unread + 1] = { column = f.name, from = n, to = f.count, why = record.name .. "::" .. name ..
                                    " holds " .. target.count }
        end
    elseif why and target then
        untranslated[#untranslated + 1] = { offset = target.offset, field = f.index, column = f.name, rec = name, why = why }
    elseif not target and not listed then
        unread[#unread + 1] = { column = f.name, from = 0, to = f.count, why = "no field in " .. record.name }
    else
        local want = (f.type == "locstring") and "string" or f.type
        local names = listed and name or { name }
        local slots = slotsOf(f.name, names)
        for _, s in ipairs(slots) do
            if want ~= s.field.type then
                error(string.format("bind: %s is a %s column, %s::%s a %s", f.name, f.type, record.name, s.field.name,
                                    s.field.ctype))
            end
        end
        local n = math.min(f.count, #slots)
        for e = 0, n - 1 do
            local s = slots[e + 1]
            local el = s.field.count > 1 and ("[" .. s.element .. "]") or ""
            bound[#bound + 1] = {
                offset = s.field.offset + s.element * 4,
                kind = want == "string" and "String" or (want == "float" and "Float" or "Int"),
                field = f.index, element = e, cast = cast(f),
                what = string.format("%s%s <- %s%s", s.field.name, el, f.name, f.count > 1 and ("[" .. e .. "]") or ""),
            }
            filled[s.field.name] = filled[s.field.name] or {}
            filled[s.field.name][s.element] = true
        end
        if f.count > n then
            unread[#unread + 1] = { column = f.name, from = n, to = f.count, why = record.name .. "::" ..
                                    table.concat(names, ", ") .. (#names > 1 and " hold " or " holds ") .. #slots }
        end
    end
    ::continue::
end

-- Record fields (or their tail elements) no column fills: the constructor's value.
local unbound = {}
for _, f in ipairs(record.fields) do
    for e = 0, f.count - 1 do
        if not (filled[f.name] and filled[f.name][e]) then
            unbound[#unbound + 1] = { offset = f.offset + e * 4,
                                      what = f.name .. (f.count > 1 and ("[" .. e .. "]") or "") }
        end
    end
end

local out = {}
local function w(s, ...) out[#out + 1] = string.format(s, ...) end
local N = map.table
w("// SPDX-License-Identifier: GPL-3.0-or-later")
w("// %s (layout %08X) bound to the client's %s. Generated by tools/bindings: do not edit.", N, layout, record.name)
w("")
w("#pragma once")
w("")
w('#include "tables/Binding.hpp"')
w("")
w("namespace wxl_db2::bindings")
w("{")
w("    using namespace wxl_db2::tables;")
w("")
w("    // Elements of each physical field, in file order.")
local shapes = {}
for _, f in ipairs(physical) do shapes[#shapes + 1] = tostring(f.count) end
w("    inline constexpr uint16_t k%sShapes[] = {%s};", N, table.concat(shapes, ", "))
w("")
w("    // Record offset, kind, physical field, element, cast.")
w("    inline constexpr Bound k%sBound[] = {", N)
for _, b in ipairs(bound) do
    w("        {0x%03X, Kind::%s, %d, %d, Cast::%s}, // %s", b.offset, b.kind, b.field, b.element, b.cast, b.what)
end
w("    };")
w("")
if #untranslated > 0 then
    w("    // Columns whose ids mean something else in the client: the field keeps the constructor's value, the")
    w("    // column is decoded only to count the rows that carry one.")
    w("    inline constexpr Untranslated k%sUntranslated[] = {", N)
    for _, u in ipairs(untranslated) do
        w('        {0x%03X, %d, "%s", "%s"}, // %s', u.offset, u.field, u.column, u.rec, u.why)
    end
    w("    };")
    w("")
end
-- The column and the options are written only for a table that uses an option: the others stay as generated before.
local options = false
for _, f in ipairs(files) do
    options = options or f.baseName or f.material or f.overrides or false
end
if #files > 0 then
    w("    // FileDataID columns filling a path: the fallback name's extension, the folder the client puts in front.")
    if options then
        w("    // Then the physical field; the base name only (no folder, no extension); a MaterialResourcesID (TextureFileData)")
        w("    // in place of a FileDataID; written only when it names a file (an earlier column of the field wrote the others).")
    end
    w("    inline constexpr FileColumn k%sFiles[] = {", N)
    for _, f in ipairs(files) do
        if options then
            w('        {0x%03X, "%s", "%s", %d, %s, %s, %s}, // %s', f.offset, f.extension, (f.folder:gsub("\\", "\\\\")),
              f.column, tostring(f.baseName == true), tostring(f.material == true), tostring(f.overrides == true), f.what)
        else
            w('        {0x%03X, "%s", "%s"}, // %s', f.offset, f.extension, (f.folder:gsub("\\", "\\\\")), f.what)
        end
    end
    w("    };")
    w("")
end
w("    // Record fields no column fills (the constructor's value):%s", #unbound == 0 and " none" or "")
for _, u in ipairs(unbound) do w("    //   0x%03X %s", u.offset, u.what) end
w("    // Columns never decoded:%s", #unread == 0 and " none" or "")
local function span(u)
    if u.from == 0 and u.to == 1 then return "" end
    return u.to - u.from == 1 and string.format("[%d]", u.from) or string.format("[%d..%d]", u.from, u.to - 1)
end
for _, u in ipairs(unread) do w("    //   %s%s: %s", u.column, span(u), u.why) end
w("")
w("    inline constexpr TableBinding k%s = {", N)
w('        "%s", "%s", 0x%08X, 0x%X,', N, (map.file:gsub("\\", "\\\\")), layout, record.size)
w("        k%sShapes, k%sBound, %s, %s,", N, N, #untranslated > 0 and ("k" .. N .. "Untranslated") or "{}",
  #files > 0 and ("k" .. N .. "Files") or "{}")
if map.generated then
    w("        0x%03X, // the client indexes the table by %s", byField[map.generated].offset, map.generated)
end
w("    };")
w("}")
local text = table.concat(out, "\n") .. "\n"

if not opts.out then
    io.write(text)
elseif opts.check then
    local f = io.open(opts.out, "rb")
    local old = f and f:read("*a"):gsub("\r\n", "\n")
    if f then f:close() end
    if old ~= text then
        io.stderr:write("bind --check: " .. opts.out .. " is not what the definition gives\n")
        os.exit(1)
    end
    print("bind --check: " .. opts.out .. " current")
else
    local f = assert(io.open(opts.out, "wb"))
    f:write(text)
    f:close()
    print("bind: wrote " .. opts.out)
end
