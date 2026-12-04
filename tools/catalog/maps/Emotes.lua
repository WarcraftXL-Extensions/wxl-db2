-- SPDX-License-Identifier: GPL-3.0-or-later
-- Emotes: an emote's slash command, animation, special procedure and SpellVisualKit. Not required.
return {
    table = "Emotes",
    layout = 0x0A598B68, -- 12.1.7
    required = false,
    file = "DBFilesClient\\emotes.db2",
    fields = {
        { "EmoteSlashCommand", "emoteSlashCommand", "string" },
        { "AnimID", "animId", "value" },
        { "EmoteSpecProc", "emoteSpecProc", "value" },
        { "SpellVisualKitID", "spellVisualKitId", "value" },
    },
}
