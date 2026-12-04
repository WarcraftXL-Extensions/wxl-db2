-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationElement: what a choice changes: geosets, skinned models, materials, bone sets, conditional
-- models, item geoset changes (schemas/appearance/Recipes.cpp).
return {
    table = "ChrCustomizationElement",
    layout = 0x6483C37E, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationelement.db2",
    fields = {
        { "ChrCustomizationChoiceID", "chrCustomizationChoiceId", "value" },
        { "RelatedChrCustomizationChoiceID", "relatedChrCustomizationChoiceId", "value" },
        { "ChrCustomizationGeosetID", "chrCustomizationGeosetId", "value" },
        { "ChrCustomizationSkinnedModelID", "chrCustomizationSkinnedModelId", "value" },
        { "ChrCustomizationMaterialID", "chrCustomizationMaterialId", "value" },
        { "ChrCustomizationBoneSetID", "chrCustomizationBoneSetId", "value" },
        { "ChrCustomizationCondModelID", "chrCustomizationCondModelId", "value" },
        { "ChrCustItemGeoModifyID", "chrCustItemGeoModifyId", "value" },
    },
}
