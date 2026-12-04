-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureModelData: the retail table into the client's CreatureModelDataRec; its model by FileDataID.
return {
    table = "CreatureModelData",
    record = "CreatureModelDataRec",
    file = "DBFilesClient\\CreatureModelData.db2",
    -- CreateCreatureDisplayModel (0x00597E10) opens m_modelName as it stands.
    files = {
        FileDataID = { field = "m_modelName", extension = "m2" },
    },
    names = {
        GeoBox = { "m_geoBoxMinX", "m_geoBoxMinY", "m_geoBoxMinZ", "m_geoBoxMaxX", "m_geoBoxMaxY", "m_geoBoxMaxZ" },
        FootstepCameraEffectID = "m_footstepShakeSize",
        DeathThudCameraEffectID = "m_deathThudShakeSize",
    },
    untranslated = {
        BloodID = "a retail UnitBlood id, a table wxl-db2 does not add to",
        FootprintTextureID = "a retail FootprintTextures id, a table wxl-db2 does not add to",
        FoleyMaterialID = "a retail foley material id",
        FootstepCameraEffectID = "a retail CameraEffect id; the client reads a CameraShakes id",
        DeathThudCameraEffectID = "a retail CameraEffect id; the client reads a CameraShakes id",
        SoundID = "a retail CreatureSoundData id, a table wxl-db2 does not add to",
    },
}
