-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpecSetMember: a specialization of a spec set, by the file's relationship block. Its id is not inline. Not required:
-- the talent and spell data built on it is empty without it.
return {
    table = "SpecSetMember",
    layout = 0x504CA82E, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\specsetmember.db2",
    fields = {
        { "ChrSpecializationID", "chrSpecializationId", "value" },
    },
    parent = { column = "SpecSet", table = "SpecSet", name = "specSet" },
}
