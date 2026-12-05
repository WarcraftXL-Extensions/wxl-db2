// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads wrapped: each entry runs the client's own WowClientDB_Common<T>::Load and adds the retail
// rows around it (native/TableLoads.cpp). `self` is the table's WowClientDB<T>.

#pragma once

#include "client/Types.hpp"

#include <cstdint>

namespace wxl_db2::native
{
    /// The client's WowClientDB_Common<T>::Load (thiscall) and the entries that wrap it.
    using LoadFn = void(__fastcall*)(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);

    /// The wrapped loads, in the order of their descriptors.
    enum class Load : uint8_t
    {
        LiquidType,
        LiquidMaterial,
        GroundEffectTexture,
        GroundEffectDoodad,
        ZoneMusic,
        SoundAmbience,
        ZoneIntroMusicTable,
        TerrainType,
        TerrainTypeSounds,
        FootstepTerrainLookup,
        CreatureDisplayInfo,
        CreatureDisplayInfoExtra,
        CreatureModelData,
        GameObjectDisplayInfo,
        Emotes,
        ChrRaces,
        SpellVisual,
        SpellVisualKit,
        SpellVisualEffectName,
        SpellVisualKitModelAttach,
        ItemVisualEffects,
        ItemVisuals,
        SpellItemEnchantment,
        ParticleColor,
        Count,
    };

    /// The client's function a load wraps ("WowClientDB_Common<T>::Load") and its address.
    const char* Name(Load load);
    uintptr_t Address(Load load);

    /// The link an entry calls the client's load through: null (the function at Address(load)) until Install attaches
    /// there with it as its link; the core then keeps it at the next link of the chain whenever the chain changes.
    LoadFn& Link(Load load);

    // The liquid and ground effect tables: the client's rows, then the retail rows of the ids its files lack; without
    // the client's file, the retail table alone.
    void __fastcall WowClientDB_Common_LiquidTypeRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                          int32_t line);
    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                              int32_t line);
    void __fastcall WowClientDB_Common_GroundEffectTextureRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                   const char* file, int32_t line);
    void __fastcall WowClientDB_Common_GroundEffectDoodadRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                  const char* file, int32_t line);

    // The sound tables: the same, then the footstep check after each of the three footstep tables.
    void __fastcall WowClientDB_Common_ZoneMusicRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_SoundAmbienceRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_ZoneIntroMusicTableRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);
    void __fastcall WowClientDB_Common_TerrainTypeRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_TerrainTypeSoundsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                 int32_t line);
    void __fastcall WowClientDB_Common_FootstepTerrainLookupRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);

    // The display tables and Emotes: the same, then the display check after each of the three display tables.
    void __fastcall WowClientDB_Common_CreatureDisplayInfoRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);
    void __fastcall WowClientDB_Common_CreatureDisplayInfoExtraRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                        const char* file, int32_t line);
    void __fastcall WowClientDB_Common_CreatureModelDataRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                 int32_t line);
    void __fastcall WowClientDB_Common_GameObjectDisplayInfoRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);
    void __fastcall WowClientDB_Common_EmotesRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);

    // ChrRaces: the client's rows, then the retail races it lacks, up to 32, then CharBaseInfo's retail classes.
    void __fastcall WowClientDB_Common_ChrRacesRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);

    // The spell visual tables: the client's rows, the retail rows replacing those of their ids.
    void __fastcall WowClientDB_Common_SpellVisualRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualKitRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                              int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualEffectNameRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualKitModelAttachRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                         const char* file, int32_t line);

    // The weapon enchantment visual tables: the client's rows, the retail rows replacing those of their ids.
    void __fastcall WowClientDB_Common_ItemVisualEffectsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                int32_t line);
    void __fastcall WowClientDB_Common_ItemVisualsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                          int32_t line);
    void __fastcall WowClientDB_Common_SpellItemEnchantmentRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);

    // ParticleColor: the client's rows, the retail rows replacing those of their ids.
    void __fastcall WowClientDB_Common_ParticleColorRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                            int32_t line);
}
