// SPDX-License-Identifier: GPL-3.0-or-later
// The function table of one catalogue table (wxl/db2/<Table>.h in the SDK), made from the table's catalogue entry
// alone: the calls read the row struct's columns, parent and lookups from catalog::Entry, so a table needs no code of
// its own.

#pragma once

#include "Guard.hpp"
#include "KeyIndex.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/CatalogEntry.hpp"
#include "table/Db2Table.hpp"

#include <wxl/Db2.hpp>
#include <wxl/Log.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>

namespace wxl_db2
{
    namespace detail
    {
        /// What a table's function table keeps between calls: the table's handle, its first answer and the indexes built at
        /// their first call. Constant-initialised, so no order of static initialisation to mind.
        template <size_t Lookups>
        struct TableState
        {
            struct LookupIndex
            {
                std::once_flag once;
                KeyIndex index;
            };

            std::once_flag loaded;
            catalog::Held held;
            int status = 0;
            std::once_flag parentOnce;
            KeyIndex parent;
            std::array<LookupIndex, Lookups> lookups;
        };
    }

    /// The function table of the catalogue table `E` (its API type `Api`, WXL_Db2<Table>Api). The table's file is read at
    /// the first call of any entry and its handle is kept for the process, so the strings a row holds stay valid. The
    /// calls are safe from any thread; the indexes of a parent and of the lookups are built at their first call.
    template <const catalog::Entry* E, class Api>
    class TableApi
    {
    public:
        using Traits = wxl::Db2TableTraits<Api>;
        using Row = typename Traits::Row;

        /// The table's function table: one instance for the process.
        static const Api& Get()
        {
            static const Api api = Make();
            return api;
        }

    private:
        using FindByFn = int(__cdecl*)(uint32_t, Row*);
        using FindAllByFn = uint32_t(__cdecl*)(uint32_t, Row*, uint32_t);

        /// A lookup's two entries, as the function table lays them out.
        struct LookupCalls
        {
            FindByFn findBy;
            FindAllByFn findAllBy;
        };

        static constexpr size_t kLookups = E->lookups.size();

        static_assert(E->id == Traits::kId && E->apiVersion == Traits::kVersion, "the entry and the API header name the same table");
        static_assert(E->rowSize == sizeof(Row), "the entry's row size is the row struct's");

        /// The function table's members after Prefetch (and ChildAt): FindBy<Column> then FindAllBy<Column> per lookup, in the
        /// entry's order.
        static constexpr size_t TailOffset()
        {
            if constexpr (E->parent.present) return offsetof(Api, ChildAt) + sizeof(FindByFn);
            else return offsetof(Api, Prefetch) + sizeof(FindByFn);
        }

        inline static detail::TableState<kLookups> s_state;

        template <auto Fn>
        static constexpr auto Guarded()
        {
            return &guard::Entry<Fn>::Call;
        }

        /// The table, read at the first call: null when the file is absent (status 0) or refused (status -1).
        static const Table* Resolve()
        {
            std::call_once(s_state.loaded, &Load);
            return s_state.held.Get();
        }

        /// A member function rather than a lambda: MSVC misreads the pointer parameter E inside a lambda body.
        static void Load()
        {
            std::string error;
            bool absent = false;
            s_state.held = catalog::Hold(*E, &error, &absent);
            s_state.status = s_state.held ? 1 : (absent ? 0 : -1);
            if (!s_state.held) wxl::Log::Warn("db2: {} is not loaded: {}", E->name, error);
        }

        static KeySource ParentSource() { return { E->parent.source == RelationSource::ParentId, E->parent.field }; }
        static KeySource LookupSource(size_t lookup) { return { false, E->lookups[lookup].field }; }

        /// Writes the row into `out`, at most out->structSize bytes of it: the id, the parent key and the kept columns.
        static void Fill(const Table& table, const wdc5::Row& source, Row* out) { Fill(table, source, out->structSize, out); }

        /// The same, at most `structSize` bytes into `out`: the row's structSize comes from the caller, not from `out`.
        static void Fill(const Table& table, const wdc5::Row& source, uint32_t structSize, void* out)
        {
            const size_t limit = std::min<size_t>(structSize, sizeof(Row));
            Row full{};
            full.structSize = structSize;
            full.id = source.id;
            unsigned char* bytes = reinterpret_cast<unsigned char*>(&full);
            if constexpr (E->parent.present)
            {
                const uint32_t key = E->parent.source == RelationSource::ParentId
                                         ? source.parentId
                                         : table.Value(source, size_t{ E->parent.field }, 0);
                if (E->parent.offset < limit) std::memcpy(bytes + E->parent.offset, &key, sizeof key);
            }
            for (const catalog::Column& column : E->columns)
            {
                if (column.offset >= limit) continue;
                const bool text = column.kind == catalog::Kind::String || column.kind == catalog::Kind::SparseString;
                for (uint32_t element = 0; element < column.elements; ++element)
                {
                    unsigned char* at = bytes + column.offset + element * (text ? sizeof(const char*) : sizeof(uint32_t));
                    if (text)
                    {
                        const char* string = table.String(source, size_t{ column.field }, element);
                        if (!string) string = "";
                        std::memcpy(at, &string, sizeof string);
                    }
                    else
                    {
                        // A float's 32 bits are the value's own.
                        const uint32_t value = table.Value(source, size_t{ column.field }, element);
                        std::memcpy(at, &value, sizeof value);
                    }
                }
            }
            std::memcpy(out, &full, limit);
        }

        /// The row at `index` of Rows() into `out` (which may be null: only the answer).
        static int Give(const Table& table, size_t index, Row* out)
        {
            if (index >= table.Rows().size()) return 0;
            if (out) Fill(table, table.Rows()[index], out);
            return 1;
        }

        static int __cdecl Status()
        {
            Resolve();
            return s_state.status;
        }

        static uint32_t __cdecl Count()
        {
            const Table* table = Resolve();
            return table ? static_cast<uint32_t>(table->Rows().size()) : 0;
        }

        static int __cdecl At(uint32_t index, Row* out)
        {
            const Table* table = Resolve();
            return table ? Give(*table, index, out) : 0;
        }

        static int __cdecl Find(uint32_t id, Row* out)
        {
            const Table* table = Resolve();
            const wdc5::Row* row = table ? table->Find(id) : nullptr;
            if (!row) return 0;
            if (out) Fill(*table, *row, out);
            return 1;
        }

        static void __cdecl Prefetch() { catalog::Prefetch(*E); }

        static const KeyIndex& ParentIndex(const Table& table)
        {
            std::call_once(s_state.parentOnce, [&table] { s_state.parent.Build(table, ParentSource()); });
            return s_state.parent;
        }

        static uint32_t __cdecl ChildCount(uint32_t parentId)
        {
            const Table* table = Resolve();
            if (!table) return 0;
            const auto [first, last] = ParentIndex(*table).Range(*table, ParentSource(), parentId);
            return static_cast<uint32_t>(last - first);
        }

        static int __cdecl ChildAt(uint32_t parentId, uint32_t index, Row* out)
        {
            const Table* table = Resolve();
            if (!table) return 0;
            const KeyIndex& order = ParentIndex(*table);
            const auto [first, last] = order.Range(*table, ParentSource(), parentId);
            return index < last - first ? Give(*table, order.Row(first + index), out) : 0;
        }

        static const KeyIndex& LookupIndex(const Table& table, size_t lookup)
        {
            auto& state = s_state.lookups[lookup];
            std::call_once(state.once, [&] { state.index.Build(table, LookupSource(lookup)); });
            return state.index;
        }

        template <size_t I>
        static int __cdecl FindBy(uint32_t value, Row* out)
        {
            const Table* table = Resolve();
            if (!table) return 0;
            const KeyIndex& index = LookupIndex(*table, I);
            const auto [first, last] = index.Range(*table, LookupSource(I), value);
            return first < last ? Give(*table, index.Row(first), out) : 0;
        }

        /// Every row holding `value`, in file order: the first `capacity` into `out`, out[0].structSize bytes apart (the
        /// caller's row size, whatever this build's), each with that structSize. A null `out` only counts.
        template <size_t I>
        static uint32_t __cdecl FindAllBy(uint32_t value, Row* out, uint32_t capacity)
        {
            const Table* table = Resolve();
            if (!table) return 0;
            const KeyIndex& index = LookupIndex(*table, I);
            const auto [first, last] = index.Range(*table, LookupSource(I), value);
            if (out && capacity > 0)
            {
                const uint32_t structSize = out->structSize;
                unsigned char* at = reinterpret_cast<unsigned char*>(out);
                const size_t filled = std::min<size_t>(last - first, capacity);
                for (size_t i = 0; i < filled; ++i, at += structSize) Fill(*table, table->Rows()[index.Row(first + i)], structSize, at);
            }
            return static_cast<uint32_t>(last - first);
        }

        template <size_t... I>
        static void FillLookups(Api& api, std::index_sequence<I...>)
        {
            static_assert(sizeof(LookupCalls) == sizeof(FindByFn) + sizeof(FindAllByFn), "a lookup's entries lie side by side");
            static_assert(TailOffset() + sizeof...(I) * sizeof(LookupCalls) == sizeof(Api),
                          "the function table ends with a FindBy and a FindAllBy entry per lookup");
            const LookupCalls calls[] = { { Guarded<&FindBy<I>>(), Guarded<&FindAllBy<I>>() }... };
            std::memcpy(reinterpret_cast<char*>(&api) + TailOffset(), calls, sizeof calls);
        }

        static Api Make()
        {
            Api api{};
            api.structSize = sizeof(Api);
            api.apiVersion = E->apiVersion;
            api.Status = Guarded<&Status>();
            api.Count = Guarded<&Count>();
            api.At = Guarded<&At>();
            api.Find = Guarded<&Find>();
            api.Prefetch = Guarded<&Prefetch>();
            if constexpr (E->parent.present)
            {
                api.ChildCount = Guarded<&ChildCount>();
                api.ChildAt = Guarded<&ChildAt>();
            }
            if constexpr (kLookups > 0)
            {
                FillLookups(api, std::make_index_sequence<kLookups>{});
            }
            else
            {
                static_assert(TailOffset() == sizeof(Api), "a table without lookups ends at Prefetch or ChildAt");
            }
            return api;
        }
    };
}
