-- SPDX-License-Identifier: GPL-3.0-or-later
-- The catalogue: from a table's .dbd block and its map, the declaration the decoder reads
-- (src/catalog/gen/<Table>.gen.hpp in the repository) and the table's C API (wxl/db2/<Table>.h in the SDK's include
-- folder); from the list of tables, src/catalog/gen/Catalog.gen.hpp. The map format is in
-- wxl_docs/extensions/wxl-db2/catalog-generator.md. The caller puts tools/bindings on package.path (dbd.lua) and this
-- folder (render.lua). Errors are raised as "catalog: <table>: <why>".

local dbd = require("dbd")
local render = require("render")

local M = {}

local MAX_TABLES = 4096
local MAX_ID = 0xFFFF
local MAX_VERSION = 0xFFFF
local MAX_FIELDS = 1024
local MAX_NAME = 64
local MAX_PATH = 260

-- Map kind -> catalog::Kind, and back.
local KINDS = { value = "Value", float = "Float", string = "String", sparse_string = "SparseString" }
local MAP_NAMES = { Value = "value", Float = "float", String = "string", SparseString = "sparse_string" }

local MAP_KEYS = {
    table = true,
    layout = true,
    anyLayout = true,
    sparse = true,
    required = true,
    file = true,
    version = true,
    fields = true,
    parent = true,
    relations = true,
}

-- Member names the row struct holds already, and C and C++ keywords.
local RESERVED = {}
for word in
    ([[structSize id auto break case char const continue default do double else enum extern float for goto
    if inline int long register restrict return short signed sizeof static struct switch typedef union unsigned void
    volatile while bool catch class delete false friend namespace new operator private protected public template this
    throw true try using virtual]]):gmatch("%S+")
do
    RESERVED[word] = true
end

local function fail(who, fmt, ...)
    error("catalog: " .. who .. ": " .. string.format(fmt, ...), 0)
end

local function isInteger(v, low, high)
    return type(v) == "number" and v == math.floor(v) and v >= low and v <= high
end

local function tableName(who, v)
    if type(v) ~= "string" or #v > MAX_NAME or not v:match("^%u%w*$") then
        fail(who, "%s is not a table name (letters and digits, a capital first)", tostring(v))
    end
    return v
end

local function columnName(who, v)
    if type(v) ~= "string" or #v > MAX_NAME or not v:match("^[%a_][%w_]*$") then
        fail(who, "%s is not a column name", tostring(v))
    end
    return v
end

local function exposedName(who, v)
    if type(v) ~= "string" or #v > MAX_NAME or not v:match("^%l%w*$") or RESERVED[v] then
        fail(who, "%s is not an exposed name (lowerCamelCase, not reserved)", tostring(v))
    end
    return v
end

--- ChrRaces -> CHR_RACES, TraitNodeXTraitCond -> TRAIT_NODE_X_TRAIT_COND.
function M.UpperSnake(name)
    local s = name:gsub("(%l)(%u)", "%1_%2"):gsub("(%d)(%u)", "%1_%2"):gsub("(%u)(%u%l)", "%1_%2")
    return s:upper()
end

--- A Lua data file (a map or the list), run without access to anything: a table, or an error.
function M.LoadFile(path)
    local f, err = io.open(path, "rb")
    if not f then
        error("catalog: " .. tostring(err), 0)
    end
    local text = f:read("*a")
    f:close()
    if text:sub(1, 1) == "\27" then
        error("catalog: " .. path .. " is bytecode, not text", 0)
    end
    local chunk, why = loadstring(text, "@" .. path)
    if not chunk then
        error("catalog: " .. why, 0)
    end
    setfenv(chunk, {})
    local ok, value = pcall(chunk)
    if not ok then
        error("catalog: " .. path .. ": " .. tostring(value), 0)
    end
    if type(value) ~= "table" then
        error("catalog: " .. path .. " does not return a table", 0)
    end
    return value
end

--- The list of tables, checked: { { id = n, table = "Name" }, ... } sorted by id.
function M.CheckList(list)
    if type(list) ~= "table" or #list == 0 or #list > MAX_TABLES then
        fail("list", "needs 1 to %d tables", MAX_TABLES)
    end
    local ids, names, out = {}, {}, {}
    for i, e in ipairs(list) do
        if type(e) ~= "table" then
            fail("list", "entry %d is not a table", i)
        end
        local name = tableName("list", e.table)
        if not isInteger(e.id, 1, MAX_ID) then
            fail("list", "%s: id must be 1 to %d", name, MAX_ID)
        end
        if ids[e.id] then
            fail("list", "id %d names %s and %s", e.id, ids[e.id], name)
        end
        if names[name] then
            fail("list", "%s is listed twice", name)
        end
        ids[e.id], names[name] = name, true
        out[#out + 1] = { id = e.id, table = name }
    end
    table.sort(out, function(a, b)
        return a.id < b.id
    end)
    return out
end

local function kindOf(who, column, sparse)
    if column.type == "int" then
        return "Value"
    end
    if column.type == "float" then
        return "Float"
    end
    if column.type == "string" or column.type == "locstring" then
        return sparse and "SparseString" or "String"
    end
    fail(who, "%s is a %s column, which the decoder does not read", column.name, tostring(column.type))
end

--- A table's model from its map and its .dbd block (dbdDir/<Table>.dbd, the block of map.layout).
function M.Build(map, dbdDir, id)
    if type(map) ~= "table" then
        fail("map", "is not a table")
    end
    local who = tableName("map", map.table)
    for k in pairs(map) do
        if not MAP_KEYS[k] then
            fail(who, "unknown map key %s", tostring(k))
        end
    end
    if not isInteger(map.layout, 0, 0xFFFFFFFF) then
        fail(who, "layout must be a 32-bit number")
    end
    if map.anyLayout ~= nil and type(map.anyLayout) ~= "boolean" then
        fail(who, "anyLayout must be a boolean")
    end
    if map.sparse ~= nil and type(map.sparse) ~= "boolean" then
        fail(who, "sparse must be a boolean")
    end
    if map.required ~= nil and type(map.required) ~= "boolean" then
        fail(who, "required must be a boolean")
    end
    if type(map.file) ~= "string" or #map.file > MAX_PATH or not map.file:match("^[%w_%-\\]+%.db2$") then
        fail(who, "file must be a .db2 path (letters, digits, _ - and \\)")
    end
    local version = map.version or 1
    if not isInteger(version, 1, MAX_VERSION) then
        fail(who, "version must be 1 to %d", MAX_VERSION)
    end
    if type(map.fields) ~= "table" or #map.fields > MAX_FIELDS then
        fail(who, "fields must be a list of at most %d fields", MAX_FIELDS)
    end

    local ok, def = pcall(dbd.Read, dbdDir .. "/" .. who .. ".dbd", map.layout)
    if not ok then
        fail(who, "%s", tostring(def))
    end
    local sparse = map.sparse == true

    local physical, byColumn, idColumn, relationColumn = {}, {}, nil, nil
    for _, f in ipairs(def.fields) do
        if f.id then
            idColumn = f
        end
        if f.noninline and f.relation then
            relationColumn = f
        end
        if not f.noninline then
            f.index = #physical
            f.kind = kindOf(who, f, sparse)
            physical[#physical + 1] = f
        end
        byColumn[f.name] = f
    end
    if #physical == 0 or #physical > MAX_FIELDS then
        fail(who, "the layout has %d physical fields", #physical)
    end

    local names, usedColumns = {}, {}
    local function useName(name, column)
        if names[name] then
            fail(who, "%s is exposed twice (%s, %s)", name, names[name], column)
        end
        names[name] = column
    end
    local function useColumn(column)
        if usedColumns[column] then
            fail(who, "%s is named twice", column)
        end
        usedColumns[column] = true
    end
    local function plainColumn(column, what)
        local f = byColumn[columnName(who, column)]
        if not f then
            fail(who, "no column %s in layout %08X", column, map.layout)
        end
        if f.id then
            fail(who, "%s is the row id (exposed as id), not %s", column, what)
        end
        if f.noninline then
            fail(who, "%s is the file's relationship block: name it as the parent", column)
        end
        return f
    end

    local columns = {}
    for i, e in ipairs(map.fields) do
        if type(e) ~= "table" then
            fail(who, "field %d is not a table", i)
        end
        local column = columnName(who, e[1])
        local f = plainColumn(column, "a kept field")
        local name = exposedName(who, e[2])
        local kind = KINDS[e[3]]
        if not kind then
            fail(who, "%s: kind %s is unknown", column, tostring(e[3]))
        end
        if kind ~= f.kind then
            fail(who, "%s is declared %s, the layout makes it %s", column, e[3], MAP_NAMES[f.kind])
        end
        local count = e[4] or 1
        if not isInteger(count, 1, 0xFFFF) or count ~= f.count then
            fail(who, "%s holds %d elements, the map says %s", column, f.count, tostring(e[4]))
        end
        if kind == "Value" and f.bits > 32 then
            fail(who, "%s is a %d-bit column", column, f.bits)
        end
        useColumn(column)
        useName(name, column)
        columns[#columns + 1] = { column = column, name = name, kind = kind, field = f.index, count = f.count }
    end

    local parent
    if map.parent ~= nil then
        local p = map.parent
        if type(p) ~= "table" then
            fail(who, "parent is not a table")
        end
        local column = columnName(who, p.column)
        local f = byColumn[column] or fail(who, "no column %s in layout %08X", column, map.layout)
        local source
        if relationColumn and f == relationColumn then
            source = "ParentId"
        else
            f = plainColumn(column, "a parent")
            if f.count ~= 1 or f.kind ~= "Value" then
                fail(who, "the parent %s is not a single value", column)
            end
            source = "Field"
        end
        useColumn(column)
        local name = exposedName(who, p.name)
        useName(name, column)
        parent = { column = column, name = name, table = tableName(who, p.table), source = source, field = f.index }
    end

    local relations = {}
    if map.relations ~= nil then
        if type(map.relations) ~= "table" or #map.relations > MAX_FIELDS then
            fail(who, "relations is not a list")
        end
        local finders = {}
        for i, r in ipairs(map.relations) do
            if type(r) ~= "table" then
                fail(who, "relation %d is not a table", i)
            end
            local column = columnName(who, r.column)
            local f = plainColumn(column, "a relation")
            if f.count ~= 1 or f.kind ~= "Value" then
                fail(who, "the relation %s is not a single value", column)
            end
            if finders[column] then
                fail(who, "the relation %s is declared twice", column)
            end
            finders[column] = true
            relations[#relations + 1] = { column = column, table = tableName(who, r.table), field = f.index }
        end
    end

    return {
        table = who,
        id = id,
        macro = M.UpperSnake(who),
        layout = map.layout,
        anyLayout = map.anyLayout == true,
        sparse = sparse,
        required = map.required ~= false,
        file = map.file,
        version = version,
        physical = physical,
        idColumn = idColumn,
        columns = columns,
        parent = parent,
        relations = relations,
    }
end

--- Every output: { { base = "repo" or "sdk", path = "...", text = "..." }, ... }, the path relative to the folder its
--- base names (the repository, or the SDK's include folder). `opts.list`: the list (tables.lua); `opts.map(name)`:
--- the map of a table; `opts.dbd`: the definitions folder.
function M.Generate(opts)
    local list = M.CheckList(opts.list)
    local models, known = {}, {}
    for _, e in ipairs(list) do
        local map = opts.map(e.table)
        if type(map) ~= "table" then
            fail(e.table, "has no map")
        elseif map.table ~= e.table then
            fail(e.table, "its map names another table")
        end
        models[#models + 1] = M.Build(map, opts.dbd, e.id)
        known[e.table] = true
    end
    local files = {}
    for _, m in ipairs(models) do
        files[#files + 1] =
            { base = "repo", path = "src/catalog/gen/" .. m.table .. ".gen.hpp", text = render.Gen(m, known) }
        files[#files + 1] = { base = "sdk", path = "wxl/db2/" .. m.table .. ".h", text = render.Api(m) }
    end
    files[#files + 1] = { base = "repo", path = "src/catalog/gen/Catalog.gen.hpp", text = render.Catalog(models) }
    return files
end

local function read(path)
    local f = io.open(path, "rb")
    if not f then
        return nil
    end
    local text = f:read("*a"):gsub("\r\n", "\n")
    f:close()
    return text
end

-- Where an output goes: `roots[file.base]` .. "/" .. file.path.
local function place(roots, file)
    local root = roots[file.base]
    if type(root) ~= "string" or root == "" then
        error("catalog: no folder for the " .. tostring(file.base) .. " outputs", 0)
    end
    return root .. "/" .. file.path
end

--- The outputs whose file differs (or is absent), as "<base>:<path>". `roots`: { repo = <repository>, sdk = <the SDK's
--- include folder> }.
function M.Stale(roots, files)
    local stale = {}
    for _, file in ipairs(files) do
        if read(place(roots, file)) ~= file.text then
            stale[#stale + 1] = file.base .. ":" .. file.path
        end
    end
    return stale
end

--- Writes the outputs under `roots` (as M.Stale; the folders must exist).
function M.Write(roots, files)
    for _, file in ipairs(files) do
        local f, err = io.open(place(roots, file), "wb")
        if not f then
            error("catalog: " .. tostring(err), 0)
        end
        f:write(file.text)
        f:close()
    end
end

return M
