// SPDX-License-Identifier: GPL-3.0-or-later
// The client's display records (creatures, their models and extra appearance, game objects) and its emotes: the SDK's
// typed views of the 3.3.5 records (wxl/offsets/<Name>Rec.hpp), and the WowClientDB<T> container over them. The SDK
// asserts the record sizes and offsets; the views type every pointer member void*, TextOf and FieldOf (TableTexts.hpp)
// read and write the text ones.

#pragma once

#include "client/Types.hpp"

#include "wxl/offsets/CreatureDisplayInfoExtraRec.hpp"
#include "wxl/offsets/CreatureDisplayInfoRec.hpp"
#include "wxl/offsets/CreatureModelDataRec.hpp"
#include "wxl/offsets/EmotesRec.hpp"
#include "wxl/offsets/GameObjectDisplayInfoRec.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::client
{
    using wxl::offsets::layout::CreatureDisplayInfoExtraRec;
    using wxl::offsets::layout::CreatureDisplayInfoRec;
    using wxl::offsets::layout::CreatureModelDataRec;
    using wxl::offsets::layout::EmotesRec;
    using wxl::offsets::layout::GameObjectDisplayInfoRec;

#pragma pack(push, 1)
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

    static_assert(offsetof(WowClientDB_Display<EmotesRec>, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_Display<EmotesRec>, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_Display<EmotesRec>) == 0x24);
#pragma pack(pop)
}
