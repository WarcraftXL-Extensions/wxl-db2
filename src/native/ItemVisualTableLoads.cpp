// SPDX-License-Identifier: GPL-3.0-or-later
// WowClientDB_Common<T>::Load of the weapon enchantment visual tables, then the retail rows joined
// (tables/ItemVisualTables). One template for the three: Wow.exe instantiates the same function for each
// (ItemVisualEffects 0x00646460, ItemVisuals 0x006466B0, SpellItemEnchantment 0x0064F8F0), only the record's file name,
// column count and row size differ (checked in each: `cmp eax, <columns>` at +0x12D, `cmp eax, <row size>` at +0x181:
// 2 / 8, 6 / 0x18, 0x26 / 0x98; the bytes match SpellVisual's 0x006519A0 but for the call targets, the constants and
// the short form of `cmp eax, imm8` below 0x80). The copy below is the spell visual tables' (SpellVisualTableLoads.cpp).
// All three load in StaticDBLoadAll (ClientDBInitialize, WowClientInit 0x0040414B), ItemVisualEffects then ItemVisuals
// then, later, SpellItemEnchantment (DBClient.cpp, the recompiled client).

// baseline: gen/WowClientDB_Common_GroundEffectTextureRec_Load.gen.cpp 0x00b196e0c408d347

#include "gen/Types.gen.hpp"
#include "native/Natives.hpp"
#include "tables/ItemVisualTables.hpp"

#include "wxl/offsets/Blizzard.hpp"
#include "wxl/offsets/SFile.hpp"
#include "wxl/offsets/ItemVisualEffectsRec.hpp"
#include "wxl/offsets/ItemVisualsRec.hpp"
#include "wxl/offsets/SpellItemEnchantmentRec.hpp"
#include "wxl/offsets/free/S.hpp"

namespace wxl_db2::native
{
    using namespace wxl_db2::gen;
    using tables::ItemVisualTable;

    namespace
    {
        namespace off = ::wxl::offsets;

        namespace stock
        {
            inline const auto DebugLog = reinterpret_cast<void(__cdecl*)(const char *, ...)>(off::DebugLog);
            inline const auto SFile_OpenEx = reinterpret_cast<int32_t(__stdcall*)(SArchive *, const char *, uint32_t, SFileImpl **)>(off::SFile::OpenEx);
            inline const auto SErrDisplayAppFatalCustom = reinterpret_cast<void(__cdecl*)(uint32_t, const char *, ...)>(off::SErrDisplayAppFatalCustom);
            inline const auto SFileReadFile = reinterpret_cast<int32_t(__stdcall*)(SFileImpl *, void *, uint32_t, uint32_t *, SOVERLAPPED *, uint32_t)>(off::SFileReadFile);
            inline const auto SFileCloseFile = reinterpret_cast<int32_t(__stdcall*)(SFileImpl *)>(off::SFileCloseFile);
            inline const auto SMemAlloc = reinterpret_cast<void *(__stdcall*)(size_t, const char *, int32_t, uint32_t)>(off::SMemAlloc);
            inline const auto SErrDisplayAppFatal = reinterpret_cast<void(__cdecl*)(const char *, ...)>(off::SErrDisplayAppFatal);
        }

        /// What differs between the instantiations: the record's GetFilename, its columns and row size.
        struct Shape
        {
            uintptr_t getFilename;
            int32_t columns;
            int32_t rowSize;
        };

        constexpr Shape kShapes[] = {
            {off::ItemVisualEffectsRec::GetFilename, 2, 0x8},
            {off::ItemVisualsRec::GetFilename, 6, 0x18},
            {off::SpellItemEnchantmentRec::GetFilename, 0x26, 0x98},
        };

        // WowClientDB_Common::Load (thiscall), the spell visual tables' copy with the shape of `table`.
        void Load(ItemVisualTable table, WowClientDB_Base* self, const char * file, int32_t line)
        {
            const Shape& shape = kShapes[static_cast<size_t>(table)];
            const auto GetFilename = reinterpret_cast<const char *(__cdecl*)()>(shape.getFilename);
            if (self->m_loaded) {
                stock::DebugLog("%s already loaded! Aborting to prevent memory leak!", GetFilename());
                return;
            }

            // The client's own file loads as it reads it and the retail rows join it; without the file, the retail
            // rows alone fill the client's table.
            if (!::wxl_db2::tables::FileExists(GetFilename())) {
                ::wxl_db2::tables::JoinItemVisualTable(table, self, file, line, 0);
                return;
            }

            SFileImpl* f;

            if (!stock::SFile_OpenEx(nullptr, GetFilename(), 0x20000, &f)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to open %s", GetFilename());
            }

            uint32_t signature;

            if (!stock::SFileReadFile(f, &signature, sizeof(signature), nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read signature from %s", GetFilename());
            }

            if (signature != 'CBDW') {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Invalid signature 0x%x from %s", signature, GetFilename());
            }

            if (!stock::SFileReadFile(f, &self->m_numRecords, sizeof(self->m_numRecords), nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read record count from %s", GetFilename());
            }

            if (!self->m_numRecords) {
                stock::SFileCloseFile(f);
                ::wxl_db2::tables::JoinItemVisualTable(table, self, file, line, 0);
                return;
            }

            int32_t numColumns;

            if (!stock::SFileReadFile(f, &numColumns, sizeof(numColumns), nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read column count from %s", GetFilename());
            }

            if (numColumns != shape.columns) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong number of columns (found %i, expected %i)", GetFilename(), numColumns, shape.columns);
            }

            int32_t rowSize;

            if (!stock::SFileReadFile(f, &rowSize, sizeof(rowSize), nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read row size from %s", GetFilename());
            }

            if (rowSize != shape.rowSize) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong row size (found %i, expected %i)", GetFilename(), rowSize, shape.rowSize);
            }

            uint32_t stringSize;

            if (!stock::SFileReadFile(f, &stringSize, sizeof(stringSize), nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read string size from %s", GetFilename());
            }

            char* strings = static_cast<char*>(stock::SMemAlloc(stringSize, file, line, 0));
            self->m_strings = strings;
            self->m_maxID = 0;
            self->m_minID = 0xFFFFFFF;

            [&](void* wxl_o) { return reinterpret_cast<void(__fastcall*)(void*, void*, SFileImpl *, const char *, int32_t)>((*reinterpret_cast<void* const* const*>(wxl_o))[3])(wxl_o, nullptr, f, file, line); }(self);

            if (!stock::SFileReadFile(f, strings, stringSize, nullptr, nullptr, 0)) {
                stock::SErrDisplayAppFatal("%s: Cannot read string table", GetFilename());
            }

            stock::SFileCloseFile(f);
            self->m_loaded = 1;
            ::wxl_db2::tables::JoinItemVisualTable(table, self, file, line, stringSize);
        }
    }

    void __fastcall WowClientDB_Common_ItemVisualEffectsRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                int32_t line)
    {
        Load(ItemVisualTable::ItemVisualEffects, self, file, line);
    }

    void __fastcall WowClientDB_Common_ItemVisualsRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        Load(ItemVisualTable::ItemVisuals, self, file, line);
    }

    void __fastcall WowClientDB_Common_SpellItemEnchantmentRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                   int32_t line)
    {
        Load(ItemVisualTable::SpellItemEnchantment, self, file, line);
    }
}
