// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.appearance: recipes and customization options for other extensions.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/AppearanceApi.h"
#include "schemas/appearance/AppearanceStore.hpp"

#include "api/Services.hpp"

#include <cstring>

using namespace wxl;

namespace wxl_db2
{
    namespace
    {
        // The arrays a published recipe points at; they live until the thread's next build.
        thread_local appearance::Recipe t_recipe;

        int PublishRecipe(const appearance::Recipe& recipe, WXL_Recipe* out)
        {
            out->modelFileDataId = recipe.modelFileDataId;
            out->skeletonFileDataId = recipe.skeletonFileDataId;
            out->textureLayoutId = recipe.textureLayoutId;
            out->geosets = recipe.geosets.data();
            out->geosetCount = static_cast<uint32_t>(recipe.geosets.size());
            out->layers = recipe.layers.data();
            out->layerCount = static_cast<uint32_t>(recipe.layers.size());
            out->attached = recipe.attached.data();
            out->attachedCount = static_cast<uint32_t>(recipe.attached.size());
            out->governedGeosets = recipe.governed.data();
            out->governedCount = static_cast<uint32_t>(recipe.governed.size());
            return 1;
        }

        int __cdecl BuildForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds,
                                      uint32_t choiceCount, WXL_Recipe* out)
        {
            if (!out || !appearance::BuildForCharacter(chrRaceId, sex, choiceIds, choiceCount, t_recipe)) return 0;
            return PublishRecipe(t_recipe, out);
        }

        int __cdecl BuildForCreature(uint32_t creatureDisplayInfoId, WXL_Recipe* out)
        {
            if (!out || !appearance::BuildForCreature(creatureDisplayInfoId, t_recipe)) return 0;
            return PublishRecipe(t_recipe, out);
        }

        uint32_t __cdecl ChrModelForRace(uint32_t chrRaceId, uint32_t sex) { return appearance::ChrModelForRace(chrRaceId, sex); }
        uint32_t __cdecl OptionCount(uint32_t chrModelId) { return appearance::OptionCount(chrModelId); }

        int __cdecl OptionAt(uint32_t chrModelId, uint32_t index, WXL_ChrOption* out)
        {
            return out && appearance::OptionAt(chrModelId, index, *out) ? 1 : 0;
        }

        uint32_t __cdecl ChoiceCount(uint32_t optionId) { return appearance::ChoiceCount(optionId); }

        int __cdecl ChoiceAt(uint32_t optionId, uint32_t index, WXL_ChrChoice* out)
        {
            return out && appearance::ChoiceAt(optionId, index, *out) ? 1 : 0;
        }

        uint32_t __cdecl LayoutForModel(uint32_t chrModelId) { return appearance::LayoutForModel(chrModelId); }
        uint32_t __cdecl DisplayForChrModel(uint32_t chrModelId) { return appearance::DisplayForChrModel(chrModelId); }

        int __cdecl LayoutSize(uint32_t layoutId, uint32_t* outWidth, uint32_t* outHeight)
        {
            uint32_t width = 0, height = 0;
            if (!appearance::LayoutSize(layoutId, width, height)) return 0;
            if (outWidth) *outWidth = width;
            if (outHeight) *outHeight = height;
            return 1;
        }

        uint32_t __cdecl SectionCount(uint32_t layoutId) { return appearance::SectionCount(layoutId); }

        int __cdecl SectionAt(uint32_t layoutId, uint32_t index, WXL_TextureSection* out)
        {
            return out && appearance::SectionAt(layoutId, index, *out) ? 1 : 0;
        }

        const char* __cdecl OptionName(uint32_t optionId) { return appearance::OptionName(optionId); }
        const char* __cdecl ChoiceName(uint32_t choiceId) { return appearance::ChoiceName(choiceId); }

        uint32_t __cdecl ChrModelForCreatureModel(uint32_t creatureModelDataId, uint32_t* outRace, uint32_t* outSex)
        {
            uint32_t race = 0, sex = 0;
            const uint32_t model = appearance::ChrModelForCreatureModel(creatureModelDataId, race, sex);
            if (outRace) *outRace = race;
            if (outSex) *outSex = sex;
            return model;
        }

        uint32_t __cdecl ResolveChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                        const uint32_t* extra, uint32_t extraCount, uint32_t* out, uint32_t capacity)
        {
            return out ? appearance::ResolveChoices(chrRaceId, sex, classId, legacyBytes, extra, extraCount, out, capacity) : 0;
        }

        uint32_t __cdecl ResolveExtraChoices(uint32_t extraId, uint32_t chrRaceId, uint32_t sex, uint32_t classId,
                                             uint32_t* out, uint32_t capacity, uint32_t* outNamed)
        {
            if (outNamed) *outNamed = 0;
            return out ? appearance::ResolveExtraChoices(extraId, chrRaceId, sex, classId, out, capacity, outNamed) : 0;
        }

        // The arrays published extras point at; they live until the thread's next ExtrasForCharacter.
        thread_local appearance::Extras t_extras;

        int __cdecl ExtrasForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount,
                                       WXL_LookExtras* out, uint32_t outSize)
        {
            if (!out || !outSize || !appearance::ExtrasForCharacter(chrRaceId, sex, choiceIds, choiceCount, t_extras)) return 0;
            WXL_LookExtras filled{};
            for (uint32_t kind = 0; kind < WXL_ELEMENT_KINDS; ++kind) filled.elements[kind] = t_extras.elements[kind];
            filled.missingRows = t_extras.missingRows;
            filled.boneSets = t_extras.boneSets.data();
            filled.boneSetCount = static_cast<uint32_t>(t_extras.boneSets.size());
            filled.itemGeoModifies = t_extras.itemGeoModifies.data();
            filled.itemGeoModifyCount = static_cast<uint32_t>(t_extras.itemGeoModifies.size());
            filled.condModelCreatureModelDataId = t_extras.condModelCreatureModelDataId;
            filled.condModelFileDataId = t_extras.condModelFileDataId;
            // No more than the caller's own struct holds (a caller built against a shorter one).
            std::memcpy(out, &filled, outSize < sizeof(filled) ? outSize : sizeof(filled));
            return 1;
        }

        uint32_t __cdecl LegacyValues(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t byteIndex, uint8_t* out,
                                      uint32_t capacity)
        {
            return appearance::LegacyValues(chrRaceId, sex, classId, byteIndex, out, out ? capacity : 0);
        }

        uint32_t __cdecl ResolveGivenChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                             WXL_GivenChoice* given, uint32_t givenCount, uint32_t* out, uint32_t capacity)
        {
            return appearance::ResolveGivenChoices(chrRaceId, sex, classId, legacyBytes, given, given ? givenCount : 0, out,
                                                   out ? capacity : 0);
        }

        uint32_t __cdecl RuleForOption(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, WXL_RuleVerdict* out)
        {
            return appearance::RuleForOption(chrRaceId, sex, classId, optionId, out);
        }

        uint32_t __cdecl RuleForChoice(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, uint32_t choiceId,
                                       const WXL_RuledChoice* look, uint32_t lookCount, WXL_RuleVerdict* out)
        {
            return appearance::RuleForChoice(chrRaceId, sex, classId, optionId, choiceId, look, look ? lookCount : 0, out);
        }

        uint32_t __cdecl OfferedChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId,
                                        const WXL_RuledChoice* look, uint32_t lookCount, uint32_t* out, uint32_t capacity)
        {
            return appearance::OfferedChoices(chrRaceId, sex, classId, optionId, look, look ? lookCount : 0, out, out ? capacity : 0);
        }

        uint32_t __cdecl JudgeChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count)
        {
            return appearance::JudgeChoices(chrRaceId, sex, classId, list, list ? count : 0);
        }

        uint32_t __cdecl FilterChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count)
        {
            return appearance::FilterChoices(chrRaceId, sex, classId, list, list ? count : 0);
        }

        uint32_t __cdecl CompleteChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                         WXL_RuledChoice* given, uint32_t givenCount, WXL_RuledChoice* out, uint32_t capacity)
        {
            return appearance::CompleteChoices(chrRaceId, sex, classId, legacyBytes, given, given ? givenCount : 0, out,
                                               out ? capacity : 0);
        }

        /// No more than the caller's own struct holds (a caller built against a shorter one).
        template <typename T>
        int PublishSized(const T& filled, T* out, uint32_t outSize)
        {
            std::memcpy(out, &filled, outSize < sizeof(T) ? outSize : sizeof(T));
            return 1;
        }

        int __cdecl LegacyBytesForChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint32_t* choiceIds,
                                          uint32_t choiceCount, WXL_LegacyLook* out, uint32_t outSize)
        {
            WXL_LegacyLook filled{};
            if (!out || !outSize ||
                !appearance::LegacyBytesForChoices(chrRaceId, sex, classId, choiceIds, choiceIds ? choiceCount : 0, filled))
                return 0;
            return PublishSized(filled, out, outSize);
        }

        int __cdecl OptionInfo(uint32_t optionId, WXL_ChrOptionInfo* out, uint32_t outSize)
        {
            WXL_ChrOptionInfo filled{};
            return out && outSize && appearance::OptionInfo(optionId, filled) ? PublishSized(filled, out, outSize) : 0;
        }

        int __cdecl ChoiceInfo(uint32_t choiceId, WXL_ChrChoiceInfo* out, uint32_t outSize)
        {
            WXL_ChrChoiceInfo filled{};
            return out && outSize && appearance::ChoiceInfo(choiceId, filled) ? PublishSized(filled, out, outSize) : 0;
        }

        const WXL_AppearanceApi g_api = {
            sizeof(WXL_AppearanceApi), WXL_APPEARANCE_API_VERSION,
            WXL_DB2_ENTRY(BuildForCharacter), WXL_DB2_ENTRY(BuildForCreature), WXL_DB2_ENTRY(ChrModelForRace),
            WXL_DB2_ENTRY(OptionCount), WXL_DB2_ENTRY(OptionAt), WXL_DB2_ENTRY(ChoiceCount), WXL_DB2_ENTRY(ChoiceAt),
            WXL_DB2_ENTRY(LayoutForModel), WXL_DB2_ENTRY(LayoutSize), WXL_DB2_ENTRY(SectionCount),
            WXL_DB2_ENTRY(SectionAt), WXL_DB2_ENTRY(OptionName), WXL_DB2_ENTRY(ChoiceName),
            WXL_DB2_ENTRY(ChrModelForCreatureModel), WXL_DB2_ENTRY(ResolveChoices), WXL_DB2_ENTRY(ResolveExtraChoices),
            WXL_DB2_ENTRY(DisplayForChrModel), WXL_DB2_ENTRY(ExtrasForCharacter), WXL_DB2_ENTRY(LegacyValues),
            WXL_DB2_ENTRY(ResolveGivenChoices), WXL_DB2_ENTRY(RuleForOption), WXL_DB2_ENTRY(RuleForChoice),
            WXL_DB2_ENTRY(OfferedChoices), WXL_DB2_ENTRY(JudgeChoices), WXL_DB2_ENTRY(FilterChoices),
            WXL_DB2_ENTRY(CompleteChoices), WXL_DB2_ENTRY(LegacyBytesForChoices), WXL_DB2_ENTRY(OptionInfo),
            WXL_DB2_ENTRY(ChoiceInfo),
        };
    }

    void PublishAppearance() { Publish<WXL_AppearanceApi>(&g_api); }
}
