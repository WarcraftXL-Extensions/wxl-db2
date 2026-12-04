-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimKitPriority: a bone set's priority value (the character creation scene).
return {
    table = "AnimKitPriority",
    layout = 0xCCF889D8, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\animkitpriority.db2",
    fields = {
        { "Priority", "priority", "value" },
    },
}
