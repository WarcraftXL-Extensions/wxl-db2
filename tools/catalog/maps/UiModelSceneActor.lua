-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiModelSceneActor: an actor of a model scene, by its scene (the Lua row proxy, C_ModelInfo). Not required.
return {
    table = "UiModelSceneActor",
    layout = 0xB777EC3A, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uimodelsceneactor.db2",
    fields = {
        { "ScriptTag", "scriptTag", "string" },
        { "Position", "position", "float", 3 },
        { "Flags", "flags", "value" },
        { "UiModelSceneActorDisplayID", "uiModelSceneActorDisplayId", "value" },
        { "OrientationYaw", "orientationYaw", "float" },
        { "OrientationPitch", "orientationPitch", "float" },
        { "OrientationRoll", "orientationRoll", "float" },
        { "NormalizedScale", "normalizedScale", "float" },
        -- A column the definitions do not name (the 11th physical field).
        { "Field_1_60_1_70009_010", "field010", "float" },
    },
    parent = { column = "UiModelSceneID", table = "UiModelScene", name = "uiModelSceneId" },
}
