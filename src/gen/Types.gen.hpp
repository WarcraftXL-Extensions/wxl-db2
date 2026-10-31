// SPDX-License-Identifier: GPL-3.0-or-later
// The client's types the generated functions name. Generated: do not edit. Held to Wow.exe 12340 by tests/stock.

#pragma once

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
namespace wxl_db2::gen
{
    namespace Blizzard::File
    {
        struct StreamRecord;
    }

    struct GroundEffectDoodadRec;

    struct GroundEffectTextureRec;

    struct IDatabase_GroundEffectDoodadRec;

    struct IDatabase_GroundEffectTextureRec;

    struct IDatabase_LiquidMaterialRec;

    struct IDatabase_LiquidTypeRec;

    struct IOMpqUnit;

    struct LiquidMaterialRec;

    struct LiquidTypeRec;

    struct SArchive;

    struct SEvent;

    struct SFileImpl;

    struct SFileLock;

    struct SOVERLAPPED;

    namespace System_SFile
    {
        struct ARCHIVEREC;
    }

    struct WowClientDB_GroundEffectDoodadRec;

    struct WowClientDB_GroundEffectTextureRec;

    struct WowClientDB_LiquidMaterialRec;

    struct WowClientDB_LiquidTypeRec;

    struct WowClientDB_Base;

    struct WowClientDB_Common_GroundEffectDoodadRec;

    struct WowClientDB_Common_GroundEffectTextureRec;

    struct WowClientDB_Common_LiquidMaterialRec;

    struct WowClientDB_Common_LiquidTypeRec;

    struct GroundEffectDoodadRec
    {
        int32_t m_id; // 0x000
        const char * m_doodadpath; // 0x004
        int32_t m_flags; // 0x008
    };

    struct GroundEffectTextureRec
    {
        int32_t m_id; // 0x000
        int32_t m_doodadID[4]; // 0x004
        int32_t m_doodadWeight[4]; // 0x014
        int32_t m_density; // 0x024
        int32_t m_sound; // 0x028
    };

    struct IDatabase_GroundEffectDoodadRec
    {
        void* const* vftable; // 0x000
    };

    struct IDatabase_GroundEffectTextureRec
    {
        void* const* vftable; // 0x000
    };

    struct IDatabase_LiquidMaterialRec
    {
        void* const* vftable; // 0x000
    };

    struct IDatabase_LiquidTypeRec
    {
        void* const* vftable; // 0x000
    };

    struct LiquidMaterialRec
    {
        int32_t m_id; // 0x000
        int32_t m_lvf; // 0x004
        int32_t m_flags; // 0x008
    };

    struct LiquidTypeRec
    {
        int32_t m_id; // 0x000
        const char * m_name; // 0x004
        int32_t m_flags; // 0x008
        int32_t m_soundBank; // 0x00C
        int32_t m_soundID; // 0x010
        int32_t m_spellID; // 0x014
        float m_maxDarkenDepth; // 0x018
        float m_fogDarkenIntensity; // 0x01C
        float m_ambDarkenIntensity; // 0x020
        float m_dirDarkenIntensity; // 0x024
        int32_t m_lightID; // 0x028
        float m_particleScale; // 0x02C
        int32_t m_particleMovement; // 0x030
        int32_t m_particleTexSlots; // 0x034
        int32_t m_materialID; // 0x038
        const char * m_texture[6]; // 0x03C
        int32_t m_color[2]; // 0x054
        float m_float[18]; // 0x05C
        int32_t m_int[4]; // 0x0A4
    };

    struct SArchive
    {
        uint32_t m_type; // 0x000
        System_SFile::ARCHIVEREC * m_archive; // 0x004
    };

    struct SFileImpl
    {
        uint32_t m_type; // 0x000
        Blizzard::File::StreamRecord * m_stream; // 0x004
        SArchive * m_archive; // 0x008
        char * m_name; // 0x00C
        void * m_actualName; // 0x010
        uint32_t m_size; // 0x014
        uint8_t * m_data; // 0x018
        uint32_t m_position; // 0x01C
        IOMpqUnit * m_file; // 0x020
        uint32_t unused_0024; // 0x024
        uint32_t unused_0028; // 0x028
        SFileLock * m_lock; // 0x02C
    };

    struct SOVERLAPPED
    {
        uint32_t Offset; // 0x000
        SEvent * hEvent; // 0x004
    };

    struct WowClientDB_Base
    {
        void* const* vftable; // 0x000
        int32_t m_loaded; // 0x004
        int32_t m_numRecords; // 0x008
        int32_t m_maxID; // 0x00C
        int32_t m_minID; // 0x010
        const char * m_strings; // 0x014
    };

    struct WowClientDB_Common_GroundEffectDoodadRec : WowClientDB_Base
    {
    };

    struct WowClientDB_GroundEffectDoodadRec : WowClientDB_Common_GroundEffectDoodadRec, IDatabase_GroundEffectDoodadRec
    {
        GroundEffectDoodadRec * m_records; // 0x01C
        GroundEffectDoodadRec ** m_recordsById; // 0x020
    };

    struct WowClientDB_Common_GroundEffectTextureRec : WowClientDB_Base
    {
    };

    struct WowClientDB_GroundEffectTextureRec : WowClientDB_Common_GroundEffectTextureRec, IDatabase_GroundEffectTextureRec
    {
        GroundEffectTextureRec * m_records; // 0x01C
        GroundEffectTextureRec ** m_recordsById; // 0x020
    };

    struct WowClientDB_Common_LiquidMaterialRec : WowClientDB_Base
    {
    };

    struct WowClientDB_LiquidMaterialRec : WowClientDB_Common_LiquidMaterialRec, IDatabase_LiquidMaterialRec
    {
        LiquidMaterialRec * m_records; // 0x01C
        LiquidMaterialRec ** m_recordsById; // 0x020
    };

    struct WowClientDB_Common_LiquidTypeRec : WowClientDB_Base
    {
    };

    struct WowClientDB_LiquidTypeRec : WowClientDB_Common_LiquidTypeRec, IDatabase_LiquidTypeRec
    {
        LiquidTypeRec * m_records; // 0x01C
        LiquidTypeRec ** m_recordsById; // 0x020
    };

    static_assert(offsetof(GroundEffectDoodadRec, m_id) == 0x0);
    static_assert(offsetof(GroundEffectDoodadRec, m_doodadpath) == 0x4);
    static_assert(offsetof(GroundEffectDoodadRec, m_flags) == 0x8);
    static_assert(sizeof(GroundEffectDoodadRec) == 0xC);
    static_assert(offsetof(GroundEffectTextureRec, m_id) == 0x0);
    static_assert(offsetof(GroundEffectTextureRec, m_doodadID) == 0x4);
    static_assert(offsetof(GroundEffectTextureRec, m_doodadWeight) == 0x14);
    static_assert(offsetof(GroundEffectTextureRec, m_density) == 0x24);
    static_assert(offsetof(GroundEffectTextureRec, m_sound) == 0x28);
    static_assert(sizeof(GroundEffectTextureRec) == 0x2C);
    static_assert(offsetof(IDatabase_GroundEffectDoodadRec, vftable) == 0x0);
    static_assert(sizeof(IDatabase_GroundEffectDoodadRec) == 0x4);
    static_assert(offsetof(IDatabase_GroundEffectTextureRec, vftable) == 0x0);
    static_assert(sizeof(IDatabase_GroundEffectTextureRec) == 0x4);
    static_assert(offsetof(IDatabase_LiquidMaterialRec, vftable) == 0x0);
    static_assert(sizeof(IDatabase_LiquidMaterialRec) == 0x4);
    static_assert(offsetof(IDatabase_LiquidTypeRec, vftable) == 0x0);
    static_assert(sizeof(IDatabase_LiquidTypeRec) == 0x4);
    static_assert(offsetof(LiquidMaterialRec, m_id) == 0x0);
    static_assert(offsetof(LiquidMaterialRec, m_lvf) == 0x4);
    static_assert(offsetof(LiquidMaterialRec, m_flags) == 0x8);
    static_assert(sizeof(LiquidMaterialRec) == 0xC);
    static_assert(offsetof(LiquidTypeRec, m_id) == 0x0);
    static_assert(offsetof(LiquidTypeRec, m_name) == 0x4);
    static_assert(offsetof(LiquidTypeRec, m_flags) == 0x8);
    static_assert(offsetof(LiquidTypeRec, m_soundBank) == 0xC);
    static_assert(offsetof(LiquidTypeRec, m_soundID) == 0x10);
    static_assert(offsetof(LiquidTypeRec, m_spellID) == 0x14);
    static_assert(offsetof(LiquidTypeRec, m_maxDarkenDepth) == 0x18);
    static_assert(offsetof(LiquidTypeRec, m_fogDarkenIntensity) == 0x1C);
    static_assert(offsetof(LiquidTypeRec, m_ambDarkenIntensity) == 0x20);
    static_assert(offsetof(LiquidTypeRec, m_dirDarkenIntensity) == 0x24);
    static_assert(offsetof(LiquidTypeRec, m_lightID) == 0x28);
    static_assert(offsetof(LiquidTypeRec, m_particleScale) == 0x2C);
    static_assert(offsetof(LiquidTypeRec, m_particleMovement) == 0x30);
    static_assert(offsetof(LiquidTypeRec, m_particleTexSlots) == 0x34);
    static_assert(offsetof(LiquidTypeRec, m_materialID) == 0x38);
    static_assert(offsetof(LiquidTypeRec, m_texture) == 0x3C);
    static_assert(offsetof(LiquidTypeRec, m_color) == 0x54);
    static_assert(offsetof(LiquidTypeRec, m_float) == 0x5C);
    static_assert(offsetof(LiquidTypeRec, m_int) == 0xA4);
    static_assert(sizeof(LiquidTypeRec) == 0xB4);
    static_assert(offsetof(SArchive, m_type) == 0x0);
    static_assert(offsetof(SArchive, m_archive) == 0x4);
    static_assert(sizeof(SArchive) == 0x8);
    static_assert(offsetof(SFileImpl, m_type) == 0x0);
    static_assert(offsetof(SFileImpl, m_stream) == 0x4);
    static_assert(offsetof(SFileImpl, m_archive) == 0x8);
    static_assert(offsetof(SFileImpl, m_name) == 0xC);
    static_assert(offsetof(SFileImpl, m_actualName) == 0x10);
    static_assert(offsetof(SFileImpl, m_size) == 0x14);
    static_assert(offsetof(SFileImpl, m_data) == 0x18);
    static_assert(offsetof(SFileImpl, m_position) == 0x1C);
    static_assert(offsetof(SFileImpl, m_file) == 0x20);
    static_assert(offsetof(SFileImpl, unused_0024) == 0x24);
    static_assert(offsetof(SFileImpl, unused_0028) == 0x28);
    static_assert(offsetof(SFileImpl, m_lock) == 0x2C);
    static_assert(sizeof(SFileImpl) == 0x30);
    static_assert(offsetof(SOVERLAPPED, Offset) == 0x0);
    static_assert(offsetof(SOVERLAPPED, hEvent) == 0x4);
    static_assert(sizeof(SOVERLAPPED) == 0x8);
    static_assert(offsetof(WowClientDB_Base, vftable) == 0x0);
    static_assert(offsetof(WowClientDB_Base, m_loaded) == 0x4);
    static_assert(offsetof(WowClientDB_Base, m_numRecords) == 0x8);
    static_assert(offsetof(WowClientDB_Base, m_maxID) == 0xC);
    static_assert(offsetof(WowClientDB_Base, m_minID) == 0x10);
    static_assert(offsetof(WowClientDB_Base, m_strings) == 0x14);
    static_assert(sizeof(WowClientDB_Base) == 0x18);
    static_assert(sizeof(WowClientDB_Common_GroundEffectDoodadRec) == 0x18);
    static_assert(offsetof(WowClientDB_GroundEffectDoodadRec, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_GroundEffectDoodadRec, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_GroundEffectDoodadRec) == 0x24);
    static_assert(sizeof(WowClientDB_Common_GroundEffectTextureRec) == 0x18);
    static_assert(offsetof(WowClientDB_GroundEffectTextureRec, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_GroundEffectTextureRec, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_GroundEffectTextureRec) == 0x24);
    static_assert(sizeof(WowClientDB_Common_LiquidMaterialRec) == 0x18);
    static_assert(offsetof(WowClientDB_LiquidMaterialRec, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_LiquidMaterialRec, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_LiquidMaterialRec) == 0x24);
    static_assert(sizeof(WowClientDB_Common_LiquidTypeRec) == 0x18);
    static_assert(offsetof(WowClientDB_LiquidTypeRec, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_LiquidTypeRec, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_LiquidTypeRec) == 0x24);

    /// The address of a temporary, alive to the end of the full expression (a call on a value).
    template <class T>
    inline T* TemporaryAddress(T&& value) { return &value; }
}
#pragma clang diagnostic pop
#pragma pack(pop)
