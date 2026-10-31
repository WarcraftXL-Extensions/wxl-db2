-- SPDX-License-Identifier: GPL-3.0-or-later
-- GroundEffectDoodad: the retail table into the client's GroundEffectDoodadRec; its model by FileDataID.
return {
    table = "GroundEffectDoodad",
    record = "GroundEffectDoodadRec",
    file = "DBFilesClient\\GroundEffectDoodad.db2",
    -- The client opens "World\NoDXT\Detail\" .. m_doodadpath: a name in that folder is written relative to it.
    files = {
        ModelFileID = { field = "m_doodadpath", extension = "m2", folder = "World\\NoDXT\\Detail\\" },
    },
}
