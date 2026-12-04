-- SPDX-License-Identifier: GPL-3.0-or-later
-- TransformMatrix: a positioner state's transform (the character creation scene).
return {
    table = "TransformMatrix",
    layout = 0x45999148, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\transformmatrix.db2",
    fields = {
        { "Pos", "pos", "float", 3 },
        { "Yaw", "yaw", "float" },
        { "Pitch", "pitch", "float" },
        { "Roll", "roll", "float" },
        { "Scale", "scale", "float" },
    },
}
