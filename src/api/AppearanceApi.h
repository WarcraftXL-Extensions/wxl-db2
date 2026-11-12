// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.appearance" service: model appearance recipes from the character and creature tables.

#ifndef WXL_APPEARANCE_API_H
#define WXL_APPEARANCE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_APPEARANCE_API_VERSION 9

/// One texture for a texture slot the model leaves to the runtime.
typedef struct WXL_TextureLayer
{
    uint32_t textureType; ///< the model's texture-slot number
    uint32_t layer;       ///< paint order within the slot, lowest first
    uint32_t blendMode;
    uint32_t sectionMask; ///< the regions of the slot's layout it covers
    uint32_t materialResourceId; ///< resolve with wxl.fdid ResolveMaterialTexture
} WXL_TextureLayer;

/// A model skinned to the same skeleton and drawn with the main one (hair, horns, tusks).
typedef struct WXL_AttachedModel
{
    uint32_t fileDataId;
    uint32_t geoset; ///< the geoset it counts as for visibility
} WXL_AttachedModel;

/// Everything needed to draw one appearance. The arrays belong to the service and stay valid until
/// the calling thread's next Build call: copy them to keep them longer.
typedef struct WXL_Recipe
{
    uint32_t modelFileDataId;
    uint32_t skeletonFileDataId; ///< 0 when the model has no separate skeleton
    uint32_t textureLayoutId;    ///< the sheet layout the layers address

    const uint16_t* geosets; ///< final submesh ids: group * 100 + value
    uint32_t        geosetCount;

    const WXL_TextureLayer* layers;
    uint32_t                layerCount;

    const WXL_AttachedModel* attached;
    uint32_t                 attachedCount;

    /// Version 3: every geoset a choice of the recipe's options names, shown or not (sorted). A geoset listed
    /// here and not in `geosets` is one the recipe hides; one in neither is left to the caller.
    const uint16_t* governedGeosets;
    uint32_t        governedCount;
} WXL_Recipe;

/// A look's bone set (ChrCustomizationBoneSet): a file of bone matrices (.bone: bone ids and a matrix each, the
/// pose of one variation of the model's sequence 808) and the model those bones are the bones of.
typedef struct WXL_BoneSet
{
    uint32_t boneFileDataId;
    uint32_t modelFileDataId;
    uint32_t choiceId; ///< the ChrCustomizationChoice naming it
} WXL_BoneSet;

/// A change a look makes to its items' geosets (ChrCustItemGeoModify): in the geoset group `geosetType`, an item's
/// geoset value `original` is shown as `replacement`.
typedef struct WXL_ItemGeoModify
{
    uint32_t geosetType;
    uint32_t original;
    uint32_t replacement;
} WXL_ItemGeoModify;

/// The targets of a ChrCustomizationElement, in the order of WXL_LookExtras::elements.
enum
{
    WXL_ELEMENT_GEOSET,
    WXL_ELEMENT_SKINNED_MODEL,
    WXL_ELEMENT_MATERIAL,
    WXL_ELEMENT_BONE_SET,
    WXL_ELEMENT_COND_MODEL,
    WXL_ELEMENT_DISPLAY_INFO,
    WXL_ELEMENT_ITEM_GEO_MODIFY,
    WXL_ELEMENT_VOICE,
    WXL_ELEMENT_ANIM_KIT,
    WXL_ELEMENT_PARTICLE_COLOR,
    WXL_ELEMENT_GEO_COMPONENT_LINK,
    WXL_ELEMENT_KINDS
};

/// What a look's choices name beside its geosets, texture layers and attached models (WXL_Recipe). The arrays belong
/// to the service and stay valid until the calling thread's next ExtrasForCharacter call.
typedef struct WXL_LookExtras
{
    /// The look's elements by target (an element of a related choice not taken is not counted).
    uint32_t elements[WXL_ELEMENT_KINDS];
    /// The elements whose target row the set lacks (a bone set, item change or model no deployed row describes).
    uint32_t missingRows;

    const WXL_BoneSet* boneSets;
    uint32_t           boneSetCount;

    const WXL_ItemGeoModify* itemGeoModifies;
    uint32_t                 itemGeoModifyCount;

    /// The model a choice of the look draws the character with instead of its ChrModel's
    /// (ChrCustomizationCondModel): its CreatureModelData id and that row's file, 0 when none.
    uint32_t condModelCreatureModelDataId;
    uint32_t condModelFileDataId;
} WXL_LookExtras;

/// One region of a composited sheet, in the sheet's pixels. UVs normalise against the layout's own
/// size (LayoutSize), not against the sections.
typedef struct WXL_TextureSection
{
    uint32_t sectionType;
    uint32_t x, y, width, height;
    uint32_t overlapMask;
} WXL_TextureSection;

/// One customization option of a model (skin, face, hair...).
typedef struct WXL_ChrOption
{
    uint32_t id;
    uint32_t optionType;
    uint32_t orderIndex;
    uint32_t flags;
} WXL_ChrOption;

/// One choice of an option; recipes are built from choice ids.
typedef struct WXL_ChrChoice
{
    uint32_t id;
    uint32_t orderIndex;
    uint32_t uiOrderIndex;
    uint32_t flags;
    uint32_t swatchColor;
} WXL_ChrChoice;

/// What became of a choice given for one character (WXL_GivenChoice::fate, ResolveGivenChoices).
enum
{
    WXL_GIVEN_KEPT             = 0, ///< in the look as it is
    WXL_GIVEN_UNKNOWN_CHOICE   = 1, ///< no ChrCustomizationChoice of that id in the set
    WXL_GIVEN_OTHER_MODEL      = 2, ///< its option is not one of the race and sex's ChrModel
    WXL_GIVEN_OPTION_MISMATCH  = 3, ///< the option given with it is not its own
    WXL_GIVEN_DUPLICATE_OPTION = 4, ///< a later given choice names the same option (the last one wins)
    WXL_GIVEN_NEEDS_CHOICE     = 5  ///< it needs a choice the look does not have (ChrCustomizationReqChoice)
};

/// A choice given for one character, and what the look makes of it.
typedef struct WXL_GivenChoice
{
    uint32_t optionId;    ///< in: the choice's ChrCustomizationOption, or 0 for its own; out: its own when known
    uint32_t choiceId;    ///< in
    uint32_t fate;        ///< out: WXL_GIVEN_*
    uint32_t shownChoice; ///< out: the choice its option has in the look (its own when kept; 0: no such option)
} WXL_GivenChoice;

typedef struct WXL_AppearanceApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// A player character from race, sex and ChrCustomizationChoice ids (any order).
    /// @return nonzero when out was filled.
    int(__cdecl* BuildForCharacter)(uint32_t chrRaceId, uint32_t sex,
                                    const uint32_t* choiceIds, uint32_t choiceCount,
                                    WXL_Recipe* out);

    /// A creature or NPC from its CreatureDisplayInfo id: its model, and when the model has geoset data
    /// (CreatureModelData.CreatureGeosetDataID) the geoset of each CreatureDisplayInfoGeosetData row, group
    /// GeosetIndex + 1 (version 4: before it, GeosetIndex itself). @return nonzero when out was filled.
    int(__cdecl* BuildForCreature)(uint32_t creatureDisplayInfoId, WXL_Recipe* out);

    /// The ChrModel a race and sex resolve to; 0 when none.
    uint32_t(__cdecl* ChrModelForRace)(uint32_t chrRaceId, uint32_t sex);

    /// A ChrModel's options, ordered by OrderIndex; index 0-based and dense.
    uint32_t(__cdecl* OptionCount)(uint32_t chrModelId);
    int(__cdecl* OptionAt)(uint32_t chrModelId, uint32_t index, WXL_ChrOption* out);

    /// One option's choices, ordered by OrderIndex; index 0-based and dense.
    uint32_t(__cdecl* ChoiceCount)(uint32_t chrCustomizationOptionId);
    int(__cdecl* ChoiceAt)(uint32_t chrCustomizationOptionId, uint32_t index, WXL_ChrChoice* out);

    /// The texture layout of a ChrModel, known before any choice; 0 when none.
    uint32_t(__cdecl* LayoutForModel)(uint32_t chrModelId);

    /// The sheet size of a layout. @return nonzero when both were filled.
    int(__cdecl* LayoutSize)(uint32_t layoutId, uint32_t* outWidth, uint32_t* outHeight);

    /// The sections tiling a layout, in table order; index 0-based and dense.
    uint32_t(__cdecl* SectionCount)(uint32_t layoutId);
    int(__cdecl* SectionAt)(uint32_t layoutId, uint32_t index, WXL_TextureSection* out);

    /// The UI name of an option ("Hair Style") in the client's locale; "" when it has none, NULL when
    /// the id is unknown. Valid for the process.
    const char*(__cdecl* OptionName)(uint32_t chrCustomizationOptionId);
    /// The UI name of a choice ("Bald"), as OptionName.
    const char*(__cdecl* ChoiceName)(uint32_t chrCustomizationChoiceId);

    /// Version 3: the ChrModel a CreatureModelData id is drawn as (the model of ChrModel.DisplayID), its race and
    /// sex written; 0 when none.
    uint32_t(__cdecl* ChrModelForCreatureModel)(uint32_t creatureModelDataId, uint32_t* outRace, uint32_t* outSex);

    /// Version 3: one choice per option of a race and sex's ChrModel, in option order, written to `out` (at most
    /// `capacity`), the count returned (0 when no ChrModel). From, in turn: the client's five appearance bytes
    /// (skin, face, hair style, hair colour, facial hair; null for none) by ChrCustomizationConversion, `extra`
    /// choices, the choice an option keeps for `classId` (0 for none), then each choice held to its requirement
    /// (ChrCustomizationReq class, ReqChoice) and each option left without one given its first allowed choice.
    uint32_t(__cdecl* ResolveChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                      const uint32_t* extra, uint32_t extraCount, uint32_t* out, uint32_t capacity);

    /// Version 5: one choice per option of a race and sex's ChrModel for an NPC whose CreatureDisplayInfoExtra row
    /// names its look (CreatureDisplayInfoOption: one row per option, the retail NPC's own), in option order, written
    /// to `out` (at most `capacity`), the count returned; 0 when the row names none or the set lacks the table (the
    /// caller then takes ResolveChoices with the client's bytes). The named choices are kept as they are; an option
    /// they leave out is resolved as ResolveChoices resolves it (`classId`, requirements, first allowed). `outNamed`
    /// (may be null) receives the count of the row's own choices.
    uint32_t(__cdecl* ResolveExtraChoices)(uint32_t creatureDisplayInfoExtraId, uint32_t chrRaceId, uint32_t sex,
                                           uint32_t classId, uint32_t* out, uint32_t capacity, uint32_t* outNamed);

    /// Version 6: the CreatureDisplayInfo a ChrModel is drawn with (ChrModel.DisplayID: the retail player's display of
    /// its race and sex); 0 when the ChrModel is unknown.
    uint32_t(__cdecl* DisplayForChrModel)(uint32_t chrModelId);

    /// Version 7: what a character's choices name beside the recipe (BuildForCharacter with the same arguments):
    /// its elements counted by target, its bone sets, its items' geoset changes and its conditional model.
    /// `outSize` is sizeof(WXL_LookExtras) as the caller knows it: no more is written. @return nonzero when out
    /// was filled (the race and sex have a ChrModel).
    int(__cdecl* ExtrasForCharacter)(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount,
                                     WXL_LookExtras* out, uint32_t outSize);

    /// Version 8: the values one of the client's five appearance bytes may take for a new player of a race, sex and
    /// class: `byteIndex` 0 skin, 1 face, 2 hair style, 3 hair colour, 4 facial hair (ChrCustomizationConversion's
    /// OptionID - 1, the order ResolveChoices takes the bytes in). A value is one the conversion names (its Data) whose
    /// choices are open to that player: for each option its rows name, one choice at least of no requirement, or of a
    /// requirement a player meets at creation (ChrCustomizationReq: ReqType bit 0, the class in its ClassMask, no
    /// achievement, quest nor item). Ascending, written to `out` (at most `capacity`), the count of all of them
    /// returned: 0 for a byte the race has no conversion for, a race of no ChrModel, or an index past 4. What a
    /// screen of the client's five appearance buttons needs to cycle a race the client's own CharSections has no
    /// variation for.
    uint32_t(__cdecl* LegacyValues)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t byteIndex,
                                    uint8_t* out, uint32_t capacity);

    /// Version 9: one choice per option of a race and sex's ChrModel from choices given for one character (a
    /// player's own list, as a server stores it), in option order, written to `out` (at most `capacity`), the count
    /// returned (0 when no ChrModel: every given choice is then WXL_GIVEN_OTHER_MODEL). Each given choice's fate is
    /// written back. A given choice is left out when the set does not hold it, when its option is not one of the
    /// ChrModel's, when the option given with it is not its own, when a later one names the same option, or when it
    /// needs choices the look does not have (ChrCustomizationReqChoice: one required choice at least of each option
    /// the requirement's rows name). A given choice that is kept stands as it is: neither its class, its
    /// requirement's kind, an achievement, a quest nor an item is asked (who may take a choice is not decided here),
    /// and the class's own choice does not replace it. An option without a kept given choice is resolved as
    /// ResolveChoices resolves it: the client's five appearance bytes (null for none), the class's choice, its
    /// requirements, else its first allowed choice. With no given choice the result is ResolveChoices' own.
    uint32_t(__cdecl* ResolveGivenChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                           WXL_GivenChoice* given, uint32_t givenCount, uint32_t* out, uint32_t capacity);
} WXL_AppearanceApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_APPEARANCE_API_H
