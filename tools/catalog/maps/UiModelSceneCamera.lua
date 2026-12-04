-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiModelSceneCamera: a camera of a model scene, by its scene (the Lua row proxy, C_ModelInfo). Not required.
return {
    table = "UiModelSceneCamera",
    layout = 0x413EC033, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uimodelscenecamera.db2",
    fields = {
        { "ScriptTag", "scriptTag", "string" },
        { "Target", "target", "float", 3 },
        { "ZoomedTargetOffset", "zoomedTargetOffset", "float", 3 },
        { "Flags", "flags", "value" },
        { "CameraType", "cameraType", "value" },
        { "Yaw", "yaw", "float" },
        { "Pitch", "pitch", "float" },
        { "Roll", "roll", "float" },
        { "ZoomedYawOffset", "zoomedYawOffset", "float" },
        { "ZoomedPitchOffset", "zoomedPitchOffset", "float" },
        { "ZoomedRollOffset", "zoomedRollOffset", "float" },
        { "ZoomDistance", "zoomDistance", "float" },
        { "MinZoomDistance", "minZoomDistance", "float" },
        { "MaxZoomDistance", "maxZoomDistance", "float" },
    },
    parent = { column = "UiModelSceneID", table = "UiModelScene", name = "uiModelSceneId" },
}
