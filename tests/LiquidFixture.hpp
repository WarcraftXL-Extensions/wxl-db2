// SPDX-License-Identifier: GPL-3.0-or-later
// The liquid tables' tests on the stock image: table objects, Wow.exe's own load, and comparing two loaded tables.

#pragma once

#include "StockImage.hpp"
#include "client/Types.hpp"
#include "native/Natives.hpp"
#include "tables/StockFiles.hpp"

#include "wxl/offsets/WowClientDB.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace test
{
    namespace off = wxl::offsets;
    namespace files = wxl_db2::stockfiles;
    using wxl::stock::Check;

    /// A WowClientDB<T> as the client's static constructor leaves it, its LoadRecords Wow.exe's.
    template <class Db>
    struct Table
    {
        void* slots[8] = {};
        Db db{};

        explicit Table(uintptr_t loadRecords)
        {
            slots[3] = reinterpret_cast<void*>(loadRecords);
            static_cast<wxl_db2::client::WowClientDB_Base&>(db).vftable = slots;
            db.m_maxID = -1;
            db.m_minID = 0xFFFFFFF;
        }
        ~Table()
        {
            files::Free(db.m_records, nullptr, 0, 0);
            files::Free(db.m_recordsById, nullptr, 0, 0);
            files::Free(const_cast<char*>(db.m_strings), nullptr, 0, 0);
        }
        Table(const Table&) = delete;
        Table& operator=(const Table&) = delete;
        size_t Kept(size_t stringBytes) const
        {
            return db.m_loaded ? sizeof(*db.m_records) * db.m_numRecords + 4u * (db.m_maxID - db.m_minID + 1) + stringBytes : 0;
        }
    };

    using TypeTable = Table<wxl_db2::client::WowClientDB_LiquidTypeRec>;
    using MaterialTable = Table<wxl_db2::client::WowClientDB_LiquidMaterialRec>;

    inline TypeTable* NewType() { return new TypeTable(off::WowClientDB_LiquidTypeRec::LoadRecords); }
    inline MaterialTable* NewMaterial() { return new MaterialTable(off::WowClientDB_LiquidMaterialRec::LoadRecords); }

    inline void WowLoad(TypeTable& t)
    {
        reinterpret_cast<off::WowClientDB_Common_LiquidTypeRec::LoadFn>(off::WowClientDB_Common_LiquidTypeRec::Load)(&t.db, nullptr, "test", 1);
    }
    inline void WowLoad(MaterialTable& t)
    {
        reinterpret_cast<off::WowClientDB_Common_LiquidMaterialRec::LoadFn>(off::WowClientDB_Common_LiquidMaterialRec::Load)(&t.db, nullptr, "test", 1);
    }
    inline void NativeLoad(TypeTable& t) { wxl_db2::native::WowClientDB_Common_LiquidTypeRec_Load(&t.db, nullptr, "test", 1); }
    inline void NativeLoad(MaterialTable& t) { wxl_db2::native::WowClientDB_Common_LiquidMaterialRec_Load(&t.db, nullptr, "test", 1); }

    /// Wow.exe's own GetRecord on a table (called on its IDatabase part, as the client calls it).
    inline const void* WowGetRecord(TypeTable& t, int32_t id)
    {
        auto* part = static_cast<wxl_db2::client::IDatabase_LiquidTypeRec*>(&t.db);
        return reinterpret_cast<off::WowClientDB_LiquidTypeRec::GetRecordFn>(off::WowClientDB_LiquidTypeRec::GetRecord)(part, nullptr, id);
    }

    /// The string fields of a record type: compared as offsets into each table's string block.
    template <class Rec>
    bool IsString(size_t at);
    template <>
    inline bool IsString<wxl_db2::client::LiquidTypeRec>(size_t at)
    {
        return at == offsetof(wxl_db2::client::LiquidTypeRec, m_name) ||
               (at >= offsetof(wxl_db2::client::LiquidTypeRec, m_texture) && at < offsetof(wxl_db2::client::LiquidTypeRec, m_color));
    }
    template <>
    inline bool IsString<wxl_db2::client::LiquidMaterialRec>(size_t) { return false; }

    /// Two loads of one file the same: state, every record (strings at the same offsets), the index, `strings` bytes.
    template <class T>
    bool Same(const T& a, const T& b, size_t stringBytes, std::string& why)
    {
        using Rec = std::remove_pointer_t<decltype(a.db.m_records)>;
        if (a.db.m_loaded != b.db.m_loaded || a.db.m_numRecords != b.db.m_numRecords || a.db.m_minID != b.db.m_minID ||
            a.db.m_maxID != b.db.m_maxID)
            return why = "table state differs", false;
        if (!a.db.m_loaded)
            return true;
        if (std::memcmp(a.db.m_strings, b.db.m_strings, stringBytes))
            return why = "string blocks differ", false;
        for (int32_t r = 0; r < a.db.m_numRecords; ++r)
        {
            const auto* x = reinterpret_cast<const uint8_t*>(&a.db.m_records[r]);
            const auto* y = reinterpret_cast<const uint8_t*>(&b.db.m_records[r]);
            for (size_t at = 0; at < sizeof(Rec); at += 4)
            {
                uint32_t u, v;
                std::memcpy(&u, x + at, 4), std::memcpy(&v, y + at, 4);
                if (IsString<Rec>(at))
                    u -= static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a.db.m_strings)),
                    v -= static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.db.m_strings));
                if (u != v)
                    return why = "record " + std::to_string(r) + " differs at +" + std::to_string(at), false;
            }
        }
        for (int32_t i = 0; i <= a.db.m_maxID - a.db.m_minID; ++i)
        {
            const auto ia = a.db.m_recordsById[i] ? a.db.m_recordsById[i] - a.db.m_records : -1;
            const auto ib = b.db.m_recordsById[i] ? b.db.m_recordsById[i] - b.db.m_records : -1;
            if (ia != ib)
                return why = "index differs at id " + std::to_string(a.db.m_minID + i), false;
        }
        return true;
    }

    /// The client's own rows of `stock` (Wow.exe's load of the .dbc alone) kept in `t` as Wow.exe loaded them: the
    /// first records the same (strings at the same offsets), the string block's first bytes, each id's record.
    template <class T>
    bool SameStock(const T& stock, const T& t, size_t stringBytes, std::string& why)
    {
        using Rec = std::remove_pointer_t<decltype(t.db.m_records)>;
        const auto& a = stock.db;
        const auto& b = t.db;
        if (!a.m_loaded || !b.m_loaded || b.m_numRecords < a.m_numRecords || b.m_minID > a.m_minID || b.m_maxID < a.m_maxID)
            return why = "table state", false;
        if (std::memcmp(a.m_strings, b.m_strings, stringBytes))
            return why = "the client's string bytes", false;
        for (int32_t r = 0; r < a.m_numRecords; ++r)
            for (size_t at = 0; at < sizeof(Rec); at += 4)
            {
                uint32_t u, v;
                std::memcpy(&u, reinterpret_cast<const uint8_t*>(&a.m_records[r]) + at, 4);
                std::memcpy(&v, reinterpret_cast<const uint8_t*>(&b.m_records[r]) + at, 4);
                if (IsString<Rec>(at))
                    u -= static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a.m_strings)),
                    v -= static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.m_strings));
                if (u != v)
                    return why = "record " + std::to_string(r) + " at +" + std::to_string(at), false;
            }
        for (int32_t id = a.m_minID; id <= a.m_maxID; ++id)
        {
            // An id the .dbc lacks may hold an added row; each id it holds finds the same record.
            const auto* x = a.m_recordsById[id - a.m_minID];
            const auto* y = b.m_recordsById[id - b.m_minID];
            if (x && (!y || x - a.m_records != y - b.m_records))
                return why = "the index at id " + std::to_string(id), false;
        }
        return true;
    }

    /// The string block size a .dbc declares.
    inline uint32_t DbcStrings(const std::vector<uint8_t>& dbc)
    {
        uint32_t s = 0;
        if (dbc.size() >= 20)
            std::memcpy(&s, dbc.data() + 16, 4);
        return s;
    }
}
