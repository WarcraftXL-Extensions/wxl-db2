-- SPDX-License-Identifier: GPL-3.0-or-later
-- A client record's layout from the generated types header: each member's type, name, element count and offset.

local M = {}

local KINDS = {
    ["int32_t"] = "int",
    ["uint32_t"] = "int",
    ["float"] = "float",
    ["const char *"] = "string",
    ["const char*"] = "string",
}

--- { name = ..., size = n, fields = { { name, type = "int"|"float"|"string", count, offset } ... } }.
function M.Read(path, record)
    local f = assert(io.open(path, "rb"))
    local text = f:read("*a"):gsub("\r\n", "\n")
    f:close()
    local body = text:match("\n%s*struct " .. record .. "\n%s*{\n(.-)\n%s*};")
    assert(body, "types: no struct " .. record .. " in " .. path)
    local fields = {}
    for line in (body .. "\n"):gmatch("([^\n]*)\n") do
        local ctype, name, count, offset = line:match("^%s*(.-)%s+([%w_]+)%[(%d+)%];%s*//%s*0x(%x+)")
        if not ctype then
            ctype, name, offset = line:match("^%s*(.-)%s+([%w_]+);%s*//%s*0x(%x+)")
        end
        if ctype then
            local kind = KINDS[ctype] or error("types: " .. record .. "::" .. name .. " has the type " .. ctype ..
                                               ", which a binding cannot fill")
            fields[#fields + 1] = { name = name, type = kind, ctype = ctype, count = tonumber(count) or 1,
                                    offset = tonumber(offset, 16) }
        end
    end
    local size = text:match("static_assert%(sizeof%(" .. record .. "%) == 0x(%x+)%);")
    assert(size, "types: no size of " .. record)
    return { name = record, size = tonumber(size, 16), fields = fields }
end

return M
