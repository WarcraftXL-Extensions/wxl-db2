// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced whole: the liquid and ground effect tables from a retail DB2 beside the client's.

#pragma once

#include "client/Types.hpp"

namespace wxl_db2::native
{
    void __fastcall WowClientDB_Common_LiquidTypeRec_Load(client::WowClientDB_Common_LiquidTypeRec* self, void* edx,
                                                          const char* file, int32_t line);
    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(client::WowClientDB_Common_LiquidMaterialRec* self, void* edx,
                                                              const char* file, int32_t line);
    void __fastcall WowClientDB_Common_GroundEffectTextureRec_Load(client::WowClientDB_Common_GroundEffectTextureRec* self,
                                                                   void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_GroundEffectDoodadRec_Load(client::WowClientDB_Common_GroundEffectDoodadRec* self,
                                                                  void* edx, const char* file, int32_t line);

    // The sound tables (native/SoundTableLoads.cpp): `self` is the table's WowClientDB<T>.
    void __fastcall WowClientDB_Common_ZoneMusicRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_SoundAmbienceRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_ZoneIntroMusicTableRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);
    void __fastcall WowClientDB_Common_TerrainTypeRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_TerrainTypeSoundsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                 int32_t line);
    void __fastcall WowClientDB_Common_FootstepTerrainLookupRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);

    // The display tables and Emotes (native/DisplayTableLoads.cpp): `self` is the table's WowClientDB<T>.
    void __fastcall WowClientDB_Common_CreatureDisplayInfoRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);
    void __fastcall WowClientDB_Common_CreatureDisplayInfoExtraRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                        const char* file, int32_t line);
    void __fastcall WowClientDB_Common_CreatureModelDataRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                 int32_t line);
    void __fastcall WowClientDB_Common_GameObjectDisplayInfoRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);
    void __fastcall WowClientDB_Common_EmotesRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);

    // ChrRaces (native/ChrRacesLoad.cpp): the client's rows, then the retail races it lacks, up to 32.
    void __fastcall WowClientDB_Common_ChrRacesRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);

    // The spell visual tables (native/SpellVisualTableLoads.cpp): `self` is the table's WowClientDB<T>.
    void __fastcall WowClientDB_Common_SpellVisualRec_Load(client::WowClientDB_Base* self, void* edx, const char* file, int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualKitRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                              int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualEffectNameRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                     int32_t line);
    void __fastcall WowClientDB_Common_SpellVisualKitModelAttachRec_Load(client::WowClientDB_Base* self, void* edx,
                                                                         const char* file, int32_t line);

    // The weapon enchantment visual tables (native/ItemVisualTableLoads.cpp): `self` is the table's WowClientDB<T>.
    void __fastcall WowClientDB_Common_ItemVisualEffectsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                int32_t line);
    void __fastcall WowClientDB_Common_ItemVisualsRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                          int32_t line);
    void __fastcall WowClientDB_Common_SpellItemEnchantmentRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                                   int32_t line);

    // ParticleColor (native/ParticleColorLoad.cpp): the client's rows, the retail rows winning over those of their ids.
    void __fastcall WowClientDB_Common_ParticleColorRec_Load(client::WowClientDB_Base* self, void* edx, const char* file,
                                                            int32_t line);
}
