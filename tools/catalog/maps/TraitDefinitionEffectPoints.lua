-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitDefinitionEffectPoints: the curve that scales an effect of a definition's spell. Not required: the talent and
-- spell data built on it is empty without it.
return {
    table = "TraitDefinitionEffectPoints",
    layout = 0x7E18C372, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitdefinitioneffectpoints.db2",
    fields = {
        { "TraitDefinitionID", "traitDefinitionId", "value" },
        { "EffectIndex", "effectIndex", "value" },
        { "OperationType", "operationType", "value" },
        { "CurveID", "curveId", "value" },
    },
}
