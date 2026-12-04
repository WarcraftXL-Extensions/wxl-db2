-- SPDX-License-Identifier: GPL-3.0-or-later
-- GameObjectDisplayInfo: the retail table into the client's GameObjectDisplayInfoRec; its model by FileDataID. The
-- retail sounds are another table (GameObjectDisplayInfoXSoundKit): m_sound keeps the record constructor's value.
return {
    table = "GameObjectDisplayInfo",
    record = "GameObjectDisplayInfoRec",
    file = "DBFilesClient\\GameObjectDisplayInfo.db2",
    names = { GeoBox = { "m_geoBoxMin", "m_geoBoxMax" } },
    files = {
        FileDataID = { field = "m_modelName", extension = "m2" },
    },
    untranslated = {
        ObjectEffectPackageID = "a retail ObjectEffectPackage id, a table wxl-db2 does not add to",
    },
}
