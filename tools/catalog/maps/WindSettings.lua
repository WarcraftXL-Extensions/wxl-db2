-- SPDX-License-Identifier: GPL-3.0-or-later
-- WindSettings: a wind's direction, strength and gusts, named by a weather or an area. Not required.
return {
    table = "WindSettings",
    layout = 0xCF880AC0, -- 12.1.7
    required = false,
    file = "DBFilesClient\\windsettings.db2",
    fields = {
        { "BaseDir", "baseDir", "float", 3 },
        { "VarianceDir", "varianceDir", "float", 3 },
        { "MaxStepDir", "maxStepDir", "float", 3 },
        { "BaseMag", "baseMag", "float" },
        { "VarianceMagOver", "varianceMagOver", "float" },
        { "VarianceMagUnder", "varianceMagUnder", "float" },
        { "MaxStepMag", "maxStepMag", "float" },
        { "Frequency", "frequency", "float" },
        { "Duration", "duration", "float" },
        { "Flags", "flags", "value" },
    },
}
