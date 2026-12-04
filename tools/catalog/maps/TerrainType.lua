-- SPDX-License-Identifier: GPL-3.0-or-later
-- TerrainType: a ground type's footstep sprays (SpellVisualEffectName ids) and flags. Not required: without it a
-- footstep in a liquid makes the client's own sprays. Separate from the client table's binding
-- (src/tables/gen/TerrainTypeBinding.gen.hpp).
return {
    table = "TerrainType",
    layout = 0x7A6E1ECD, -- 12.1.7
    required = false,
    file = "terraintype.db2",
    fields = {
        { "FootstepSprayRun", "footstepSprayRun", "value" },
        { "FootstepSprayWalk", "footstepSprayWalk", "value" },
        { "Flags", "flags", "value" },
    },
}
