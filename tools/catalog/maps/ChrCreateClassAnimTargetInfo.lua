-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCreateClassAnimTargetInfo: a targeting sequence of a class, a race and a sex, its class by the file's relationship
-- block (the character creation scene).
return {
    table = "ChrCreateClassAnimTargetInfo",
    layout = 0x1FD437BB, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrcreateclassanimtargetinfo.db2",
    fields = {
        { "ChrRacesID", "chrRacesId", "value" },
        { "Sex", "sex", "value" },
    },
    parent = { column = "ChrClassesID", table = "ChrClasses", name = "chrClassesId" },
}
