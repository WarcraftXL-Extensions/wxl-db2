-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimKitBoneSet: a bone set, its key bone, parent and alternative (the character creation scene).
return {
    table = "AnimKitBoneSet",
    layout = 0x43E7736F, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\animkitboneset.db2",
    fields = {
        { "BoneDataID", "boneDataId", "value" },
        { "ParentAnimKitBoneSetID", "parentAnimKitBoneSetId", "value" },
        { "AltAnimKitBoneSetID", "altAnimKitBoneSetId", "value" },
        { "AltBoneDataID", "altBoneDataId", "value" },
    },
}
