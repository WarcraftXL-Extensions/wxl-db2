// SPDX-License-Identifier: GPL-3.0-or-later
// What the light stock tests share: the client's three tables laid by hand as its own load leaves them, and the retail
// light files made up for them (the catalogue's own field order, written as WDC5, served through the client's file layer).

#pragma once

#include "LiquidFixture.hpp"
#include "Wdc5Writer.hpp"
#include "catalog/gen/Light.gen.hpp"
#include "catalog/gen/LightParams.gen.hpp"
#include "catalog/gen/LightSkybox.gen.hpp"
#include "catalog/gen/ZoneLight.gen.hpp"
#include "catalog/gen/ZoneLightPoint.gen.hpp"
#include "tables/LightTables.hpp"
#include "tables/TableTexts.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace test::light
{
    using namespace wxl_db2::client;
    namespace tables = wxl_db2::tables;
    namespace catalog = wxl_db2::catalog;
    using tables::LightTable;
    using test::wdc5w::Row;

    template <class Rec>
    using Db = test::Table<WowClientDB_Light<Rec>>;

    /// The client's three tables, empty as its static constructors leave them.
    struct Client
    {
        Db<LightRec> light{0};
        Db<LightParamsRec> params{0};
        Db<LightSkyboxRec> skybox{0};
    };

    inline bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
    inline float F(uint32_t v) { return std::bit_cast<float>(v); }
    inline uint32_t U(float f) { return std::bit_cast<uint32_t>(f); }

    inline bool Bytes(uintptr_t at, const std::vector<uint8_t>& want)
    {
        return std::memcmp(reinterpret_cast<const void*>(at), want.data(), want.size()) == 0;
    }

    /// `rows` as the client's own load leaves a table: one block of records, the index by id, the string block (a skybox's
    /// name holds its offset in `strings` until then).
    template <class Rec>
    inline void Fill(Db<Rec>& t, const std::vector<Rec>& rows, const std::string& strings = std::string(1, '\0'))
    {
        if (rows.empty())
            return;
        auto& d = t.db;
        d.m_records = static_cast<Rec*>(files::Alloc(sizeof(Rec) * rows.size(), "client", 0, 0));
        std::memcpy(d.m_records, rows.data(), sizeof(Rec) * rows.size());
        int32_t lowest = 0xFFFFFFF, highest = 0;
        for (const Rec& r : rows)
            lowest = std::min(lowest, r.m_id), highest = std::max(highest, r.m_id);
        const size_t slots = size_t(highest - lowest) + 1;
        d.m_recordsById = static_cast<Rec**>(files::Alloc(sizeof(Rec*) * slots, "client", 0, 0));
        std::fill(d.m_recordsById, d.m_recordsById + slots, nullptr);
        for (size_t i = 0; i < rows.size(); ++i)
            d.m_recordsById[d.m_records[i].m_id - lowest] = &d.m_records[i];
        // A .dbc's string block ends with the last name's terminator: the copy keeps it.
        auto* block = static_cast<char*>(files::Alloc(strings.size() + 1, "client", 0, 0));
        std::memcpy(block, strings.c_str(), strings.size() + 1);
        d.m_strings = block;
        if constexpr (std::is_same_v<Rec, LightSkyboxRec>)
            for (size_t i = 0; i < rows.size(); ++i)
                d.m_records[i].m_name = block + reinterpret_cast<uintptr_t>(rows[i].m_name);
        d.m_loaded = 1;
        d.m_numRecords = static_cast<int32_t>(rows.size());
        d.m_minID = lowest;
        d.m_maxID = highest;
    }

    template <class D>
    auto At(const D& d, int32_t id) -> decltype(d.m_records)
    {
        return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    inline LightRec LightOf(int32_t id, int32_t map, float x, float y, float z, int32_t clear)
    {
        LightRec r{};
        r.m_id = id;
        r.m_continentID = map;
        r.m_gameCoords[0] = x, r.m_gameCoords[1] = y, r.m_gameCoords[2] = z;
        r.m_gameFalloff[0] = 5.0f, r.m_gameFalloff[1] = 6.0f;
        r.m_lightParamsID[0] = clear;
        return r;
    }

    inline LightParamsRec ParamsOf(int32_t id, float glow)
    {
        LightParamsRec r{};
        r.m_id = id;
        r.m_glow = glow;
        return r;
    }

    /// The made-up retail files, by the catalogue's own field order and shapes.
    inline size_t Total(const wxl_db2::Definition& d)
    {
        size_t n = 0;
        for (const wxl_db2::Field& f : d.fields)
            n += f.elements;
        return n;
    }

    inline size_t Flat(const wxl_db2::Definition& d, std::string_view name)
    {
        size_t at = 0;
        for (const wxl_db2::Field& f : d.fields)
        {
            if (f.name == name)
                return at;
            at += f.elements;
        }
        return 0;
    }

    inline void Serve(const char* file, uint32_t layout, const wxl_db2::Definition& d, std::vector<Row> rows)
    {
        std::vector<uint16_t> shapes;
        for (const wxl_db2::Field& f : d.fields)
            shapes.push_back(f.elements);
        test::wdc5w::Section section;
        section.rows = std::move(rows);
        files::g_files[file] = test::wdc5w::Write(layout, shapes, std::vector<uint8_t>(shapes.size(), 32), {section});
    }

    inline Row RetailLight(uint32_t id, uint32_t map, float x, float y, float z, uint32_t clear)
    {
        const auto& d = catalog::kLightDefinition;
        Row r;
        r.id = id;
        r.values.assign(Total(d), 0);
        r.values[Flat(d, "GameCoords")] = U(x), r.values[Flat(d, "GameCoords") + 1] = U(y), r.values[Flat(d, "GameCoords") + 2] = U(z);
        r.values[Flat(d, "GameFalloffStart")] = U(100.0f);
        r.values[Flat(d, "GameFalloffEnd")] = U(120.0f);
        r.values[Flat(d, "ContinentID")] = map;
        r.values[Flat(d, "LightParamsID")] = clear;
        r.values[Flat(d, "LightParamsID") + 1] = 9;
        r.values[Flat(d, "LightParamsID") + 4] = 3;
        return r;
    }

    inline Row RetailParams(uint32_t id, uint32_t highlight, uint32_t skybox, uint32_t cloud, float glow)
    {
        const auto& d = catalog::kLightParamsDefinition;
        Row r;
        r.id = id;
        r.values.assign(Total(d), 0);
        r.values[Flat(d, "HighlightSky")] = highlight;
        r.values[Flat(d, "LightSkyboxID")] = skybox;
        r.values[Flat(d, "CloudTypeID")] = cloud;
        r.values[Flat(d, "Glow")] = U(glow);
        r.values[Flat(d, "WaterShallowAlpha")] = U(0.5f);
        r.values[Flat(d, "WaterDeepAlpha")] = U(0.2f);
        r.values[Flat(d, "OceanShallowAlpha")] = U(0.3f);
        r.values[Flat(d, "OceanDeepAlpha")] = U(0.25f);
        r.values[Flat(d, "Flags")] = 256;
        return r;
    }

    inline Row RetailSkybox(uint32_t id, const char* name, uint32_t flags, uint32_t fdid)
    {
        Row r;
        r.id = id;
        r.values = {0, flags, fdid, 0};
        r.texts[0] = name;
        return r;
    }

    inline const char* NameOf(uint32_t id)
    {
        return id == 2000001 ? "environments\\stars\\8xp_siegeofboralus_sky.m2" : nullptr;
    }

    /// The real files' part (tests/LightStockExport.cpp): `root` holds DBFilesClient\ with the retail tables, `stockDir` the
    /// client's .dbc files, `oldDir` (may be empty) the converted ones.
    void ExportRows(const char* root, const char* stockDir, const char* oldDir);
}
