-- SPDX-License-Identifier: GPL-3.0-or-later
-- BoneWindModifiers: how much the wind moves a model's bones, per axis, and its phase. Not required.
return {
    table = "BoneWindModifiers",
    layout = 0x2CD1770E, -- 12.1.7
    required = false,
    file = "DBFilesClient\\bonewindmodifiers.db2",
    fields = {
        { "Multiplier", "multiplier", "float", 3 },
        { "PhaseMultiplier", "phaseMultiplier", "float" },
    },
}
