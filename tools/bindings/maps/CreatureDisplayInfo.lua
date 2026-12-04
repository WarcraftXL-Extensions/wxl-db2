-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureDisplayInfo: the retail table into the client's CreatureDisplayInfoRec.
return {
    table = "CreatureDisplayInfo",
    record = "CreatureDisplayInfoRec",
    file = "DBFilesClient\\CreatureDisplayInfo.db2",
    names = { NPCSoundID = "m_npcsoundID" },
    -- CCharacterComponent::ReplaceMonsterSkin (0x004F20C0) puts the model's folder in front of each name: a skin is
    -- written as its file's base name, without the extension, as the client's own rows hold them. The retail fourth
    -- skin has no field.
    files = {
        TextureVariationFileDataID = { field = "m_textureVariation", extension = "blp", baseName = true },
        PortraitTextureFileDataID = { field = "m_portraitTextureName", extension = "blp", baseName = true },
    },
    -- Retail ids into tables the client keys otherwise (no native rows for them yet).
    untranslated = {
        SoundID = "a retail CreatureSoundData id, a table wxl-db2 does not add to",
        NPCSoundID = "a retail NPCSounds id, a table wxl-db2 does not add to",
        BloodID = "a retail UnitBlood id, a table wxl-db2 does not add to",
        ParticleColorID = "a retail ParticleColor id, a table wxl-db2 does not add to",
        ObjectEffectPackageID = "a retail ObjectEffectPackage id, a table wxl-db2 does not add to",
    },
}
