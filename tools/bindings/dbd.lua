-- SPDX-License-Identifier: GPL-3.0-or-later
-- A table definition (.dbd): its column types, and the fields of the block that names a layout hash.

local M = {}

local function lines(text)
    local out = {}
    for line in (text .. "\n"):gmatch("([^\n]*)\n") do
        out[#out + 1] = (line:gsub("\r$", ""))
    end
    return out
end

--- Column name -> { type = "int"|"float"|"string"|"locstring", ref = "Table::Field" or nil }.
local function columns(all)
    local cols, i = {}, 1
    assert(all[1] and all[1]:match("^COLUMNS"), "dbd: no COLUMNS block")
    i = 2
    while all[i] and all[i]:match("%S") do
        local line = all[i]:gsub("//.*$", "")
        local ctype, ref, name = line:match("^%s*(%w+)<([%w_:]+)>%s+([%w_]+)%??")
        if not ctype then
            ctype, name = line:match("^%s*(%w+)%s+([%w_]+)%??")
        end
        if ctype then
            cols[name] = { type = ctype, ref = ref }
        end
        i = i + 1
    end
    return cols, i
end

--- One field line of a block: `$noninline,id$ID<32>`, `Texture[6]`, `SoundBank<u8>`.
local function field(line, cols)
    line = line:gsub("//.*$", ""):match("^%s*(.-)%s*$")
    local annot, rest = line:match("^%$([%w,]+)%$(.*)$")
    rest = rest or line
    local name = rest:match("^([%w_]+)")
    local unsigned, bits = rest:match("<(u?)(%d+)>")
    local count = rest:match("%[(%d+)%]")
    local flags = {}
    for a in (annot or ""):gmatch("[^,]+") do
        flags[a] = true
    end
    local col = cols[name] or error("dbd: field " .. tostring(name) .. " has no column")
    return {
        name = name,
        type = col.type,
        ref = col.ref,
        unsigned = unsigned == "u",
        bits = tonumber(bits) or 32,
        count = tonumber(count) or 1,
        noninline = flags.noninline or false,
        id = flags.id or false,
        relation = flags.relation or false,
    }
end

--- The block of `path` whose LAYOUT line names `layout` (a number): { fields = {...}, columns = {...} }.
function M.Read(path, layout)
    local f = assert(io.open(path, "rb"))
    local all = lines(f:read("*a"))
    f:close()
    local cols, i = columns(all)
    local want = string.format("%08X", layout)
    while i <= #all do
        while all[i] and not all[i]:match("%S") do
            i = i + 1
        end
        local block = {}
        while all[i] and all[i]:match("%S") do
            block[#block + 1] = all[i]
            i = i + 1
        end
        local named = false
        for _, line in ipairs(block) do
            local hashes = line:match("^LAYOUT%s+(.*)$")
            if hashes and (", " .. hashes:upper() .. ","):find(", " .. want .. ",", 1, true) then
                named = true
            end
        end
        if named then
            local fields = {}
            for _, line in ipairs(block) do
                if not line:match("^LAYOUT") and not line:match("^BUILD") and not line:match("^COMMENT") then
                    fields[#fields + 1] = field(line, cols)
                end
            end
            return { fields = fields, columns = cols }
        end
    end
    error(string.format("dbd: %s has no block for layout %s", path, want))
end

return M
