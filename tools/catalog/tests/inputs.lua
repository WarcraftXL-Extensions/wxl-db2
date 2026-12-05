-- SPDX-License-Identifier: GPL-3.0-or-later
-- What the catalogue generator reads: gen.lua's command line (--sdk required, --check on both folders) and the map
-- files, which run without access to anything and must be text. `luajit tools/catalog/tests/inputs.lua`; exit 0 when
-- every case passes, 1 otherwise. Writes only a temporary file (os.tmpname).

package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local harness = require("harness")
local catalog, check = harness.catalog, harness.check
local here, dbdDir, expected, roots = harness.here, harness.dbdDir, harness.expected, harness.roots

-- gen.lua: --sdk names the SDK's include folder and is required; --check reads both folders and writes nothing.
do
    local null = package.config:sub(1, 1) == "\\" and "NUL" or "/dev/null"
    local function run(extra)
        local cmd = string.format(
            '"%s" "%s/../gen.lua" --dbd "%s" --root "%s" --list "%s/tables.lua" --maps "%s/maps" %s >%s 2>&1',
            arg[-1] or "luajit",
            here,
            dbdDir,
            expected,
            here,
            here,
            extra,
            null
        )
        -- cmd.exe drops the first and the last quote of a command that holds several: one more pair keeps them.
        if package.config:sub(1, 1) == "\\" then
            cmd = '"' .. cmd .. '"'
        end
        local status, _, code = os.execute(cmd)
        if type(status) == "number" then
            return status >= 256 and status / 256 or status
        end
        return code
    end
    check("gen.lua --check on both folders", run('--sdk "' .. roots.sdk .. '" --check') == 0)
    check("gen.lua --check on an SDK folder without them", run('--sdk "' .. expected .. '/src" --check') == 1)
    check("gen.lua without --sdk", run("--check") == 2)
end

-- A map file runs without access to anything and must be text.
do
    local path = os.tmpname()
    local function try(text)
        local f = assert(io.open(path, "wb"))
        f:write(text)
        f:close()
        local ok, err = pcall(catalog.LoadFile, path)
        return ok, tostring(err)
    end
    local ok, err = try("return { x = os.getenv('HOME') }")
    check("map has no os", not ok and err:find("os", 1, true) ~= nil, err)
    ok, err = try(string.dump(function()
        return {}
    end))
    check("map is not bytecode", not ok and err:find("bytecode", 1, true) ~= nil, err)
    ok, err = try("return 5")
    check("map returns a table", not ok and err:find("does not return a table", 1, true) ~= nil, err)
    os.remove(path)
end

harness.finish("catalog inputs")
