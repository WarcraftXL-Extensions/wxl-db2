-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrModelTextureLayer: the texture layers of a sheet layout, by the file's relationship block
-- (schemas/appearance/Recipes.cpp).
return {
    table = "ChrModelTextureLayer",
    layout = 0xD0583FB4, -- 12.1.7
    file = "DBFilesClient\\chrmodeltexturelayer.db2",
    fields = {
        { "TextureType", "textureType", "value" },
        { "Layer", "layer", "value" },
        { "BlendMode", "blendMode", "value" },
        { "TextureSectionTypeBitMask", "textureSectionTypeBitMask", "value" },
        { "ChrModelTextureTargetID", "chrModelTextureTargetId", "value", 2 },
    },
    parent = {
        column = "CharComponentTextureLayoutsID",
        table = "CharComponentTextureLayouts",
        name = "charComponentTextureLayoutsId",
    },
}
