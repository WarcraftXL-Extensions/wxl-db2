-- SPDX-License-Identifier: GPL-3.0-or-later
-- A client record's layout from the SDK's offsets header (<include dir>/wxl/offsets/<Rec>.hpp, the block
-- `namespace wxl::offsets::<Rec>::fields`): each member's type, name, element count and offset, and the record's size.
-- A member line reads `inline constexpr size_t m_name = 0x10; // i32[2]`. A member marked `folded`, or without a type,
-- is not bindable and is left out.

local M = {}

-- SDK type -> the kind a binding fills. Every pointer member of a client DB record is a string.
local KINDS = { i32 = "int", u32 = "int", f32 = "float", ptr = "string" }

-- The header's text with LF line ends, or an error naming the path.
local function readText(path)
    local f = io.open(path, "rb")
    if not f then error("sdk: no " .. path, 0) end
    local text = f:read("*a")
    f:close()
    return (text:gsub("\r\n", "\n"))
end

--- { name = ..., size = n, fields = { { name, type = "int"|"float"|"string", ctype, count, offset } ... } }, the
--- fields in the header's order. `include` is the folder holding wxl/offsets.
function M.Read(include, record)
    if type(record) ~= "string" or not record:match("^[%a_][%w_]*$") then
        error("sdk: the record name " .. tostring(record) .. " is not an identifier", 0)
    end
    local path = include .. "/wxl/offsets/" .. record .. ".hpp"
    local text = readText(path)
    local body = text:match("\nnamespace wxl::offsets::" .. record .. "::fields%s*\n{\n(.-)\n}")
    if not body then error("sdk: no namespace wxl::offsets::" .. record .. "::fields in " .. path, 0) end
    local fields, size = {}, nil
    for line in (body .. "\n"):gmatch("([^\n]*)\n") do
        local name, offset, rest = line:match("^%s*inline%s+constexpr%s+size_t%s+([%w_]+)%s*=%s*0x(%x+)%s*;(.*)$")
        if name == "kSize" then
            size = tonumber(offset, 16)
        elseif name then
            local comment = rest:match("^%s*//%s*(.-)%s*$")
            if comment and comment ~= "" and not comment:match("%f[%w]folded%f[%W]") then
                local ctype, count = comment:match("^(%w+)%[(%d+)%]$")
                ctype = ctype or comment
                local kind = KINDS[ctype]
                if not kind then
                    error("sdk: " .. record .. "::" .. name .. " has the type " .. comment ..
                          ", which a binding cannot fill", 0)
                end
                count = tonumber(count) or 1
                if count < 1 then error("sdk: " .. record .. "::" .. name .. " has no element", 0) end
                fields[#fields + 1] = { name = name, type = kind, ctype = comment, count = count,
                                        offset = tonumber(offset, 16) }
            end
        end
    end
    if not size then error("sdk: no kSize in " .. record .. "::fields (" .. path .. ")", 0) end
    return { name = record, size = size, fields = fields }
end

return M
