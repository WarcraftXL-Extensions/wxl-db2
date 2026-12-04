// SPDX-License-Identifier: GPL-3.0-or-later
// The catalogue's shared tables: the state of each entry (its weak handle, its prefetch, its refusal) behind its own mutex.

#include "catalog/Catalog.hpp"

#include "catalog/Prefetched.hpp"
#include "catalog/gen/Catalog.gen.hpp"

#include <wxl/Log.hpp>

#include <exception>
#include <iterator>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::catalog
{
    namespace
    {
        /// What one entry holds. Its mutex is held while the table is read and decoded: a second thread asking for the
        /// same table waits for that decoding instead of making its own. No other entry's mutex is taken under it.
        struct State
        {
            std::mutex mutex;
            std::weak_ptr<const Table> held;
            std::unique_ptr<Prefetched> pending;
            bool failed = false;
            bool absent = false; // the refusal is a file that could not be read
            std::string error;
        };

        /// The state of `entry`, made on first use; its address stays. The registry's mutex is held for the lookup only.
        State& StateOf(const Entry& entry)
        {
            static std::mutex registry;
            static std::unordered_map<uint32_t, std::unique_ptr<State>> states;
            const std::lock_guard lock(registry);
            std::unique_ptr<State>& slot = states[entry.id];
            if (!slot) slot = std::make_unique<State>();
            return *slot;
        }

        Held Refuse(std::string* error, const std::string& why)
        {
            if (error) *error = why;
            return {};
        }

        /// The table of `entry` read now, or taken from its prefetch. Called with the entry's mutex held.
        std::shared_ptr<const Table> Decode(State& state, const Entry& entry, std::string& why, bool& absent)
        {
            std::unique_ptr<Table> table;
            if (state.pending)
            {
                const std::unique_ptr<Prefetched> pending = std::move(state.pending);
                table = pending->Take();
            }
            if (!table)
            {
                table = std::make_unique<Table>();
                if (!table->Load(*entry.definition, &why, &absent)) return nullptr;
            }
            return std::shared_ptr<const Table>(std::move(table));
        }
    }

    const Table& Held::Empty() noexcept
    {
        static const Table empty{};
        return empty;
    }

    bool ValidateCatalog(std::string* error)
    {
        static std::once_flag once;
        static bool valid = false;
        static std::string reason;
        std::call_once(once, [] {
            std::vector<Definition> definitions;
            definitions.reserve(std::size(kTables));
            for (const Entry* entry : kTables) definitions.push_back(*entry->definition);
            valid = ValidateDefinitions(definitions, &reason);
            if (!valid) wxl::Log::Warn("catalog: {}", reason);
        });
        if (error) *error = reason;
        return valid;
    }

    Held Hold(const Entry& entry, std::string* error, bool* absent)
    {
        if (error) error->clear();
        if (absent) *absent = false;
        try
        {
            std::string invalid;
            if (!ValidateCatalog(&invalid)) return Refuse(error, invalid);
            State& state = StateOf(entry);
            const std::lock_guard lock(state.mutex);
            if (std::shared_ptr<const Table> table = state.held.lock()) return Held(std::move(table));
            if (state.failed)
            {
                if (absent) *absent = state.absent;
                return Refuse(error, state.error);
            }

            std::string why;
            bool missing = false;
            std::shared_ptr<const Table> table = Decode(state, entry, why, missing);
            if (!table)
            {
                state.failed = true;
                state.absent = missing;
                state.error = why;
                if (absent) *absent = missing;
                return Refuse(error, why);
            }
            state.held = table;
            return Held(std::move(table));
        }
        catch (const std::exception& e)
        {
            // Memory running out: the table is refused, nothing is thrown at the caller.
            return Refuse(error, "DB2: " + std::string(entry.name) + ": " + e.what());
        }
    }

    bool Prefetch(const Entry& entry)
    {
        try
        {
            if (!ValidateCatalog()) return false;
            State& state = StateOf(entry);
            const std::lock_guard lock(state.mutex);
            if (!state.held.expired() || state.pending) return true;
            if (state.failed) return false;
            state.pending = Prefetched::Start(*entry.definition);
            return state.pending != nullptr;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }
}
