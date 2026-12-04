-- SPDX-License-Identifier: GPL-3.0-or-later
-- LiquidType: the retail table into the client's LiquidTypeRec.
return {
    table = "LiquidType",
    record = "LiquidTypeRec",
    file = "DBFilesClient\\LiquidType.db2",
    names = { SoundBank = "m_basicType" },
    -- Retail ids into tables the client keys otherwise.
    untranslated = {
        SoundID = "a retail SoundKit id; the client reads a SoundEntries id",
        SpellID = "a retail Spell id",
        LightID = "a retail Light id",
    },
}
