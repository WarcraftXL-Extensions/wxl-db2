// SPDX-License-Identifier: GPL-3.0-or-later
// The ground effect tables' tests on the stock image: their table objects, Wow.exe's own loads and the native ones.

#pragma once

#include "LiquidFixture.hpp"
#include "tables/GroundEffectTables.hpp"

namespace test
{
    template <>
    inline bool IsString<wxl_db2::client::GroundEffectTextureRec>(size_t) { return false; }
    template <>
    inline bool IsString<wxl_db2::client::GroundEffectDoodadRec>(size_t at)
    {
        return at == offsetof(wxl_db2::client::GroundEffectDoodadRec, m_doodadpath);
    }

    using TextureTable = Table<wxl_db2::client::WowClientDB_GroundEffectTextureRec>;
    using DoodadTable = Table<wxl_db2::client::WowClientDB_GroundEffectDoodadRec>;

    inline TextureTable* NewTexture() { return new TextureTable(off::WowClientDB_GroundEffectTextureRec::LoadRecords); }
    inline DoodadTable* NewDoodad() { return new DoodadTable(off::WowClientDB_GroundEffectDoodadRec::LoadRecords); }

    inline void WowLoad(TextureTable& t)
    {
        reinterpret_cast<off::WowClientDB_Common_GroundEffectTextureRec::LoadFn>(
            off::WowClientDB_Common_GroundEffectTextureRec::Load)(&t.db, nullptr, "test", 1);
    }
    inline void WowLoad(DoodadTable& t)
    {
        reinterpret_cast<off::WowClientDB_Common_GroundEffectDoodadRec::LoadFn>(
            off::WowClientDB_Common_GroundEffectDoodadRec::Load)(&t.db, nullptr, "test", 1);
    }
    inline void NativeLoad(TextureTable& t)
    {
        wxl_db2::native::WowClientDB_Common_GroundEffectTextureRec_Load(&t.db, nullptr, "test", 1);
    }
    inline void NativeLoad(DoodadTable& t)
    {
        wxl_db2::native::WowClientDB_Common_GroundEffectDoodadRec_Load(&t.db, nullptr, "test", 1);
    }

    template <class Db>
    auto Rec(const Db& d, int32_t id) -> decltype(d.m_records)
    {
        return id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    /// The largest copy of a stock .dbc of `columns` whose name holds `named` in WXL_DB2_GROUND_DBC.
    std::vector<uint8_t> GroundDbc(uint32_t columns, const char* named);
}
