-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureDisplayInfoExtra: the retail table into the client's CreatureDisplayInfoExtraRec. The customization
-- choices (CreatureDisplayInfoOption) and the worn items (NPCModelItemSlotDisplayInfo) of retail are other tables:
-- skin, face, hair and items keep the record constructor's value.
return {
    table = "CreatureDisplayInfoExtra",
    record = "CreatureDisplayInfoExtraRec",
    file = "DBFilesClient\\CreatureDisplayInfoExtra.db2",
    -- CGUnit_C::BuildComponentObject (0x0071D010) opens "Textures\BakedNpcTextures\" .. m_bakeName. Both columns are
    -- MaterialResourcesIDs (TextureFileData); the HD one, when set, replaces the other.
    files = {
        BakeMaterialResourcesID = { field = "m_bakeName", extension = "blp", folder = "Textures\\BakedNpcTextures\\",
                                    material = true },
        HDBakeMaterialResourcesID = { field = "m_bakeName", extension = "blp", folder = "Textures\\BakedNpcTextures\\",
                                      material = true, overrides = true },
    },
    untranslated = {
        Flags = "retail CreatureDisplayInfoExtra flags, whose bits the client reads otherwise",
    },
}
