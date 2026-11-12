// SPDX-License-Identifier: GPL-3.0-or-later
// WowClientDB_Common<ChrRacesRec>::Load (Wow.exe 0x0063AB00, binana WowClientDB__ChrRacesRec__Load; reached through
// its table's vtable, 0x00A274CC) with the retail races the client's file lacks (tables/RaceTables). The display
// tables' template (native/DisplayTableLoads.cpp), its shape ChrRaces': 69 columns (`cmp eax, 0x45` at +0x12D), rows of
// 0x114 bytes in the file (`cmp eax, 0x114` at +0x181); its errors the same SErrDisplayAppFatalCustom (0x00772A80).
// Once its races are joined, CharBaseInfo takes the retail classes of those its file has no row for
// (tables/RaceClassTables): CharBaseInfo and ChrClasses load before ChrRaces (StaticDBLoadAll 0x006337D0).

// baseline: gen/WowClientDB_Common_GroundEffectTextureRec_Load.gen.cpp 0x00b196e0c408d347

#include "gen/Types.gen.hpp"
#include "native/Natives.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceTables.hpp"

#include "wxl/offsets/Blizzard.hpp"
#include "wxl/offsets/ChrRacesRec.hpp"
#include "wxl/offsets/SFile.hpp"
#include "wxl/offsets/free/G.hpp"
#include "wxl/offsets/free/S.hpp"

namespace wxl_db2::native
{
    using namespace wxl_db2::gen;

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
            inline const auto GetFilename = reinterpret_cast<const char *(__cdecl*)()>(off::ChrRacesRec::GetFilename);
        }

        constexpr int32_t kColumns = 69;
        constexpr int32_t kRowSize = 0x114;

        /// ChrRaces is in: its retail races, then their classes when `self` is the client's own table (a harness
        /// loads a table of its own and joins the classes itself).
        void Joined(WowClientDB_Base* self, const char* file, int32_t line, uint32_t stringBytes)
        {
            ::wxl_db2::tables::JoinRaceTable(self, file, line, stringBytes);
            if (reinterpret_cast<uintptr_t>(self) == off::g_chrRacesDB)
                ::wxl_db2::tables::JoinRaceClassTable(reinterpret_cast<void*>(off::g_charBaseInfoDB), self,
                                                      reinterpret_cast<const void*>(off::g_chrClassesDB), file, line);
        }
    }

    void __fastcall WowClientDB_Common_ChrRacesRec_Load(WowClientDB_Base* self, void*, const char* file, int32_t line)
    {
        if (self->m_loaded) {
            stock::DebugLog("%s already loaded! Aborting to prevent memory leak!", stock::GetFilename());
            return;
        }

        SFileImpl* f;

        if (!stock::SFile_OpenEx(nullptr, stock::GetFilename(), 0x20000, &f)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to open %s", stock::GetFilename());
        }

        uint32_t signature;

        if (!stock::SFileReadFile(f, &signature, sizeof(signature), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read signature from %s", stock::GetFilename());
        }

        if (signature != 'CBDW') {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Invalid signature 0x%x from %s", signature, stock::GetFilename());
        }

        if (!stock::SFileReadFile(f, &self->m_numRecords, sizeof(self->m_numRecords), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read record count from %s", stock::GetFilename());
        }

        if (!self->m_numRecords) {
            stock::SFileCloseFile(f);
            Joined(self, file, line, 0);
            return;
        }

        int32_t numColumns;

        if (!stock::SFileReadFile(f, &numColumns, sizeof(numColumns), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read column count from %s", stock::GetFilename());
        }

        if (numColumns != kColumns) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong number of columns (found %i, expected %i)", stock::GetFilename(), numColumns, kColumns);
        }

        int32_t rowSize;

        if (!stock::SFileReadFile(f, &rowSize, sizeof(rowSize), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read row size from %s", stock::GetFilename());
        }

        if (rowSize != kRowSize) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong row size (found %i, expected %i)", stock::GetFilename(), rowSize, kRowSize);
        }

        uint32_t stringSize;

        if (!stock::SFileReadFile(f, &stringSize, sizeof(stringSize), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read string size from %s", stock::GetFilename());
        }

        char* strings = static_cast<char*>(stock::SMemAlloc(stringSize, file, line, 0));
        self->m_strings = strings;
        self->m_maxID = 0;
        self->m_minID = 0xFFFFFFF;

        [&](void* wxl_o) { return reinterpret_cast<void(__fastcall*)(void*, void*, SFileImpl *, const char *, int32_t)>((*reinterpret_cast<void* const* const*>(wxl_o))[3])(wxl_o, nullptr, f, file, line); }(self);

        if (!stock::SFileReadFile(f, strings, stringSize, nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatal("%s: Cannot read string table", stock::GetFilename());
        }

        stock::SFileCloseFile(f);
        self->m_loaded = 1;
        Joined(self, file, line, stringSize);
    }
}
