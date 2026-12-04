-- SPDX-License-Identifier: GPL-3.0-or-later
-- SoundEmitterPillPoints: the points of a line emitter, grouped by emitter. Not required: without it a line plays as
-- its first point. Field_11_0_0_54210_002 holds the point's order along its emitter (0, 1, ...); the .dbd names it
-- by build only, so its exposed name is that name without underscores.
return {
    table = "SoundEmitterPillPoints",
    layout = 0xC7C71E97, -- 12.1.7
    required = false,
    file = "soundemitterpillpoints.db2",
    fields = {
        { "Position", "position", "float", 3 },
        { "Field_11_0_0_54210_002", "pointIndex", "value" },
    },
    parent = { column = "SoundEmittersID", table = "SoundEmitters", name = "soundEmittersId" },
}
