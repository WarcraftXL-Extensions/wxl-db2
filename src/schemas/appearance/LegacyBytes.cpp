// SPDX-License-Identifier: GPL-3.0-or-later
// The client's five appearance bytes nearest to a look: ChrCustomizationConversion read backwards.
//
// A byte's value names a choice of each option the byte stood for (Choices.cpp, ChoicesOfBytes). The value taken is
// the one that names the most of the look's own choices. What "nearest" means past that is guessed: no table says
// which old value a choice the bytes cannot name falls back to.

#include "Rules.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <tuple>

namespace wxl_db2::appearance
{
    namespace
    {
        /// The choices one value of one byte names, by option, as ChoicesOfBytes reads the rows: a row of a dependency
        /// holds only when the byte it depends on is the row's DependentData (`known[d]`: that byte is settled; a byte
        /// not settled yet bars nothing), and wins over a row of none.
        std::unordered_map<uint32_t, uint32_t> NamedBy(const AppearanceTables& t, uint32_t race, uint32_t sex, uint32_t byte,
                                                       uint32_t value, const std::array<uint8_t, 5>& bytes,
                                                       const std::array<bool, 5>& known, uint32_t chrModel)
        {
            std::unordered_map<uint32_t, uint32_t> named;
            const auto it = t.conversionsByKey.find(ConversionKey(race, sex, byte + 1, value));
            if (it == t.conversionsByKey.end()) return named;
            std::unordered_map<uint32_t, bool> dependent;
            for (const wdc5::Row* row : it->second)
            {
                const uint32_t depends = t.conversion->Value(*row, "DependentOptionID");
                if (depends >= 1 && depends <= 5 && known[depends - 1] &&
                    bytes[depends - 1] != t.conversion->Value(*row, "DependentData"))
                    continue;
                const uint32_t choice = t.conversion->Value(*row, "ChrCustomizationChoiceID");
                const uint32_t of = OwnOption(t, choice);
                const auto option = t.optionRules.find(of);
                if (option == t.optionRules.end() || option->second.chrModel != chrModel) continue;
                if (dependent[of] && !depends) continue;
                named[of] = choice;
                dependent[of] = dependent[of] || depends;
            }
            return named;
        }

        /// How far a choice is from the look's choice of the same option. Guessed: the swatch colours' distance (red,
        /// green and blue apart, squared) when both have one, the OrderIndex's otherwise.
        void Distance(const AppearanceTables& t, uint32_t wanted, uint32_t named, uint64_t& colour, uint64_t& order)
        {
            const wdc5::Row* a = t.choice->Find(wanted);
            const wdc5::Row* b = t.choice->Find(named);
            if (!a || !b) return;
            const uint32_t ca = t.choice->Value(*a, "SwatchColor"), cb = t.choice->Value(*b, "SwatchColor");
            if (ca && cb)
            {
                for (int shift = 0; shift < 24; shift += 8)
                {
                    const int d = static_cast<int>((ca >> shift) & 0xFF) - static_cast<int>((cb >> shift) & 0xFF);
                    colour += static_cast<uint64_t>(d * d);
                }
                return;
            }
            const int64_t d = static_cast<int64_t>(static_cast<int32_t>(t.choice->Value(*a, "OrderIndex"))) -
                              static_cast<int32_t>(t.choice->Value(*b, "OrderIndex"));
            order += static_cast<uint64_t>(d < 0 ? -d : d);
        }
    }

    bool LegacyBytesForChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint32_t* choiceIds, uint32_t choiceCount,
                               WXL_LegacyLook& out)
    {
        out = {};
        const AppearanceTables* t = LoadedTables();
        const uint32_t chrModel = t ? ModelOf(*t, chrRaceId, sex) : 0;
        const RowList* options = chrModel ? RowsOf(t->optionsByModel, chrModel) : nullptr;
        if (!options || t->conversion->Rows().empty()) return false;

        // The look by option (the last of an option stands).
        std::unordered_map<uint32_t, uint32_t> look;
        for (uint32_t i = 0; choiceIds && i < choiceCount; ++i)
            if (const uint32_t of = OwnOption(*t, choiceIds[i]))
                if (const auto option = t->optionRules.find(of); option != t->optionRules.end() && option->second.chrModel == chrModel)
                    look[of] = choiceIds[i];

        // Each byte's values: those a new player of the class may have (LegacyValues), every value the conversion
        // names when it gives none (a look is better told by a value the class is not offered than by 0).
        std::array<std::vector<uint8_t>, 5> values;
        std::array<uint32_t, 5> dependsOn{}; // the bytes a byte's rows depend on, as a mask
        for (uint32_t byte = 0; byte < 5; ++byte)
        {
            uint8_t open[256];
            const uint32_t n = std::min<uint32_t>(LegacyValues(chrRaceId, sex, classId, byte, open, 256), 256);
            values[byte].assign(open, open + n);
            for (uint32_t value = 0; value < 256; ++value)
            {
                const auto it = t->conversionsByKey.find(ConversionKey(chrRaceId, sex, byte + 1, value));
                if (it == t->conversionsByKey.end()) continue;
                if (!n) values[byte].push_back(static_cast<uint8_t>(value));
                for (const wdc5::Row* row : it->second)
                    if (const uint32_t depends = t->conversion->Value(*row, "DependentOptionID");
                        depends >= 1 && depends <= 5 && depends != byte + 1)
                        dependsOn[byte] |= 1u << (depends - 1);
            }
        }

        std::array<uint8_t, 5> bytes{};
        std::array<bool, 5> known{};
        // A byte another depends on first (a face by its skin); a ring of dependencies is cut in byte order.
        for (uint32_t settled = 0; settled < 5; ++settled)
        {
            uint32_t byte = 5;
            for (uint32_t b = 0; b < 5 && byte == 5; ++b)
            {
                if (known[b]) continue;
                bool ready = true;
                for (uint32_t d = 0; d < 5; ++d) ready = ready && (!(dependsOn[b] & (1u << d)) || known[d]);
                if (ready) byte = b;
            }
            for (uint32_t b = 0; b < 5 && byte == 5; ++b)
                if (!known[b]) byte = b;

            if (values[byte].empty())
            {
                known[byte] = true;
                out.exact[byte] = WXL_LEGACY_NO_VALUE;
                continue;
            }
            // What each value names, and the options the byte stands for: those one of its values names.
            std::vector<std::unordered_map<uint32_t, uint32_t>> namedBy;
            std::unordered_map<uint32_t, bool> standsFor;
            for (const uint8_t value : values[byte])
            {
                namedBy.push_back(NamedBy(*t, chrRaceId, sex, byte, value, bytes, known, chrModel));
                for (const auto& [option, choice] : namedBy.back()) standsFor[option] = true;
            }
            uint32_t wanted = 0; // the look's choices of those options
            for (const auto& [option, yes] : standsFor) wanted += look.count(option) ? 1 : 0;

            using Score = std::tuple<uint32_t, uint64_t, uint64_t, uint32_t>; // unmatched, colour, order, value: least wins
            Score best{std::numeric_limits<uint32_t>::max(), 0, 0, 0};
            for (size_t i = 0; i < values[byte].size(); ++i)
            {
                uint32_t matched = 0;
                uint64_t colour = 0, order = 0;
                for (const auto& [option, choice] : namedBy[i])
                {
                    const auto it = look.find(option);
                    if (it == look.end()) continue;
                    if (it->second == choice)
                        ++matched;
                    else
                        Distance(*t, it->second, choice, colour, order);
                }
                const Score score{wanted - matched, colour, order, values[byte][i]};
                if (score < best) best = score;
            }
            bytes[byte] = static_cast<uint8_t>(std::get<3>(best));
            known[byte] = true;
            out.exact[byte] = std::get<0>(best) == 0 ? WXL_LEGACY_EXACT : WXL_LEGACY_NEAREST;
        }

        std::memcpy(out.bytes, bytes.data(), 5);
        // What the bytes give when read forwards, against the look.
        std::unordered_map<uint32_t, uint32_t> named;
        ChoicesOfBytes(*t, chrRaceId, sex, bytes.data(), *options, named);
        out.namedOptions = static_cast<uint32_t>(named.size());
        for (const auto& [option, choice] : named)
            if (const auto it = look.find(option); it != look.end() && it->second == choice) ++out.matchedOptions;
        return true;
    }
}
