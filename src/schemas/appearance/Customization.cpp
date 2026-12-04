// SPDX-License-Identifier: GPL-3.0-or-later
// What a model can be customized into, and the texture sheet its layers are painted on.

#include "AppearanceTables.hpp"

namespace wxl_db2::appearance
{
    namespace
    {
        uint32_t CountOf(const RowIndex& index, uint32_t key)
        {
            const RowList* rows = RowsOf(index, key);
            return rows ? static_cast<uint32_t>(rows->size()) : 0;
        }

        const wdc5::Row* RowAt(const RowIndex& index, uint32_t key, uint32_t position)
        {
            const RowList* rows = RowsOf(index, key);
            return rows && position < rows->size() ? (*rows)[position] : nullptr;
        }
    }

    uint32_t ChrModelForRace(uint32_t chrRaceId, uint32_t sex)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return 0;
        const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
        return pair != t->modelByRaceSex.end() ? pair->second : 0;
    }

    uint32_t OptionCount(uint32_t chrModelId)
    {
        const AppearanceTables* t = LoadedTables();
        return t ? CountOf(t->optionsByModel, chrModelId) : 0;
    }

    bool OptionAt(uint32_t chrModelId, uint32_t index, WXL_ChrOption& out)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? RowAt(t->optionsByModel, chrModelId, index) : nullptr;
        if (!row) return false;
        out.id = row->id;
        out.optionType = t->option->Value(*row, "OptionType");
        out.orderIndex = t->option->Value(*row, "OrderIndex");
        out.flags = t->option->Value(*row, "Flags");
        return true;
    }

    uint32_t ChoiceCount(uint32_t chrCustomizationOptionId)
    {
        const AppearanceTables* t = LoadedTables();
        return t ? CountOf(t->choicesByOption, chrCustomizationOptionId) : 0;
    }

    bool ChoiceAt(uint32_t chrCustomizationOptionId, uint32_t index, WXL_ChrChoice& out)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? RowAt(t->choicesByOption, chrCustomizationOptionId, index) : nullptr;
        if (!row) return false;
        out.id = row->id;
        out.orderIndex = t->choice->Value(*row, "OrderIndex");
        out.uiOrderIndex = t->choice->Value(*row, "UiOrderIndex");
        out.flags = t->choice->Value(*row, "Flags");
        out.swatchColor = t->choice->Value(*row, "SwatchColor");
        return true;
    }

    bool OptionInfo(uint32_t chrCustomizationOptionId, WXL_ChrOptionInfo& out)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? t->option->Find(chrCustomizationOptionId) : nullptr;
        if (!row) return false;
        const Table& o = *t->option;
        out.id = row->id;
        out.chrModelId = o.Value(*row, "ChrModelID");
        out.categoryId = o.Value(*row, "ChrCustomizationCategoryID");
        out.optionType = o.Value(*row, "OptionType");
        out.orderIndex = o.Value(*row, "OrderIndex");
        out.flags = o.Value(*row, "Flags");
        out.requirementId = o.Value(*row, "Requirement");
        out.secondaryId = o.Value(*row, "SecondaryID");
        out.secondaryOrderIndex = o.Value(*row, "SecondaryOrderIndex");
        out.chrCustomizationId = o.Value(*row, "ChrCustomizationID");
        out.addedInPatch = o.Value(*row, "AddedInPatch");
        out.barberShopCostModifier = o.Value(*row, "BarberShopCostModifier");
        return true;
    }

    bool ChoiceInfo(uint32_t chrCustomizationChoiceId, WXL_ChrChoiceInfo& out)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? t->choice->Find(chrCustomizationChoiceId) : nullptr;
        if (!row) return false;
        const Table& c = *t->choice;
        out.id = row->id;
        out.optionId = c.Value(*row, "ChrCustomizationOptionID");
        out.requirementId = c.Value(*row, "ChrCustomizationReqID");
        out.visRequirementId = c.Value(*row, "ChrCustomizationVisReqID");
        out.orderIndex = c.Value(*row, "OrderIndex");
        out.uiOrderIndex = c.Value(*row, "UiOrderIndex");
        out.flags = c.Value(*row, "Flags");
        out.addedInPatch = c.Value(*row, "AddedInPatch");
        out.soundKitId = c.Value(*row, "SoundKitID");
        out.swatchColor[0] = c.Value(*row, "SwatchColor", 0);
        out.swatchColor[1] = c.Value(*row, "SwatchColor", 1);
        return true;
    }

    const char* OptionName(uint32_t chrCustomizationOptionId)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? t->option->Find(chrCustomizationOptionId) : nullptr;
        return row ? t->option->String(*row, "Name_lang") : nullptr;
    }

    const char* ChoiceName(uint32_t chrCustomizationChoiceId)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? t->choice->Find(chrCustomizationChoiceId) : nullptr;
        return row ? t->choice->String(*row, "Name_lang") : nullptr;
    }

    uint32_t LayoutForModel(uint32_t chrModelId)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* model = t ? t->chrModel->Find(chrModelId) : nullptr;
        return model ? t->chrModel->Value(*model, "CharComponentTextureLayoutID") : 0;
    }

    uint32_t DisplayForChrModel(uint32_t chrModelId)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* model = t ? t->chrModel->Find(chrModelId) : nullptr;
        return model ? t->chrModel->Value(*model, "DisplayID") : 0;
    }

    bool LayoutSize(uint32_t layoutId, uint32_t& outWidth, uint32_t& outHeight)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* layout = t ? t->textureLayout->Find(layoutId) : nullptr;
        if (!layout) return false;
        outWidth = t->textureLayout->Value(*layout, "Width");
        outHeight = t->textureLayout->Value(*layout, "Height");
        return outWidth != 0 && outHeight != 0;
    }

    uint32_t SectionCount(uint32_t layoutId)
    {
        const AppearanceTables* t = LoadedTables();
        return t ? CountOf(t->sectionsByLayout, layoutId) : 0;
    }

    bool SectionAt(uint32_t layoutId, uint32_t index, WXL_TextureSection& out)
    {
        const AppearanceTables* t = LoadedTables();
        const wdc5::Row* row = t ? RowAt(t->sectionsByLayout, layoutId, index) : nullptr;
        if (!row) return false;
        const Table& sections = *t->textureSection;
        out.sectionType = sections.Value(*row, "SectionType");
        out.x = sections.Value(*row, "X");
        out.y = sections.Value(*row, "Y");
        out.width = sections.Value(*row, "Width");
        out.height = sections.Value(*row, "Height");
        out.overlapMask = sections.Value(*row, "OverlapSectionMask");
        return true;
    }
}
