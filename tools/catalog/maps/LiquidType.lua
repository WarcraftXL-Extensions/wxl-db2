-- SPDX-License-Identifier: GPL-3.0-or-later
-- LiquidType: a liquid type's textures, colours and numbers as the retail water reads them (all 38 floats). Not
-- required: without it the water keeps the client's rows. Separate from the client table's binding
-- (src/tables/gen/LiquidTypeBinding.gen.hpp). Float is exposed as floats (float is a keyword).
return {
    table = "LiquidType",
    layout = 0xD1ECEEC9, -- 12.1.7
    required = false,
    file = "liquidtype.db2",
    fields = {
        { "Texture", "texture", "string", 6 },
        { "Color", "color", "value", 3 },
        { "Float", "floats", "float", 38 },
        { "Coefficient", "coefficient", "float", 4 },
    },
}
