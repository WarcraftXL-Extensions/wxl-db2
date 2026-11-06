// SPDX-License-Identifier: GPL-3.0-or-later
// The client's display records (creatures, their models and extra appearance, game objects) and its emotes, in the
// layout of src/gen/Types.gen.hpp (tools/bindings reads both). Field order and names from the 3.3.5 tables
// (wowdev DB/CreatureDisplayInfo, DB/CreatureModelData, DB/CreatureDisplayInfoExtra, DB/GameObjectDisplayInfo,
// DB/Emotes), held to Wow.exe 12340 by the columns and row sizes its loads check (WowClientDB_Common<T>::Load,
// `cmp eax, <columns>` at +0x12D and `cmp eax, <row size>` at +0x181: CreatureDisplayInfo 16 / 0x40 at 0x0063B450,
// CreatureDisplayInfoExtra 21 / 0x54 at 0x0063B200, CreatureModelData 28 / 0x70 at 0x0063B8F0, GameObjectDisplayInfo
// 19 / 0x4C at 0x0063FE70, Emotes 7 / 0x1C at 0x0063E050) and by the reads the client makes: CGUnit_C::
// RefreshDataPointers (0x0072D940) reads CreatureDisplayInfo +0x4 model, +0x8 sound, +0xC extra, +0x2C blood and
// CreatureModelData +0x4 flags, +0x14 blood, +0x34 sound; CreateCreatureDisplayModel (0x00597E10) the model path at
// CreatureModelData +0x8; CCharacterComponent::ReplaceMonsterSkin (0x004F20C0) the three texture names at
// CreatureDisplayInfo +0x18; CGUnit_C::BuildComponentObject (0x0071D010) race +0x4, sex +0x8, skin..facial hair
// +0xC..+0x1C and the baked texture name +0x50 of CreatureDisplayInfoExtra.

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct CreatureDisplayInfoRec
    {
        int32_t m_id; // 0x000
        int32_t m_modelID; // 0x004
        int32_t m_soundID; // 0x008
        int32_t m_extendedDisplayInfoID; // 0x00C
        float m_creatureModelScale; // 0x010
        int32_t m_creatureModelAlpha; // 0x014
        const char * m_textureVariation[3]; // 0x018
        const char * m_portraitTextureName; // 0x024
        int32_t m_bloodLevel; // 0x028
        int32_t m_bloodID; // 0x02C
        int32_t m_NPCSoundID; // 0x030
        int32_t m_particleColorID; // 0x034
        int32_t m_creatureGeosetData; // 0x038
        int32_t m_objectEffectPackageID; // 0x03C
    };

    struct CreatureDisplayInfoExtraRec
    {
        int32_t m_id; // 0x000
        int32_t m_displayRaceID; // 0x004
        int32_t m_displaySexID; // 0x008
        int32_t m_skinID; // 0x00C
        int32_t m_faceID; // 0x010
        int32_t m_hairStyleID; // 0x014
        int32_t m_hairColorID; // 0x018
        int32_t m_facialHairID; // 0x01C
        int32_t m_NPCItemDisplay[11]; // 0x020
        int32_t m_flags; // 0x04C
        const char * m_bakeName; // 0x050
    };

    struct CreatureModelDataRec
    {
        int32_t m_id; // 0x000
        int32_t m_flags; // 0x004
        const char * m_modelName; // 0x008
        int32_t m_sizeClass; // 0x00C
        float m_modelScale; // 0x010
        int32_t m_bloodID; // 0x014
        int32_t m_footprintTextureID; // 0x018
        float m_footprintTextureLength; // 0x01C
        float m_footprintTextureWidth; // 0x020
        float m_footprintParticleScale; // 0x024
        int32_t m_foleyMaterialID; // 0x028
        int32_t m_footstepShakeSize; // 0x02C
        int32_t m_deathThudShakeSize; // 0x030
        int32_t m_soundID; // 0x034
        float m_collisionWidth; // 0x038
        float m_collisionHeight; // 0x03C
        float m_mountHeight; // 0x040
        float m_geoBox[6]; // 0x044
        float m_worldEffectScale; // 0x05C
        float m_attachedEffectScale; // 0x060
        float m_missileCollisionRadius; // 0x064
        float m_missileCollisionPush; // 0x068
        float m_missileCollisionRaise; // 0x06C
    };

    struct GameObjectDisplayInfoRec
    {
        int32_t m_id; // 0x000
        const char * m_modelName; // 0x004
        int32_t m_sound[10]; // 0x008
        float m_geoBox[6]; // 0x030
        int32_t m_objectEffectPackageID; // 0x048
    };

    struct EmotesRec
    {
        int32_t m_id; // 0x000
        const char * m_emoteSlashCommand; // 0x004
        int32_t m_animID; // 0x008
        int32_t m_emoteFlags; // 0x00C
        int32_t m_emoteSpecProc; // 0x010
        int32_t m_emoteSpecProcParam; // 0x014
        int32_t m_eventSoundID; // 0x018
    };

    struct IDatabase_Display
    {
        void* const* vftable; // 0x000
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    template <class T>
    struct WowClientDB_Display : WowClientDB_Base, IDatabase_Display
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(sizeof(CreatureDisplayInfoRec) == 0x40);
    static_assert(sizeof(CreatureDisplayInfoExtraRec) == 0x54);
    static_assert(sizeof(CreatureModelDataRec) == 0x70);
    static_assert(sizeof(GameObjectDisplayInfoRec) == 0x4C);
    static_assert(sizeof(EmotesRec) == 0x1C);
    static_assert(offsetof(CreatureDisplayInfoRec, m_extendedDisplayInfoID) == 0xC);
    static_assert(offsetof(CreatureDisplayInfoRec, m_textureVariation) == 0x18);
    static_assert(offsetof(CreatureDisplayInfoRec, m_bloodID) == 0x2C);
    static_assert(offsetof(CreatureDisplayInfoExtraRec, m_bakeName) == 0x50);
    static_assert(offsetof(CreatureModelDataRec, m_modelName) == 0x8);
    static_assert(offsetof(CreatureModelDataRec, m_soundID) == 0x34);
    static_assert(offsetof(CreatureModelDataRec, m_geoBox) == 0x44);
    static_assert(offsetof(GameObjectDisplayInfoRec, m_geoBox) == 0x30);
    static_assert(offsetof(WowClientDB_Display<EmotesRec>, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_Display<EmotesRec>, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_Display<EmotesRec>) == 0x24);
}
#pragma pack(pop)
