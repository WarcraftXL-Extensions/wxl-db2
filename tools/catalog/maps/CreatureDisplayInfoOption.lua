-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureDisplayInfoOption: the choices of an NPC's look, by the file's relationship block (the
-- CreatureDisplayInfoExtra row; schemas/appearance). Not required.
return {
    table = "CreatureDisplayInfoOption",
    layout = 0x2F331C33, -- 12.1.7
    required = false,
    file = "DBFilesClient\\creaturedisplayinfooption.db2",
    fields = {
        { "ChrCustomizationChoiceID", "chrCustomizationChoiceId", "value" },
    },
    parent = {
        column = "CreatureDisplayInfoExtraID",
        table = "CreatureDisplayInfoExtra",
        name = "creatureDisplayInfoExtraId",
    },
}
