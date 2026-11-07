// SPDX-License-Identifier: GPL-3.0-or-later
// The client's spell visual records (SpellVisual, SpellVisualKit, SpellVisualEffectName, SpellVisualKitModelAttach).
// Field order and names from the 3.3.5 tables (wowdev DB/SpellVisual, DB/SpellVisualKit), held to Wow.exe 12340 by the
// columns and row sizes its loads check (WowClientDB_Common<T>::Load, `cmp eax, <columns>` at +0x12D and
// `cmp eax, <row size>` at +0x181: SpellVisual 0x20 / 0x80 at 0x006519A0, SpellVisualKit 0x26 / 0x98 at 0x006512A0,
// SpellVisualEffectName 7 / 0x1C at 0x00651050, SpellVisualKitModelAttach 0xA / 0x28 at 0x00651750) and by the reads
// the client makes: CGObject_C::PlaySpellVisualKit (0x00745230) the kit's eleven effect slots +0xC..+0x38, its sound
// +0x3C, then the kit's model attach rows (SpellVisualsInitializeModelAttachLookup, 0x007FBE90: parent kit +0x4);
// CEffect::AddEffect (0x006F94C0) -> CM2Scene::CreateModel (0x0081F8F0) the effect name's path +0x8;
// SpellVisualsHandleCastStart (0x007FA2E0) and OnSpellGo (0x0080E1B0) the visual's kits +0x4..+0x18;
// SpellVisualEffectNameDB_CacheNamedIds (0x006F7520) the effect name's name +0x4 ("HARDCODED ...").

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct SpellVisualRec
    {
        int32_t m_id; // 0x000
        int32_t m_precastKit; // 0x004
        int32_t m_castKit; // 0x008
        int32_t m_impactKit; // 0x00C
        int32_t m_stateKit; // 0x010
        int32_t m_stateDoneKit; // 0x014
        int32_t m_channelKit; // 0x018
        int32_t m_hasMissile; // 0x01C
        int32_t m_missileModel; // 0x020
        int32_t m_missilePathType; // 0x024
        int32_t m_missileDestinationAttachment; // 0x028
        int32_t m_missileSound; // 0x02C
        int32_t m_animEventSoundID; // 0x030
        int32_t m_flags; // 0x034
        int32_t m_casterImpactKit; // 0x038
        int32_t m_targetImpactKit; // 0x03C
        int32_t m_missileAttachment; // 0x040
        int32_t m_missileFollowGroundHeight; // 0x044
        int32_t m_missileFollowGroundDropSpeed; // 0x048
        int32_t m_missileFollowGroundApproach; // 0x04C
        int32_t m_missileFollowGroundFlags; // 0x050
        int32_t m_missileMotion; // 0x054
        int32_t m_missileTargetingKit; // 0x058
        int32_t m_instantAreaKit; // 0x05C
        int32_t m_impactAreaKit; // 0x060
        int32_t m_persistentAreaKit; // 0x064
        float m_missileCastOffset[3]; // 0x068
        float m_missileImpactOffset[3]; // 0x074
    };

    struct SpellVisualKitRec
    {
        int32_t m_id; // 0x000
        int32_t m_startAnimID; // 0x004
        int32_t m_animID; // 0x008
        int32_t m_headEffect; // 0x00C
        int32_t m_chestEffect; // 0x010
        int32_t m_baseEffect; // 0x014
        int32_t m_leftHandEffect; // 0x018
        int32_t m_rightHandEffect; // 0x01C
        int32_t m_breathEffect; // 0x020
        int32_t m_leftWeaponEffect; // 0x024
        int32_t m_rightWeaponEffect; // 0x028
        int32_t m_specialEffect[3]; // 0x02C
        int32_t m_worldEffect; // 0x038
        int32_t m_soundID; // 0x03C
        int32_t m_shakeID; // 0x040
        int32_t m_charProc[4]; // 0x044
        float m_charParamZero[4]; // 0x054
        float m_charParamOne[4]; // 0x064
        float m_charParamTwo[4]; // 0x074
        float m_charParamThree[4]; // 0x084
        int32_t m_flags; // 0x094
    };

    struct SpellVisualEffectNameRec
    {
        int32_t m_id; // 0x000
        const char * m_name; // 0x004
        const char * m_fileName; // 0x008
        float m_areaEffectSize; // 0x00C
        float m_scale; // 0x010
        float m_minAllowedScale; // 0x014
        float m_maxAllowedScale; // 0x018
    };

    struct SpellVisualKitModelAttachRec
    {
        int32_t m_id; // 0x000
        int32_t m_parentSpellVisualKitID; // 0x004
        int32_t m_spellVisualEffectNameID; // 0x008
        int32_t m_attachmentID; // 0x00C
        float m_offset[3]; // 0x010
        float m_yaw; // 0x01C
        float m_pitch; // 0x020
        float m_roll; // 0x024
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    struct IDatabase_SpellVisual
    {
        void* const* vftable; // 0x000
    };

    template <class T>
    struct WowClientDB_SpellVisual : WowClientDB_Base, IDatabase_SpellVisual
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(sizeof(SpellVisualRec) == 0x80);
    static_assert(sizeof(SpellVisualKitRec) == 0x98);
    static_assert(sizeof(SpellVisualEffectNameRec) == 0x1C);
    static_assert(sizeof(SpellVisualKitModelAttachRec) == 0x28);
    static_assert(offsetof(SpellVisualRec, m_missileTargetingKit) == 0x58);
    static_assert(offsetof(SpellVisualRec, m_missileCastOffset) == 0x68);
    static_assert(offsetof(SpellVisualKitRec, m_worldEffect) == 0x38);
    static_assert(offsetof(SpellVisualKitRec, m_soundID) == 0x3C);
    static_assert(offsetof(SpellVisualKitRec, m_flags) == 0x94);
    static_assert(offsetof(SpellVisualEffectNameRec, m_fileName) == 0x8);
    static_assert(offsetof(SpellVisualKitModelAttachRec, m_roll) == 0x24);
    static_assert(offsetof(WowClientDB_SpellVisual<SpellVisualRec>, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_SpellVisual<SpellVisualRec>) == 0x24);
}
#pragma pack(pop)
