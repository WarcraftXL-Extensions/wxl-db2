// SPDX-License-Identifier: GPL-3.0-or-later
// A character's choices: from the client's five appearance bytes (ChrCustomizationConversion), its class, the links
// between choices (ChrCustomizationReq / ReqChoice), and each option's first allowed choice where it has none.

#include "AppearanceTables.hpp"

#include <algorithm>
#include <unordered_map>

namespace wxl_db2::appearance
{
    namespace
    {
        constexpr uint32_t kAllClasses = 0xFFFFFFFFu; // ClassMask -1: no class condition
        constexpr uint32_t kEyeEffects = 17;          // CHARGEOSET_EYEEFFECTS: the group of the client's death knight glow

        /// The class a requirement is held to: an NPC's appearance has none (CreatureDisplayInfoExtra carries no
        /// class), taken as a warrior's, so a choice kept for death knights is not its own. DEVINÉ.
        uint32_t ClassFor(uint32_t classId) { return classId ? classId : 1; }

        /// The option a choice belongs to, 0 when the choice is unknown.
        uint32_t OptionOf(const AppearanceTables& t, uint32_t choiceId)
        {
            const wdc5::Row* choice = t.choice.Find(choiceId);
            return choice ? t.choice.Value(*choice, "ChrCustomizationOptionID") : 0;
        }

        const wdc5::Row* ReqOf(const AppearanceTables& t, const wdc5::Row& choice)
        {
            const uint32_t req = t.choice.Value(choice, "ChrCustomizationReqID");
            return req ? t.req.Find(req) : nullptr;
        }

        /// Whether a choice may stand with the others chosen: its requirement's class (ClassMask, a class's bit
        /// 1 << (class - 1)) and the choices it needs (ReqChoice: any one of them chosen). A requirement the set
        /// does not hold is no condition.
        bool Allowed(const AppearanceTables& t, const wdc5::Row& choice, uint32_t classId,
                     const std::unordered_map<uint32_t, uint32_t>& chosen)
        {
            const uint32_t reqId = t.choice.Value(choice, "ChrCustomizationReqID");
            if (!reqId) return true;
            if (const wdc5::Row* req = t.req.Find(reqId))
            {
                const uint32_t classes = t.req.Value(*req, "ClassMask");
                if (classes && classes != kAllClasses && !(classes & (1u << (ClassFor(classId) - 1)))) return false;
            }
            const auto needs = t.reqChoicesByReq.find(reqId);
            if (needs == t.reqChoicesByReq.end() || needs->second.empty()) return true;
            for (const uint32_t need : needs->second)
                if (const auto it = chosen.find(OptionOf(t, need)); it != chosen.end() && it->second == need) return true;
            return false;
        }

        /// An option's first choice by OrderIndex a new character may take: allowed, and of a requirement open at
        /// creation (ReqType bit 0; the choices of other requirement kinds, transmog or unlocked ones, are only taken
        /// when named). DEVINÉ: ReqType bit 0 = offered at creation (goblins: 3 on every ordinary choice, 4 on
        /// "Transmog", 2 on the unlockable Primalist eyes).
        uint32_t FirstAllowed(const AppearanceTables& t, uint32_t optionId, uint32_t classId,
                              const std::unordered_map<uint32_t, uint32_t>& chosen)
        {
            const RowList* choices = RowsOf(t.choicesByOption, optionId);
            if (!choices) return 0;
            for (const wdc5::Row* choice : *choices)
            {
                const wdc5::Row* req = ReqOf(t, *choice);
                if (req && !(t.req.Value(*req, "ReqType") & 1)) continue;
                if (Allowed(t, *choice, classId, chosen)) return choice->id;
            }
            return 0;
        }

        bool ShowsGroup(const AppearanceTables& t, uint32_t choiceId, uint32_t group)
        {
            const RowList* elements = RowsOf(t.elementsByChoice, choiceId);
            for (const wdc5::Row* element : elements ? *elements : RowList{})
                if (const uint32_t id = t.element.Value(*element, "ChrCustomizationGeosetID"))
                    if (const wdc5::Row* geoset = t.geoset.Find(id); geoset && t.geoset.Value(*geoset, "GeosetType") == group) return true;
            return false;
        }

        /// The eyes an option keeps for a class alone (ChrCustomizationReq.ClassMask that class's bit only), shown in
        /// the eye-effects group. The client gives a death knight its glow whatever its face (CCharacterComponent::
        /// GeosRenderPrep, Wow.exe 0x004ED900: class 6 shows 1703, CHARGEOSET_EYEEFFECTS); the choice here is the
        /// retail one of that look. Only eyes: the client forces no other look by class.
        uint32_t ClassChoice(const AppearanceTables& t, uint32_t optionId, uint32_t classId)
        {
            const RowList* choices = RowsOf(t.choicesByOption, optionId);
            if (!choices || !classId) return 0;
            for (const wdc5::Row* choice : *choices)
                if (const wdc5::Row* req = ReqOf(t, *choice))
                    if (t.req.Value(*req, "ClassMask") == (1u << (classId - 1)) && ShowsGroup(t, choice->id, kEyeEffects))
                        return choice->id;
            return 0;
        }
    }

    namespace
    {
        /// Whether a new player of a class may take a choice: one of no requirement, or of a requirement open to
        /// players at creation: ReqType bit 0 (on the deployed 12.1.7 table: 3 on every ordinary choice; 2 on the
        /// choices of NPC looks alone, "Skardyn", "Primalist - Earth"; 4 on "Transmog": DEVINÉ from those names, and
        /// from the counts the rule gives, which are the client's own of before 9.0: a human man 10 skins, a death
        /// knight 13), the class in its ClassMask, and nothing to have earned (achievement, quest, item appearance). A
        /// requirement the set does not hold is no condition, as Allowed takes it.
        bool OpenAtCreation(const AppearanceTables& t, const wdc5::Row& choice, uint32_t classId)
        {
            const uint32_t reqId = t.choice.Value(choice, "ChrCustomizationReqID");
            const wdc5::Row* req = reqId ? t.req.Find(reqId) : nullptr;
            if (!req) return true;
            if (!(t.req.Value(*req, "ReqType") & 1)) return false;
            const uint32_t classes = t.req.Value(*req, "ClassMask");
            if (classes && classes != kAllClasses && !(classes & (1u << (ClassFor(classId) - 1)))) return false;
            return !t.req.Value(*req, "ReqAchievementID") && !t.req.Value(*req, "ReqQuestID") &&
                   !t.req.Value(*req, "ReqItemModifiedAppearanceID");
        }
    }

    uint32_t LegacyValues(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t byteIndex, uint8_t* out,
                          uint32_t capacity)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t || byteIndex > 4) return 0;
        const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
        if (pair == t->modelByRaceSex.end()) return 0;
        const RowList* options = RowsOf(t->optionsByModel, pair->second);
        if (!options) return 0;
        uint32_t n = 0;
        // A byte: every value it can hold. A value's rows name a choice of each option the byte stood for (a goblin's
        // facial hair byte: ears, nose, chin, earrings, nose ring), several of one option when the choice depends on
        // another byte (a face by its skin): the value is open when each of those options has an open choice.
        for (uint32_t data = 0; data < 256; ++data)
        {
            const auto it = t->conversionsByKey.find(ConversionKey(chrRaceId, sex, byteIndex + 1, data));
            if (it == t->conversionsByKey.end()) continue;
            std::unordered_map<uint32_t, bool> open; // option -> one of its choices is open
            for (const wdc5::Row* row : it->second)
            {
                const wdc5::Row* choice = t->choice.Find(t->conversion.Value(*row, "ChrCustomizationChoiceID"));
                if (!choice) continue;
                const uint32_t of = t->choice.Value(*choice, "ChrCustomizationOptionID");
                if (!of || std::none_of(options->begin(), options->end(), [&](const wdc5::Row* o) { return o->id == of; }))
                    continue;
                open[of] = open[of] || OpenAtCreation(*t, *choice, classId);
            }
            if (open.empty() || std::any_of(open.begin(), open.end(), [](const auto& o) { return !o.second; })) continue;
            if (out && n < capacity) out[n] = static_cast<uint8_t>(data);
            ++n;
        }
        return n;
    }

    namespace
    {
        bool OfModel(const RowList& options, uint32_t optionId)
        {
            return std::any_of(options.begin(), options.end(), [&](const wdc5::Row* o) { return o->id == optionId; });
        }

        /// The choices the client's five appearance bytes name, by option (null bytes: none).
        ///
        /// The client's bytes: ChrCustomizationConversion OptionID 1 skin, 2 face, 3 hair style, 4 hair colour, 5 facial
        /// hair (SOURCÉ by the options of the choices they give: goblins' 1 -> Skin Color, 2 -> Face and Eye Color,
        /// 3 -> Hair Style, 4 -> Hair Color and Jewelry Color, 5 -> Ears, Nose, Chin, Earrings, Nose Ring), Data the
        /// byte; a row of a DependentOptionID holds only when that byte is DependentData, and wins over a row of none.
        void ChoicesOfBytes(const AppearanceTables& t, uint32_t chrRaceId, uint32_t sex, const uint8_t* legacyBytes,
                            const RowList& options, std::unordered_map<uint32_t, uint32_t>& chosen)
        {
            if (!legacyBytes) return;
            for (uint32_t option = 1; option <= 5; ++option)
            {
                const auto it = t.conversionsByKey.find(ConversionKey(chrRaceId, sex, option, legacyBytes[option - 1]));
                if (it == t.conversionsByKey.end()) continue;
                std::unordered_map<uint32_t, bool> dependent; // option -> taken from a row of a dependency
                for (const wdc5::Row* row : it->second)
                {
                    const uint32_t depends = t.conversion.Value(*row, "DependentOptionID");
                    if (depends >= 1 && depends <= 5 && legacyBytes[depends - 1] != t.conversion.Value(*row, "DependentData"))
                        continue;
                    const uint32_t choice = t.conversion.Value(*row, "ChrCustomizationChoiceID");
                    const uint32_t of = OptionOf(t, choice);
                    if (!of || !OfModel(options, of)) continue;
                    if (dependent[of] && !depends) continue;
                    chosen[of] = choice;
                    dependent[of] = dependent[of] || depends;
                }
            }
        }

        /// Whether the look has the choices a given choice needs (ChrCustomizationReqChoice by its requirement): one
        /// at least of each option the requirement's rows name, as the retail server holds a player's list
        /// (TrinityCore WorldSession::MeetsChrCustomizationReq, CharacterHandler.cpp: required choices grouped by
        /// option, one of each). A needed choice the set does not hold, or of an option that is not the ChrModel's,
        /// is no condition. Nothing else of the requirement is asked: who may take a choice is not decided here.
        bool NeedsMet(const AppearanceTables& t, const wdc5::Row& choice, const RowList& options,
                      const std::unordered_map<uint32_t, uint32_t>& chosen)
        {
            const uint32_t reqId = t.choice.Value(choice, "ChrCustomizationReqID");
            if (!reqId) return true;
            const auto needs = t.reqChoicesByReq.find(reqId);
            if (needs == t.reqChoicesByReq.end()) return true;
            std::unordered_map<uint32_t, bool> met; // option -> one of its needed choices is chosen
            for (const uint32_t need : needs->second)
            {
                const uint32_t of = OptionOf(t, need);
                if (!of || !OfModel(options, of)) continue;
                const auto it = chosen.find(of);
                met[of] = met[of] || (it != chosen.end() && it->second == need);
            }
            return std::all_of(met.begin(), met.end(), [](const auto& m) { return m.second; });
        }
    }

    uint32_t ChrModelForCreatureModel(uint32_t creatureModelDataId, uint32_t& outRace, uint32_t& outSex)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return 0;
        const auto it = t->chrModelByCreatureModel.find(creatureModelDataId);
        if (it == t->chrModelByCreatureModel.end()) return 0;
        outRace = it->second.race;
        outSex = it->second.sex;
        return it->second.chrModel;
    }

    uint32_t ExtraChoices(uint32_t creatureDisplayInfoExtraId, uint32_t* out, uint32_t capacity)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return 0;
        const auto it = t->choicesByExtra.find(creatureDisplayInfoExtraId);
        if (it == t->choicesByExtra.end()) return 0;
        const uint32_t n = static_cast<uint32_t>(it->second.size());
        for (uint32_t i = 0; out && i < n && i < capacity; ++i) out[i] = it->second[i];
        return n;
    }

    namespace
    {
        /// ResolveChoices, with `fixedCount` of the extra choices (the first ones) kept as they are: neither their
        /// class nor their requirements put them back (an NPC's look, the retail row's own choices).
        uint32_t Resolve(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                         const uint32_t* extraChoices, uint32_t extraCount, uint32_t fixedCount, uint32_t* out, uint32_t capacity)
        {
            const AppearanceTables* t = LoadedTables();
            if (!t) return 0;
            const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
            if (pair == t->modelByRaceSex.end()) return 0;
            const RowList* options = RowsOf(t->optionsByModel, pair->second);
            if (!options) return 0;

            auto ofModel = [&](uint32_t optionId) {
                return std::any_of(options->begin(), options->end(), [&](const wdc5::Row* o) { return o->id == optionId; });
            };
            std::unordered_map<uint32_t, uint32_t> chosen; // option -> choice

            ChoicesOfBytes(*t, chrRaceId, sex, legacyBytes, *options, chosen);
            std::unordered_map<uint32_t, bool> fixed; // option -> its choice kept as it is
            for (uint32_t i = 0; i < extraCount; ++i)
                if (const uint32_t of = OptionOf(*t, extraChoices[i]); of && ofModel(of))
                {
                    chosen[of] = extraChoices[i];
                    if (i < fixedCount) fixed[of] = true;
                }
            for (const wdc5::Row* option : *options)
                if (!fixed.count(option->id))
                    if (const uint32_t c = ClassChoice(*t, option->id, classId)) chosen[option->id] = c;

            // Each choice its requirements, else its option's first allowed one; an option of none its first allowed.
            // Twice: a choice put back may free or bar another (earrings follow the ears).
            for (int pass = 0; pass < 2; ++pass)
                for (const wdc5::Row* option : *options)
                {
                    if (fixed.count(option->id)) continue;
                    const auto it = chosen.find(option->id);
                    const wdc5::Row* choice = it != chosen.end() ? t->choice.Find(it->second) : nullptr;
                    if (choice && Allowed(*t, *choice, classId, chosen)) continue;
                    if (const uint32_t first = FirstAllowed(*t, option->id, classId, chosen))
                        chosen[option->id] = first;
                    else
                        chosen.erase(option->id);
                }

            uint32_t n = 0;
            for (const wdc5::Row* option : *options)
                if (const auto it = chosen.find(option->id); it != chosen.end() && n < capacity) out[n++] = it->second;
            return n;
        }
    }

    uint32_t ResolveChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                            const uint32_t* extraChoices, uint32_t extraCount, uint32_t* out, uint32_t capacity)
    {
        return Resolve(chrRaceId, sex, classId, legacyBytes, extraChoices, extraCount, 0, out, capacity);
    }

    uint32_t ResolveExtraChoices(uint32_t creatureDisplayInfoExtraId, uint32_t chrRaceId, uint32_t sex, uint32_t classId,
                                 uint32_t* out, uint32_t capacity, uint32_t* outNamed)
    {
        uint32_t named[64];
        const uint32_t n = std::min<uint32_t>(ExtraChoices(creatureDisplayInfoExtraId, named, 64), 64);
        if (outNamed) *outNamed = n;
        return n ? Resolve(chrRaceId, sex, classId, nullptr, named, n, n, out, capacity) : 0;
    }

    uint32_t ResolveGivenChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                 WXL_GivenChoice* given, uint32_t givenCount, uint32_t* out, uint32_t capacity)
    {
        if (!given) givenCount = 0;
        const AppearanceTables* t = LoadedTables();
        const RowList* options = nullptr;
        if (t)
            if (const auto pair = t->modelByRaceSex.find(RaceSexKey(chrRaceId, sex)); pair != t->modelByRaceSex.end())
                options = RowsOf(t->optionsByModel, pair->second);
        if (!options)
        {
            // No ChrModel: no option of it.
            for (uint32_t i = 0; i < givenCount; ++i) given[i].fate = WXL_GIVEN_OTHER_MODEL, given[i].shownChoice = 0;
            return 0;
        }

        std::unordered_map<uint32_t, uint32_t> chosen; // option -> choice
        ChoicesOfBytes(*t, chrRaceId, sex, legacyBytes, *options, chosen);

        // The given choices, the last of an option winning: each stands for its option whatever the bytes name.
        std::unordered_map<uint32_t, uint32_t> givenAt; // option -> the index of its given choice
        for (uint32_t i = 0; i < givenCount; ++i)
        {
            WXL_GivenChoice& g = given[i];
            g.fate = WXL_GIVEN_KEPT;
            g.shownChoice = 0;
            const uint32_t of = OptionOf(*t, g.choiceId);
            if (!of)
            {
                g.fate = WXL_GIVEN_UNKNOWN_CHOICE;
                continue;
            }
            if (g.optionId && g.optionId != of)
            {
                g.fate = WXL_GIVEN_OPTION_MISMATCH;
                continue;
            }
            g.optionId = of;
            if (!OfModel(*options, of))
            {
                g.fate = WXL_GIVEN_OTHER_MODEL;
                continue;
            }
            if (const auto before = givenAt.find(of); before != givenAt.end()) given[before->second].fate = WXL_GIVEN_DUPLICATE_OPTION;
            givenAt[of] = i;
        }
        for (const auto& [of, i] : givenAt) chosen[of] = given[i].choiceId;

        // The class's own choice, for an option no given choice stands for.
        for (const wdc5::Row* option : *options)
            if (!givenAt.count(option->id))
                if (const uint32_t c = ClassChoice(*t, option->id, classId)) chosen[option->id] = c;

        // A given choice is held to the choices it needs alone; any other as ResolveChoices holds it. One that does
        // not stand gives its option to the first allowed choice. Twice, as there: a choice put back may free or bar
        // another.
        for (int pass = 0; pass < 2; ++pass)
            for (const wdc5::Row* option : *options)
            {
                const auto it = chosen.find(option->id);
                const wdc5::Row* choice = it != chosen.end() ? t->choice.Find(it->second) : nullptr;
                if (const auto g = givenAt.find(option->id); g != givenAt.end())
                {
                    if (choice && NeedsMet(*t, *choice, *options, chosen)) continue;
                    given[g->second].fate = WXL_GIVEN_NEEDS_CHOICE;
                    givenAt.erase(g);
                }
                else if (choice && Allowed(*t, *choice, classId, chosen))
                    continue;
                if (const uint32_t first = FirstAllowed(*t, option->id, classId, chosen))
                    chosen[option->id] = first;
                else
                    chosen.erase(option->id);
            }

        for (uint32_t i = 0; i < givenCount; ++i)
            if (given[i].optionId && OfModel(*options, given[i].optionId))
                if (const auto it = chosen.find(given[i].optionId); it != chosen.end()) given[i].shownChoice = it->second;

        uint32_t n = 0;
        for (const wdc5::Row* option : *options)
            if (const auto it = chosen.find(option->id); it != chosen.end() && out && n < capacity) out[n++] = it->second;
        return n;
    }
}
