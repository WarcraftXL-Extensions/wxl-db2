-- SPDX-License-Identifier: GPL-3.0-or-later
-- SoundEmitters: the retail sound emitters placed on a map's chunks, grouped by map (the file's relationship block).
-- Required: the emitters have no other source.
return {
    table = "SoundEmitters",
    layout = 0xECA3CBB9, -- 12.1.7
    file = "soundemitters.db2",
    fields = {
        { "Position", "position", "float", 3 },
        { "Direction", "direction", "float", 3 },
        { "SoundEntriesID", "soundEntriesId", "value" },
        { "WorldStateExpressionID", "worldStateExpressionId", "value" },
        { "EmitterType", "emitterType", "value" },
        { "PhaseID", "phaseId", "value" },
        { "PhaseGroupID", "phaseGroupId", "value" },
        { "PhaseUseFlags", "phaseUseFlags", "value" },
        { "Flags", "flags", "value" },
    },
    parent = { column = "MapID", table = "Map", name = "mapId" },
}
