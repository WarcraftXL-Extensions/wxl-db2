-- SPDX-License-Identifier: GPL-3.0-or-later
-- ZoneMusic: the retail table into the client's ZoneMusicRec (set name, silences, day and night sound kits). The
-- Sounds are SoundKit ids, which the client plays as sound ids: wxl-db2 serves the kits its own SoundEntries lacks.
return {
    table = "ZoneMusic",
    record = "ZoneMusicRec",
    file = "DBFilesClient\\ZoneMusic.db2",
}
