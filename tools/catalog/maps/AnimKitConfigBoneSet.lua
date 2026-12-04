-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimKitConfigBoneSet: a bone set of an animation kit configuration and its priority, by the file's relationship block
-- (the character creation scene: the bone sets a segment plays on).
return {
    table = "AnimKitConfigBoneSet",
    layout = 0x482E3ED3, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\animkitconfigboneset.db2",
    fields = {
        { "AnimKitBoneSetID", "animKitBoneSetId", "value" },
        { "AnimKitPriorityID", "animKitPriorityId", "value" },
    },
    parent = { column = "ParentAnimKitConfigID", table = "AnimKitConfig", name = "parentAnimKitConfigId" },
}
