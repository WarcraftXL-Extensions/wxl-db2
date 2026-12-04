-- SPDX-License-Identifier: GPL-3.0-or-later
-- The fixture's map: a six element column into six scalars, another into two arrays of three.
return {
    table = "Gadget",
    record = "GadgetRec",
    file = "DBFilesClient\\Gadget.db2",
    names = {
        Box = { "m_boxMinX", "m_boxMinY", "m_boxMinZ", "m_boxMaxX", "m_boxMaxY", "m_boxMaxZ" },
        Bounds = { "m_boundsMin", "m_boundsMax" },
    },
}
