// SPDX-License-Identifier: GPL-3.0-or-later
// Appearance recipes: which geosets show, which textures are painted, which models are worn.

#pragma once

#include "api/AppearanceApi.h"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::appearance
{
    /// One appearance, built from either the character or the creature tables. Its lists use the
    /// published types, since the service hands them out as they are.
    struct Recipe
    {
        uint32_t modelFileDataId = 0;
        uint32_t skeletonFileDataId = 0; // 0 when the model has no separate skeleton
        uint32_t textureLayoutId = 0;    // the sheet layout `layers` address

        std::vector<uint16_t> geosets; // final submesh ids: group * 100 + value
        std::vector<uint16_t> governed; // every geoset a choice of the recipe's options names (shown only when in `geosets`)
        std::vector<WXL_TextureLayer> layers;
        std::vector<WXL_AttachedModel> attached;

        /// Empties the lists but keeps their storage for the next recipe.
        void Clear()
        {
            modelFileDataId = skeletonFileDataId = textureLayoutId = 0;
            geosets.clear();
            governed.clear();
            layers.clear();
            attached.clear();
        }
    };

    /// What a look names beside its recipe (WXL_LookExtras), its lists in the published types.
    struct Extras
    {
        uint32_t elements[WXL_ELEMENT_KINDS] = {};
        uint32_t missingRows = 0;
        std::vector<WXL_BoneSet> boneSets;
        std::vector<WXL_ItemGeoModify> itemGeoModifies;
        uint32_t condModelCreatureModelDataId = 0;
        uint32_t condModelFileDataId = 0;

        void Clear()
        {
            for (uint32_t& n : elements) n = 0;
            missingRows = condModelCreatureModelDataId = condModelFileDataId = 0;
            boneSets.clear();
            itemGeoModifies.clear();
        }
    };

    struct StoreStatus
    {
        bool loaded = false; // every table decoded
        bool failed = false;
        std::string error;
        uint32_t chrModels = 0, raceModels = 0, options = 0, choices = 0;
        uint32_t elements = 0, geosets = 0;
        uint32_t materials = 0, skinnedModels = 0, textureLayers = 0, textureLayouts = 0;
        uint32_t textureSections = 0;
        uint32_t displayInfos = 0, modelData = 0, creatureGeosets = 0;
        uint32_t reqs = 0, reqChoices = 0, conversions = 0, displayOptions = 0;
        uint32_t boneSets = 0, itemGeoModifies = 0, condModels = 0;
        uint32_t races = 0;
    };

    /// How the load went; the first call to any function here loads the tables.
    const StoreStatus& Status();

    /// A player character from race, sex (0 or 1) and ChrCustomizationChoice ids in any order. `out`
    /// is cleared first; false when the tables pair the race and sex with no model.
    bool BuildForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount,
                           Recipe& out);

    /// What the same character's choices name beside the recipe (WXL_AppearanceApi::ExtrasForCharacter). `out` is
    /// cleared first; false when the tables pair the race and sex with no model.
    bool ExtrasForCharacter(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount, Extras& out);

    /// A creature from its CreatureDisplayInfo id; false when the entry or its model is absent.
    bool BuildForCreature(uint32_t creatureDisplayInfoId, Recipe& out);

    /// The ChrModel a CreatureModelData id is drawn as (the model of ChrModel.DisplayID), with its race and sex; 0
    /// when none.
    uint32_t ChrModelForCreatureModel(uint32_t creatureModelDataId, uint32_t& outRace, uint32_t& outSex);

    /// One choice per option of a character's ChrModel (WXL_AppearanceApi::ResolveChoices).
    uint32_t ResolveChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                            const uint32_t* extraChoices, uint32_t extraCount, uint32_t* out, uint32_t capacity);

    /// The choices a creature display's extra row names (CreatureDisplayInfoOption by CreatureDisplayInfoExtraID), in
    /// row order, written to `out` (at most `capacity`); the count of its rows returned, 0 when it has none.
    uint32_t ExtraChoices(uint32_t creatureDisplayInfoExtraId, uint32_t* out, uint32_t capacity);

    /// One choice per option of a race and sex's ChrModel for an NPC whose extra row names its look
    /// (WXL_AppearanceApi::ResolveExtraChoices): 0 when the row names none.
    uint32_t ResolveExtraChoices(uint32_t creatureDisplayInfoExtraId, uint32_t chrRaceId, uint32_t sex, uint32_t classId,
                                 uint32_t* out, uint32_t capacity, uint32_t* outNamed);

    /// One choice per option from choices given for one character, each one's fate written back
    /// (WXL_AppearanceApi::ResolveGivenChoices); `out` may be null to judge the given choices alone.
    uint32_t ResolveGivenChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                 WXL_GivenChoice* given, uint32_t givenCount, uint32_t* out, uint32_t capacity);

    /// The values an appearance byte may take for a new player (WXL_AppearanceApi::LegacyValues); `out` may be
    /// null to count.
    uint32_t LegacyValues(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t byteIndex, uint8_t* out,
                          uint32_t capacity);

    /// Who may take a choice (WXL_AppearanceApi version 10, Rules.cpp): the rule a server holding the same tables
    /// applies to a player's list. Stateless; `out` and `look` may be null.
    uint32_t RuleForOption(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, WXL_RuleVerdict* out);
    uint32_t RuleForChoice(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, uint32_t choiceId,
                           const WXL_RuledChoice* look, uint32_t lookCount, WXL_RuleVerdict* out);
    uint32_t OfferedChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, const WXL_RuledChoice* look,
                            uint32_t lookCount, uint32_t* out, uint32_t capacity);
    uint32_t JudgeChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count);
    uint32_t FilterChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count);
    uint32_t CompleteChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes, WXL_RuledChoice* given,
                             uint32_t givenCount, WXL_RuledChoice* out, uint32_t capacity);

    /// The client's five appearance bytes nearest to a look (WXL_AppearanceApi::LegacyBytesForChoices); false when
    /// the race and sex have no ChrModel or the set holds no conversion.
    bool LegacyBytesForChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint32_t* choiceIds, uint32_t choiceCount,
                               WXL_LegacyLook& out);

    /// Every column of an option or of a choice row; false when the row is not in the set.
    bool OptionInfo(uint32_t chrCustomizationOptionId, WXL_ChrOptionInfo& out);
    bool ChoiceInfo(uint32_t chrCustomizationChoiceId, WXL_ChrChoiceInfo& out);

    /// The ChrModel of a race and sex, 0 when none.
    uint32_t ChrModelForRace(uint32_t chrRaceId, uint32_t sex);

    /// A ChrModel's customization options, ordered by OrderIndex then id.
    uint32_t OptionCount(uint32_t chrModelId);
    bool OptionAt(uint32_t chrModelId, uint32_t index, WXL_ChrOption& out);

    /// One option's choices, ordered by OrderIndex then id.
    uint32_t ChoiceCount(uint32_t chrCustomizationOptionId);
    bool ChoiceAt(uint32_t chrCustomizationOptionId, uint32_t index, WXL_ChrChoice& out);

    /// The UI name (Name_lang) of an option or a choice: "" when it has none, null when the id is unknown.
    const char* OptionName(uint32_t chrCustomizationOptionId);
    const char* ChoiceName(uint32_t chrCustomizationChoiceId);

    /// The texture layout of a ChrModel, 0 when none.
    uint32_t LayoutForModel(uint32_t chrModelId);

    /// The display a ChrModel is drawn with (ChrModel.DisplayID), 0 when none.
    uint32_t DisplayForChrModel(uint32_t chrModelId);

    /// The sheet size of a layout; false when the layout is absent or states no size.
    bool LayoutSize(uint32_t layoutId, uint32_t& outWidth, uint32_t& outHeight);

    /// The sections tiling a layout, in table order.
    uint32_t SectionCount(uint32_t layoutId);
    bool SectionAt(uint32_t layoutId, uint32_t index, WXL_TextureSection& out);
}
