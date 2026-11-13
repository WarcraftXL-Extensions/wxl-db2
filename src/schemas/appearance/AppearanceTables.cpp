// SPDX-License-Identifier: GPL-3.0-or-later
// The appearance tables: declarations (every physical field, in file order), loading and indexing.

#include "AppearanceTables.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "tables/RetailRaces.hpp"

#include "wxl/Log.hpp"

#include <algorithm>
#include <mutex>

using namespace wxl;

namespace wxl_db2::appearance
{
    namespace
    {
        constexpr Field kChrRaceXChrModelFields[] = {
            { "ChrRacesID" }, { "ChrModelID" }, { "Sex" }, { "AllowedTransmogSlots" },
        };
        constexpr Definition kChrRaceXChrModel{
            "chrracexchrmodel", "DBFilesClient\\chrracexchrmodel.db2", 0xA203BC29u, kChrRaceXChrModelFields,
        };

        constexpr Field kChrModelFields[] = {
            { "FaceCustomizationOffset", 3 }, { "CustomizeOffset", 3 }, { "ID" }, { "Sex" },
            { "DisplayID" }, { "CharComponentTextureLayoutID" }, { "Flags" },
            { "SkeletonFileDataID" }, { "ModelFallbackChrModelID" }, { "TextureFallbackChrModelID" },
            { "HelmVisFallbackChrModelID" }, { "CustomizeScale" }, { "CustomizeFacing" },
            { "CameraDistanceOffset" }, { "BarberShopCameraOffsetScale" },
            { "BarberShopCameraRotationFacing" }, { "BarberShopCameraRotationOffset" },
        };
        constexpr Definition kChrModel{
            "chrmodel", "DBFilesClient\\chrmodel.db2", 0x03FAB755u, kChrModelFields,
        };

        constexpr Field kChrCustomizationOptionFields[] = {
            { "Name_lang" }, { "ID" }, { "SecondaryID" }, { "Flags" }, { "ChrModelID" },
            { "OrderIndex" }, { "ChrCustomizationCategoryID" }, { "OptionType" },
            { "BarberShopCostModifier" }, { "ChrCustomizationID" }, { "Requirement" },
            { "SecondaryOrderIndex" }, { "AddedInPatch" },
        };
        constexpr Definition kChrCustomizationOption{
            "chrcustomizationoption", "DBFilesClient\\chrcustomizationoption.db2", 0xDCC2A86Eu,
            kChrCustomizationOptionFields,
        };

        constexpr Field kChrCustomizationChoiceFields[] = {
            { "Name_lang" }, { "ID" }, { "ChrCustomizationOptionID" }, { "ChrCustomizationReqID" },
            { "ChrCustomizationVisReqID" }, { "OrderIndex" }, { "UiOrderIndex" }, { "Flags" },
            { "AddedInPatch" }, { "SoundKitID" }, { "SwatchColor", 2 },
        };
        constexpr Definition kChrCustomizationChoice{
            "chrcustomizationchoice", "DBFilesClient\\chrcustomizationchoice.db2", 0x9559C358u,
            kChrCustomizationChoiceFields,
        };

        constexpr Field kChrCustomizationElementFields[] = {
            { "ChrCustomizationChoiceID" }, { "RelatedChrCustomizationChoiceID" },
            { "ChrCustomizationGeosetID" }, { "ChrCustomizationSkinnedModelID" },
            { "ChrCustomizationMaterialID" }, { "ChrCustomizationBoneSetID" },
            { "ChrCustomizationCondModelID" }, { "ChrCustomizationDisplayInfoID" },
            { "ChrCustItemGeoModifyID" }, { "ChrCustomizationVoiceID" }, { "AnimKitID" },
            { "ParticleColorID" }, { "ChrCustGeoComponentLinkID" },
        };
        constexpr Definition kChrCustomizationElement{
            "chrcustomizationelement", "DBFilesClient\\chrcustomizationelement.db2", 0x6483C37Eu,
            kChrCustomizationElementFields,
        };

        constexpr Field kChrCustomizationGeosetFields[] = {
            { "GeosetType" }, { "GeosetID" }, { "Modifier" },
        };
        constexpr Definition kChrCustomizationGeoset{
            "chrcustomizationgeoset", "DBFilesClient\\chrcustomizationgeoset.db2", 0xBF55F2FBu,
            kChrCustomizationGeosetFields,
        };

        constexpr Field kChrCustomizationSkinnedModelFields[] = {
            { "CollectionsFileDataID" }, { "GeosetType" }, { "GeosetID" }, { "Modifier" }, { "Flags" },
        };
        constexpr Definition kChrCustomizationSkinnedModel{
            "chrcustomizationskinnedmodel", "DBFilesClient\\chrcustomizationskinnedmodel.db2", 0x4C32AA8Au,
            kChrCustomizationSkinnedModelFields,
        };

        constexpr Field kChrCustomizationMaterialFields[] = {
            { "ChrModelTextureTargetID" }, { "MaterialResourcesID" },
        };
        constexpr Definition kChrCustomizationMaterial{
            "chrcustomizationmaterial", "DBFilesClient\\chrcustomizationmaterial.db2", 0xBE9767E9u,
            kChrCustomizationMaterialFields,
        };

        // Also a relation target of ChrModelTextureLayer: the set does not validate without it.
        constexpr Field kCharComponentTextureLayoutsFields[] = {
            { "Width" }, { "Height" },
        };
        constexpr Definition kCharComponentTextureLayouts{
            "charcomponenttexturelayouts", "DBFilesClient\\charcomponenttexturelayouts.db2", 0x0B9AF134u,
            kCharComponentTextureLayoutsFields,
        };

        constexpr Field kChrModelTextureLayerFields[] = {
            { "TextureType" }, { "Layer" }, { "Flags" }, { "BlendMode" },
            { "TextureSectionTypeBitMask" }, { "TextureSectionTypeBitMask2" },
            { "Field_9_0_1_34365_006", 3 }, { "ChrModelTextureTargetID", 2 },
        };
        constexpr Relation kChrModelTextureLayerRelations[] = {
            { "CharComponentTextureLayoutsID", RelationSource::ParentId, {}, 0, "charcomponenttexturelayouts" },
        };
        constexpr Definition kChrModelTextureLayer{
            "chrmodeltexturelayer", "DBFilesClient\\chrmodeltexturelayer.db2", 0xD0583FB4u,
            kChrModelTextureLayerFields, kChrModelTextureLayerRelations,
        };

        constexpr Field kCreatureDisplayInfoFields[] = {
            { "ID" }, { "ModelID" }, { "SoundID" }, { "SizeClass" }, { "CreatureModelScale" },
            { "CreatureModelAlpha" }, { "BloodID" }, { "ExtendedDisplayInfoID" }, { "NPCSoundID" },
            { "ParticleColorID" }, { "PortraitCreatureDisplayInfoID" },
            { "PortraitTextureFileDataID" }, { "ObjectEffectPackageID" }, { "AnimReplacementSetID" },
            { "Flags" }, { "StateSpellVisualKitID" }, { "PlayerOverrideScale" },
            { "PetInstanceScale" }, { "UnarmedWeaponType" }, { "MountPoofSpellVisualKitID" },
            { "DissolveEffectID" }, { "Gender" }, { "DissolveOutEffectID" },
            { "CreatureModelMinLod" }, { "ConditionalCreatureModelID" }, { "MountMaxBankingAngle" },
            { "Field_11_0_0_54210_026" }, { "TextureVariationFileDataID", 4 },
        };
        constexpr Definition kCreatureDisplayInfo{
            "creaturedisplayinfo", "DBFilesClient\\creaturedisplayinfo.db2", 0x7275F5F6u, kCreatureDisplayInfoFields,
        };

        constexpr Field kCreatureModelDataFields[] = {
            { "GeoBox", 6 }, { "Flags" }, { "FileDataID" }, { "WalkSpeed" }, { "RunSpeed" },
            { "BloodID" }, { "FootprintTextureID" }, { "FootprintTextureLength" },
            { "FootprintTextureWidth" }, { "FootprintParticleScale" }, { "FoleyMaterialID" },
            { "FootstepCameraEffectID" }, { "DeathThudCameraEffectID" }, { "SoundID" },
            { "SizeClass" }, { "CollisionWidth" }, { "CollisionHeight" }, { "WorldEffectScale" },
            { "CreatureGeosetDataID" }, { "HoverHeight" }, { "AttachedEffectScale" },
            { "ModelScale" }, { "MissileCollisionRadius" }, { "MissileCollisionPush" },
            { "MissileCollisionRaise" }, { "MountHeight" }, { "OverrideLootEffectScale" },
            { "OverrideNameScale" }, { "OverrideSelectionRadius" }, { "TamedPetBaseScale" },
            { "MountScaleOtherIndex" }, { "MountScaleSelf" }, { "Field_11_0_0_54210_032" },
            { "MountScaleOther", 2 },
        };
        constexpr Definition kCreatureModelData{
            "creaturemodeldata", "DBFilesClient\\creaturemodeldata.db2", 0x0F5449F8u, kCreatureModelDataFields,
        };

        constexpr Field kCreatureDisplayInfoGeosetDataFields[] = {
            { "GeosetIndex" }, { "GeosetValue" },
        };
        constexpr Relation kCreatureDisplayInfoGeosetDataRelations[] = {
            { "CreatureDisplayInfoID", RelationSource::ParentId, {}, 0, "creaturedisplayinfo" },
        };
        constexpr Definition kCreatureDisplayInfoGeosetData{
            "creaturedisplayinfogeosetdata", "DBFilesClient\\creaturedisplayinfogeosetdata.db2", 0x5E539080u,
            kCreatureDisplayInfoGeosetDataFields, kCreatureDisplayInfoGeosetDataRelations,
        };

        // Field order read from the file's values: field 0 repeats the layout id, field 1 runs 0..14,
        // and the next four tile each layout exactly (layout 1 covers 1024x1024).
        constexpr Field kCharComponentTextureSectionsFields[] = {
            { "CharComponentTextureLayoutID" }, { "SectionType" },
            { "X" }, { "Y" }, { "Width" }, { "Height" }, { "OverlapSectionMask" },
        };
        constexpr Relation kCharComponentTextureSectionsRelations[] = {
            { "LayoutID", RelationSource::ParentId, {}, 0, "charcomponenttexturelayouts" },
        };
        constexpr Definition kCharComponentTextureSections{
            "charcomponenttexturesections", "DBFilesClient\\charcomponenttexturesections.db2", 0x2173BA71u,
            kCharComponentTextureSectionsFields, kCharComponentTextureSectionsRelations,
        };

        // The links between choices (wowdev ChrCustomizationReq / ReqChoice) and the client's five appearance bytes
        // to choices (ChrCustomizationConversion): optional, a set without them builds recipes as before.
        constexpr Field kChrCustomizationReqFields[] = {
            { "ReqSource_lang" }, { "ReqType" }, { "ClassMask" }, { "RegionGroupMask" }, { "ReqAchievementID" },
            { "ReqQuestID" }, { "OverrideArchive" }, { "ReqItemModifiedAppearanceID" }, { "RaceMasks", 2 },
        };
        constexpr Definition kChrCustomizationReq{
            "chrcustomizationreq", "DBFilesClient\\chrcustomizationreq.db2", 0xCA154412u, kChrCustomizationReqFields, {}, false,
        };

        constexpr Field kChrCustomizationReqChoiceFields[] = {
            { "ChrCustomizationChoiceID" },
        };
        constexpr Relation kChrCustomizationReqChoiceRelations[] = {
            { "ChrCustomizationReqID", RelationSource::ParentId, {}, 0, "chrcustomizationreq" },
        };
        constexpr Definition kChrCustomizationReqChoice{
            "chrcustomizationreqchoice", "DBFilesClient\\chrcustomizationreqchoice.db2", 0xF925BC6Fu,
            kChrCustomizationReqChoiceFields, kChrCustomizationReqChoiceRelations, false,
        };

        constexpr Field kChrCustomizationConversionFields[] = {
            { "ChrRacesID" }, { "Sex" }, { "OptionID" }, { "Data" }, { "ChrCustomizationChoiceID" },
            { "DependentOptionID" }, { "DependentData" }, { "Field_3_4_0_45166_007" },
        };
        constexpr Definition kChrCustomizationConversion{
            "chrcustomizationconversion", "DBFilesClient\\chrcustomizationconversion.db2", 0x98D50CBDu,
            kChrCustomizationConversionFields, {}, false,
        };

        // The choices of an NPC's look (wowdev WoWDBDefs CreatureDisplayInfoOption, layout 2F331C33 in 12.1.7: ID, option,
        // choice, and CreatureDisplayInfoExtraID in the relationship block): optional, a set without it takes an NPC's
        // choices from the client's appearance bytes. The extra row is its relationship parent, read as the row's
        // parent id; CreatureDisplayInfoExtra is not declared here, so no Relation names it.
        constexpr Field kCreatureDisplayInfoOptionFields[] = {
            { "ChrCustomizationOptionID" }, { "ChrCustomizationChoiceID" },
        };
        constexpr Definition kCreatureDisplayInfoOption{
            "creaturedisplayinfooption", "DBFilesClient\\creaturedisplayinfooption.db2", 0x2F331C33u,
            kCreatureDisplayInfoOptionFields, {}, false,
        };

        // The other targets of a choice's elements (wowdev WoWDBDefs, the 12.1.7 layouts): a face's bone set, the
        // changes a skin makes to its items' geosets, the model a choice swaps in. Optional: a set without one leaves
        // those elements counted and undescribed.
        constexpr Field kChrCustomizationBoneSetFields[] = {
            { "BoneFileDataID" }, { "ModelFileDataID" },
        };
        constexpr Definition kChrCustomizationBoneSet{
            "chrcustomizationboneset", "DBFilesClient\\chrcustomizationboneset.db2", 0xCC2CFF6Eu,
            kChrCustomizationBoneSetFields, {}, false,
        };

        constexpr Field kChrCustItemGeoModifyFields[] = {
            { "GeosetType" }, { "Original" }, { "Override" },
        };
        constexpr Definition kChrCustItemGeoModify{
            "chrcustitemgeomodify", "DBFilesClient\\chrcustitemgeomodify.db2", 0x2986E1F3u, kChrCustItemGeoModifyFields, {}, false,
        };

        constexpr Field kChrCustomizationCondModelFields[] = {
            { "CreatureModelDataID" }, { "Field_9_0_1_34081_001", 4 },
        };
        constexpr Definition kChrCustomizationCondModel{
            "chrcustomizationcondmodel", "DBFilesClient\\chrcustomizationcondmodel.db2", 0x601A4522u,
            kChrCustomizationCondModelFields, {}, false,
        };

        // The retail ChrRaces (tables/RetailRaces.hpp), for PlayableRaceBit: the bit a requirement's RaceMasks names a
        // race by. Optional: without it a race of 32 or less has the bit race - 1, a higher one none.
        constexpr Definition kChrRaces{
            "chrraces", tables::kRetailChrRacesFile, tables::kRetailChrRacesLayout, tables::kRetailChrRacesFields, {}, false,
        };

        constexpr Definition kDefinitions[] = {
            kChrRaceXChrModel, kChrModel, kChrCustomizationOption, kChrCustomizationChoice,
            kChrCustomizationElement, kChrCustomizationGeoset, kChrCustomizationSkinnedModel,
            kChrCustomizationMaterial, kChrModelTextureLayer, kCreatureDisplayInfo,
            kCreatureModelData, kCreatureDisplayInfoGeosetData, kCharComponentTextureLayouts,
            kCharComponentTextureSections, kChrCustomizationReq, kChrCustomizationReqChoice, kChrCustomizationConversion,
            kCreatureDisplayInfoOption, kChrCustomizationBoneSet, kChrCustItemGeoModify, kChrCustomizationCondModel,
            kChrRaces,
        };

        StoreStatus g_status;
        AppearanceTables g_tables;
        std::once_flag g_loadOnce;

        bool LoadTables()
        {
            AppearanceTables& t = g_tables;
            StoreStatus& s = g_status;
            const struct
            {
                Table* table;
                uint32_t* rows;
            } loads[] = {
                { &t.raceModel, &s.raceModels },        { &t.chrModel, &s.chrModels },
                { &t.option, &s.options },              { &t.choice, &s.choices },
                { &t.element, &s.elements },            { &t.geoset, &s.geosets },
                { &t.skinnedModel, &s.skinnedModels },  { &t.material, &s.materials },
                { &t.textureLayer, &s.textureLayers },  { &t.displayInfo, &s.displayInfos },
                { &t.modelData, &s.modelData },         { &t.creatureGeoset, &s.creatureGeosets },
                { &t.textureLayout, &s.textureLayouts }, { &t.textureSection, &s.textureSections },
                { &t.req, &s.reqs },                    { &t.reqChoice, &s.reqChoices },
                { &t.conversion, &s.conversions },      { &t.displayOption, &s.displayOptions },
                { &t.boneSet, &s.boneSets },            { &t.itemGeoModify, &s.itemGeoModifies },
                { &t.condModel, &s.condModels },        { &t.races, &s.races },
            };
            static_assert(std::size(loads) == std::size(kDefinitions));

            bool allOk = true;
            for (size_t i = 0; i < std::size(loads); ++i)
            {
                std::string tableError;
                if (loads[i].table->Load(kDefinitions[i], &tableError))
                {
                    *loads[i].rows = static_cast<uint32_t>(loads[i].table->Rows().size());
                    continue;
                }
                // An optional table missing leaves its links out (logged), the recipes still built.
                if (!kDefinitions[i].required)
                {
                    Log::Info("appearance: {} not read ({}): built without it", std::string(kDefinitions[i].name).c_str(),
                              tableError.c_str());
                    continue;
                }
                allOk = false;
                if (!s.error.empty()) s.error += " | ";
                s.error += std::string(kDefinitions[i].name) + ": " + tableError;
            }
            return allOk;
        }

        /// Ties on OrderIndex break on row id, so an index means the same row every run.
        void SortByOrderIndex(RowIndex& index, const Table& table)
        {
            const size_t order = table.FieldIndex("OrderIndex");
            for (auto& [key, rows] : index)
                std::sort(rows.begin(), rows.end(), [&table, order](const wdc5::Row* a, const wdc5::Row* b) {
                    const uint32_t oa = table.Value(*a, order);
                    const uint32_t ob = table.Value(*b, order);
                    return oa != ob ? oa < ob : a->id < b->id;
                });
        }

        void BuildIndexes()
        {
            AppearanceTables& t = g_tables;
            for (const wdc5::Row& row : t.raceModel.Rows())
                t.modelByRaceSex[RaceSexKey(t.raceModel.Value(row, "ChrRacesID"), t.raceModel.Value(row, "Sex"))] =
                    t.raceModel.Value(row, "ChrModelID");
            for (const wdc5::Row& row : t.element.Rows())
                t.elementsByChoice[t.element.Value(row, "ChrCustomizationChoiceID")].push_back(&row);
            for (const wdc5::Row& row : t.textureLayer.Rows()) t.layersByLayout[row.parentId].push_back(&row);
            for (const wdc5::Row& row : t.creatureGeoset.Rows()) t.geosetsByDisplay[row.parentId].push_back(&row);
            // Filed under the layout the section states, its relationship parent when it states none.
            for (const wdc5::Row& row : t.textureSection.Rows())
            {
                const uint32_t layout = t.textureSection.Value(row, "CharComponentTextureLayoutID");
                t.sectionsByLayout[layout ? layout : row.parentId].push_back(&row);
            }

            for (const wdc5::Row& row : t.option.Rows())
                t.optionsByModel[t.option.Value(row, "ChrModelID")].push_back(&row);
            for (const wdc5::Row& row : t.choice.Rows())
                t.choicesByOption[t.choice.Value(row, "ChrCustomizationOptionID")].push_back(&row);
            SortByOrderIndex(t.optionsByModel, t.option);
            SortByOrderIndex(t.choicesByOption, t.choice);

            for (const wdc5::Row& row : t.reqChoice.Rows())
                t.reqChoicesByReq[row.parentId].push_back(t.reqChoice.Value(row, "ChrCustomizationChoiceID"));
            for (const wdc5::Row& row : t.conversion.Rows())
                t.conversionsByKey[ConversionKey(t.conversion.Value(row, "ChrRacesID"), t.conversion.Value(row, "Sex"),
                                                 t.conversion.Value(row, "OptionID"), t.conversion.Value(row, "Data"))]
                    .push_back(&row);
            // An extra row's choices in row order (the table's own order: one row per option of the look).
            std::vector<const wdc5::Row*> options;
            for (const wdc5::Row& row : t.displayOption.Rows()) options.push_back(&row);
            std::sort(options.begin(), options.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            for (const wdc5::Row* row : options)
                if (row->parentId)
                    t.choicesByExtra[row->parentId].push_back(t.displayOption.Value(*row, "ChrCustomizationChoiceID"));
            // A ChrModel drawn by a display (ChrModel.DisplayID) is drawn by every display of that display's model.
            for (const wdc5::Row& row : t.raceModel.Rows())
            {
                const uint32_t chrModel = t.raceModel.Value(row, "ChrModelID");
                const wdc5::Row* model = t.chrModel.Find(chrModel);
                const wdc5::Row* display = model ? t.displayInfo.Find(t.chrModel.Value(*model, "DisplayID")) : nullptr;
                if (!display) continue;
                t.chrModelByCreatureModel[t.displayInfo.Value(*display, "ModelID")] = {
                    chrModel, t.raceModel.Value(row, "ChrRacesID"), t.raceModel.Value(row, "Sex")};
            }
        }

        /// The requirement rows and the option and choice columns the rule reads (Rules.cpp), as a server loads the
        /// same tables: a required choice whose choice or requirement has no row is left out, the others grouped by
        /// the option of the needed choice, in row order.
        void BuildRules()
        {
            AppearanceTables& t = g_tables;
            for (const wdc5::Row& row : t.req.Rows())
            {
                ReqRule& rule = t.reqRules[row.id];
                rule.reqType = t.req.Value(row, "ReqType");
                rule.classMask = t.req.Value(row, "ClassMask");
                rule.raceMask = static_cast<uint64_t>(t.req.Value(row, "RaceMasks", 0)) |
                                static_cast<uint64_t>(t.req.Value(row, "RaceMasks", 1)) << 32;
                rule.earned = t.req.Value(row, "ReqAchievementID") || t.req.Value(row, "ReqQuestID") ||
                              t.req.Value(row, "ReqItemModifiedAppearanceID");
            }
            for (const wdc5::Row& row : t.option.Rows())
                t.optionRules[row.id] = {t.option.Value(row, "ChrModelID"), t.option.Value(row, "Requirement")};
            for (const wdc5::Row& row : t.choice.Rows())
                if (const uint32_t option = t.choice.Value(row, "ChrCustomizationOptionID"); t.optionRules.count(option))
                    t.choiceRules[row.id] = {option, t.choice.Value(row, "ChrCustomizationReqID")};

            std::vector<const wdc5::Row*> needs;
            for (const wdc5::Row& row : t.reqChoice.Rows()) needs.push_back(&row);
            std::sort(needs.begin(), needs.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            for (const wdc5::Row* row : needs)
            {
                const auto choice = t.choiceRules.find(t.reqChoice.Value(*row, "ChrCustomizationChoiceID"));
                const auto rule = t.reqRules.find(row->parentId);
                if (choice == t.choiceRules.end() || rule == t.reqRules.end()) continue;
                auto& groups = rule->second.needs;
                auto group = std::find_if(groups.begin(), groups.end(),
                                          [&](const ReqRule::Need& n) { return n.optionId == choice->second.option; });
                if (group == groups.end()) group = groups.insert(groups.end(), {choice->second.option, {}});
                group->choices.push_back(choice->first);
            }

            for (const wdc5::Row& row : t.races.Rows())
                if (const uint32_t bit = t.races.Value(row, "PlayableRaceBit"); bit < 32)
                    t.raceBits[row.id] = static_cast<uint8_t>(bit);

            uint32_t notForPlayers = 0, earned = 0, needing = 0, groups = 0;
            for (const auto& [id, rule] : t.reqRules)
            {
                notForPlayers += !(rule.reqType & 1);
                earned += rule.earned;
                needing += !rule.needs.empty();
                groups += static_cast<uint32_t>(rule.needs.size());
            }
            Log::Info("appearance: who may take a choice: {} requirement(s), {} without the player bit of ReqType and {} of an"
                      " achievement, a quest or an item (refused), {} that need a choice of {} option(s) in all; the race bit of"
                      " {} race(s) read from ChrRaces",
                      static_cast<unsigned>(t.reqRules.size()), notForPlayers, earned, needing, groups,
                      static_cast<unsigned>(t.raceBits.size()));
        }

        void Load()
        {
            const Stopwatch watch;
            std::string error;
            if (!ValidateDefinitions(kDefinitions, &error))
            {
                g_status.failed = true;
                g_status.error = error;
                Log::Warn("appearance: {}", error.c_str());
                return;
            }

            const bool ok = LoadTables();
            g_status.loaded = ok;
            g_status.failed = !ok;
            if (!ok)
            {
                Log::Warn("appearance: {}", g_status.error.c_str());
                return;
            }

            BuildIndexes();
            BuildRules();
            Log::Info("appearance: {} chr model(s) over {} race/sex pair(s), {} option(s) and"
                     " {} choice(s) expanding to {} element(s), {} creature display(s) |"
                     " {} sheet layout(s) tiled by {} section(s) | {} requirement(s) naming {} choice(s),"
                     " {} conversion(s) of the client's appearance bytes | {} display option(s) over {} extra row(s) |"
                     " {} bone set(s), {} item geoset change(s), {} conditional model(s); read, decoded and indexed in"
                     " {:.2f} ms",
                     g_status.chrModels, static_cast<unsigned>(g_tables.modelByRaceSex.size()), g_status.options,
                     g_status.choices, g_status.elements, g_status.displayInfos, g_status.textureLayouts,
                     g_status.textureSections, g_status.reqs, g_status.reqChoices, g_status.conversions,
                     g_status.displayOptions, static_cast<unsigned>(g_tables.choicesByExtra.size()), g_status.boneSets,
                     g_status.itemGeoModifies, g_status.condModels, watch.Ms());
        }
    }

    const StoreStatus& Status()
    {
        LoadedTables();
        return g_status;
    }

    const AppearanceTables* LoadedTables()
    {
        // An exception out of the load (memory running out while indexing) marks the tables failed, once: left to
        // std::call_once it would run the load again at each call and throw at the caller.
        std::call_once(g_loadOnce, [] {
            guard::Contained(Load, [](const char* what) {
                g_status.loaded = false;
                g_status.failed = true;
                Log::Warn("appearance: the character tables are refused ({})", what);
            });
        });
        return g_status.loaded ? &g_tables : nullptr;
    }
}
