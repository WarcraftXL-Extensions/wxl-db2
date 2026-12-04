-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemDisplayInfo: an item display's models, their materials, the geosets it shows and hides, its visual and particle
-- color. Not required.
return {
    table = "ItemDisplayInfo",
    layout = 0x9F3AB8A9, -- 12.1.7
    required = false,
    file = "DBFilesClient\\itemdisplayinfo.db2",
    fields = {
        { "GeosetGroupOverride", "geosetGroupOverride", "value" },
        { "ItemVisual", "itemVisual", "value" },
        { "ParticleColorID", "particleColorId", "value" },
        { "Flags", "flags", "value" },
        { "ModelResourcesID", "modelResourcesId", "value", 2 },
        { "ModelMaterialResourcesID", "modelMaterialResourcesId", "value", 2 },
        { "ModelType", "modelType", "value", 2 },
        { "GeosetGroup", "geosetGroup", "value", 6 },
        { "AttachmentGeosetGroup", "attachmentGeosetGroup", "value", 6 },
        { "HelmetGeosetVis", "helmetGeosetVis", "value", 2 },
    },
}
