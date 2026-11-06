// SPDX-License-Identifier: GPL-3.0-or-later
// WowClientDB_Common<T>::Load of the display tables and Emotes with the retail DB2 rows the client's files lack
// (tables/DisplayTables). One template for the five: Wow.exe instantiates the same function for each
// (CreatureDisplayInfo 0x0063B450, CreatureDisplayInfoExtra 0x0063B200, CreatureModelData 0x0063B8F0,
// GameObjectDisplayInfo 0x0063FE70, Emotes 0x0063E050), only the record's file name, column count and row size differ
// (checked in each: `cmp eax, <columns>` at +0x12D, `cmp eax, <row size>` at +0x181: 16 / 0x40, 21 / 0x54, 28 / 0x70,
// 19 / 0x4C, 7 / 0x1C). The copy below is the ground effect one's.

// baseline: gen/WowClientDB_Common_GroundEffectTextureRec_Load.gen.cpp 0x00b196e0c408d347

#include "gen/Types.gen.hpp"
#include "native/Natives.hpp"
#include "tables/DisplayTables.hpp"

#include "wxl/offsets/Blizzard.hpp"
#include "wxl/offsets/CreatureDisplayInfoExtraRec.hpp"
#include "wxl/offsets/CreatureDisplayInfoRec.hpp"
#include "wxl/offsets/CreatureModelDataRec.hpp"
#include "wxl/offsets/EmotesRec.hpp"
#include "wxl/offsets/GameObjectDisplayInfoRec.hpp"
#include "wxl/offsets/SFile.hpp"
#include "wxl/offsets/free/S.hpp"

namespace wxl_db2::native
{
    using namespace wxl_db2::gen;
    using tables::DisplayTable;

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
            {off::CreatureDisplayInfoRec::GetFilename, 16, 0x40},
            {off::CreatureDisplayInfoExtraRec::GetFilename, 21, 0x54},
            {off::CreatureModelDataRec::GetFilename, 28, 0x70},
            {off::GameObjectDisplayInfoRec::GetFilename, 19, 0x4C},
            {off::EmotesRec::GetFilename, 7, 0x1C},
        };

        bool Displays(DisplayTable t)
        {
            return t == DisplayTable::CreatureDisplayInfo || t == DisplayTable::CreatureDisplayInfoExtra ||
                   t == DisplayTable::CreatureModelData;
        }

        // WowClientDB_Common::Load (thiscall), the ground effect copy with the shape of `table`.
        void Load(DisplayTable table, WowClientDB_Base* self, const char * file, int32_t line)
        {
            const Shape& shape = kShapes[static_cast<size_t>(table)];
            const auto GetFilename = reinterpret_cast<const char *(__cdecl*)()>(shape.getFilename);
            if (self->m_loaded) {
                stock::DebugLog("%s already loaded! Aborting to prevent memory leak!", GetFilename());
                return;
            }

            // The client's own file loads as it reads it and a retail table adds the ids it lacks; without the file, the
            // retail table alone fills the client's table.
            const bool own = ::wxl_db2::tables::FileExists(GetFilename());
            if (!own && ::wxl_db2::tables::LoadDisplayTableAlone(table, self, file, line))
                return;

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
                ::wxl_db2::tables::AddDisplayTable(table, self, file, line, 0);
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
            ::wxl_db2::tables::AddDisplayTable(table, self, file, line, stringSize);
        }

        void LoadAndCheck(DisplayTable table, WowClientDB_Base* self, const char* file, int32_t line)
        {
            Load(table, self, file, line);
            if (Displays(table))
                ::wxl_db2::tables::CheckClientDisplays();
        }
    }

    void __fastcall WowClientDB_Common_CreatureDisplayInfoRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        LoadAndCheck(DisplayTable::CreatureDisplayInfo, self, file, line);
    }

    void __fastcall WowClientDB_Common_CreatureDisplayInfoExtraRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                       int32_t line)
    {
        LoadAndCheck(DisplayTable::CreatureDisplayInfoExtra, self, file, line);
    }

    void __fastcall WowClientDB_Common_CreatureModelDataRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        LoadAndCheck(DisplayTable::CreatureModelData, self, file, line);
    }

    void __fastcall WowClientDB_Common_GameObjectDisplayInfoRec_Load(WowClientDB_Base* self, void*, const char* file,
                                                                    int32_t line)
    {
        LoadAndCheck(DisplayTable::GameObjectDisplayInfo, self, file, line);
    }

    void __fastcall WowClientDB_Common_EmotesRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        LoadAndCheck(DisplayTable::Emotes, self, file, line);
    }
}

namespace wxl_db2::tables
{
    void LoadDisplayTable(DisplayTable table, void* db, const char* file, int32_t line)
    {
        native::Load(table, static_cast<gen::WowClientDB_Base*>(db), file, line);
    }
}
