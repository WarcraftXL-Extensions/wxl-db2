-- SPDX-License-Identifier: GPL-3.0-or-later
-- CharComponentTextureSections: the sections tiling a sheet layout (schemas/appearance/Customization.cpp).
return {
    table = "CharComponentTextureSections",
    layout = 0x2173BA71, -- 12.1.7
    file = "DBFilesClient\\charcomponenttexturesections.db2",
    fields = {
        { "SectionType", "sectionType", "value" },
        { "X", "x", "value" },
        { "Y", "y", "value" },
        { "Width", "width", "value" },
        { "Height", "height", "value" },
        { "OverlapSectionMask", "overlapSectionMask", "value" },
    },
    parent = {
        column = "CharComponentTextureLayoutID",
        table = "CharComponentTextureLayouts",
        name = "charComponentTextureLayoutId",
    },
}
