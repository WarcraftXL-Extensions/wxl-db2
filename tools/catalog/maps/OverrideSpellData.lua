-- SPDX-License-Identifier: GPL-3.0-or-later
-- OverrideSpellData: the art of an override action bar (vehicle bars). Not required.
return {
    table = "OverrideSpellData",
    layout = 0x297CBDC8, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\overridespelldata.db2",
    fields = {
        { "PlayerActionbarFileDataID", "playerActionbarFileDataId", "value" },
    },
}
