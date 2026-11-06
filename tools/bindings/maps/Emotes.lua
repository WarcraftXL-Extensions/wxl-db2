-- SPDX-License-Identifier: GPL-3.0-or-later
-- Emotes: the retail table into the client's EmotesRec. EventSoundID is a SoundKit id, which wxl-db2 serves for the
-- ids SoundEntries lacks (SI2::GetSoundKitDef). An AnimID past the client's 506 animations (0..505) is skipped by
-- its animation code (CM2Model::SequenceFallbackById, 0x00825F40, answers none above 0x1F9).
return {
    table = "Emotes",
    record = "EmotesRec",
    file = "DBFilesClient\\Emotes.db2",
}
