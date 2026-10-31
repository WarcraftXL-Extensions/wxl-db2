// SPDX-License-Identifier: GPL-3.0-or-later
// WowClientDB_Common<LiquidMaterialRec>::Load with the table filled from a retail DB2 when the archives hold one (tables/LiquidTables).

// baseline: gen/WowClientDB_Common_LiquidMaterialRec_Load.gen.cpp 0xd6416fe1cba2544a

#include "gen/Types.gen.hpp"
#include "tables/LiquidTables.hpp"

#include <new>
#include <typeinfo>
#include "wxl/offsets/Blizzard.hpp"
#include "wxl/offsets/LiquidMaterialRec.hpp"
#include "wxl/offsets/SFile.hpp"
#include "wxl/offsets/free/S.hpp"

namespace wxl_db2::native
{
    using namespace wxl_db2::gen;

    namespace
    {
        namespace stock
        {
            inline const auto DebugLog = reinterpret_cast<void(__cdecl*)(const char *, ...)>(::wxl::offsets::DebugLog);
            inline const auto LiquidMaterialRec_GetFilename = reinterpret_cast<const char *(__cdecl*)()>(::wxl::offsets::LiquidMaterialRec::GetFilename);
            inline const auto SFile_OpenEx = reinterpret_cast<int32_t(__stdcall*)(SArchive *, const char *, uint32_t, SFileImpl **)>(::wxl::offsets::SFile::OpenEx);
            inline const auto SErrDisplayAppFatalCustom = reinterpret_cast<void(__cdecl*)(uint32_t, const char *, ...)>(::wxl::offsets::SErrDisplayAppFatalCustom);
            inline const auto SFileReadFile = reinterpret_cast<int32_t(__stdcall*)(SFileImpl *, void *, uint32_t, uint32_t *, SOVERLAPPED *, uint32_t)>(::wxl::offsets::SFileReadFile);
            inline const auto SFileCloseFile = reinterpret_cast<int32_t(__stdcall*)(SFileImpl *)>(::wxl::offsets::SFileCloseFile);
            inline const auto SMemAlloc = reinterpret_cast<void *(__stdcall*)(size_t, const char *, int32_t, uint32_t)>(::wxl::offsets::SMemAlloc);
            inline const auto SErrDisplayAppFatal = reinterpret_cast<void(__cdecl*)(const char *, ...)>(::wxl::offsets::SErrDisplayAppFatal);
        }
    }

    // WowClientDB_Common::Load, Wow.exe 0x00647700 (thiscall).
    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(WowClientDB_Common_LiquidMaterialRec* self, void* /* edx */, const char * file, int32_t line)
    {
        using T [[maybe_unused]] = LiquidMaterialRec;
        if (self->m_loaded) {
            stock::DebugLog("%s already loaded! Aborting to prevent memory leak!", stock::LiquidMaterialRec_GetFilename());
            return;
        }

        // The client's own file loads as it reads it and a retail table adds the ids it lacks; without the file, the
        // retail table alone fills the client's table.
        const bool own = ::wxl_db2::tables::FileExists(stock::LiquidMaterialRec_GetFilename());
        if (!own && ::wxl_db2::tables::LoadLiquidMaterial(self, file, line))
            return;

        SFileImpl* f;

        if (!stock::SFile_OpenEx(nullptr, stock::LiquidMaterialRec_GetFilename(), 0x20000, &f)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to open %s", stock::LiquidMaterialRec_GetFilename());
        }

        uint32_t signature;

        if (!stock::SFileReadFile(f, &signature, sizeof(signature), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read signature from %s", stock::LiquidMaterialRec_GetFilename());
        }

        if (signature != 'CBDW') {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Invalid signature 0x%x from %s", signature, stock::LiquidMaterialRec_GetFilename());
        }

        if (!stock::SFileReadFile(f, &self->m_numRecords, sizeof(self->m_numRecords), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read record count from %s", stock::LiquidMaterialRec_GetFilename());
        }

        if (!self->m_numRecords) {
            stock::SFileCloseFile(f);
            ::wxl_db2::tables::AddLiquidMaterial(self, file, line, 0);
            return;
        }

        int32_t numColumns;

        if (!stock::SFileReadFile(f, &numColumns, sizeof(numColumns), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read column count from %s", stock::LiquidMaterialRec_GetFilename());
        }

        if (numColumns != 3) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong number of columns (found %i, expected %i)", stock::LiquidMaterialRec_GetFilename(), numColumns, 3);
        }

        int32_t rowSize;

        if (!stock::SFileReadFile(f, &rowSize, sizeof(rowSize), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read row size from %s", stock::LiquidMaterialRec_GetFilename());
        }

        if (rowSize != 12) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "%s has wrong row size (found %i, expected %i)", stock::LiquidMaterialRec_GetFilename(), rowSize, 12);
        }

        uint32_t stringSize;

        if (!stock::SFileReadFile(f, &stringSize, sizeof(stringSize), nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatalCustom(0x85100079, "Unable to read string size from %s", stock::LiquidMaterialRec_GetFilename());
        }

        char* strings = static_cast<char*>(stock::SMemAlloc(stringSize, file, line, 0));
        self->m_strings = strings;
        self->m_maxID = 0;
        self->m_minID = 0xFFFFFFF;

        [&](void* wxl_o) { return reinterpret_cast<void(__fastcall*)(void*, void*, SFileImpl *, const char *, int32_t)>((*reinterpret_cast<void* const* const*>(wxl_o))[3])(wxl_o, nullptr, f, file, line); }(self);

        if (!stock::SFileReadFile(f, strings, stringSize, nullptr, nullptr, 0)) {
            stock::SErrDisplayAppFatal("%s: Cannot read string table", stock::LiquidMaterialRec_GetFilename());
        }

        stock::SFileCloseFile(f);
        self->m_loaded = 1;
        ::wxl_db2::tables::AddLiquidMaterial(self, file, line, stringSize);
    }
}
