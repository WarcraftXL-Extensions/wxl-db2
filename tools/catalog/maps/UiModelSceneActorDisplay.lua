-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiModelSceneActorDisplay: the animation and look of a scene actor (the Lua row proxy, C_ModelInfo). Not required.
return {
    table = "UiModelSceneActorDisplay",
    layout = 0x7BD2B582, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uimodelsceneactordisplay.db2",
    fields = {
        { "AnimationID", "animationId", "value" },
        { "SequenceVariation", "sequenceVariation", "value" },
        { "AnimKitID", "animKitId", "value" },
        { "SpellVisualKitID", "spellVisualKitId", "value" },
        { "Alpha", "alpha", "float" },
        { "Scale", "scale", "float" },
        { "AnimSpeed", "animSpeed", "float" },
    },
}
