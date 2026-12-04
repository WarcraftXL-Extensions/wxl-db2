-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationReqChoice: the choices a requirement needs, by the file's relationship block (schemas/appearance).
-- Not required.
return {
    table = "ChrCustomizationReqChoice",
    layout = 0xF925BC6F, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustomizationreqchoice.db2",
    fields = {
        { "ChrCustomizationChoiceID", "chrCustomizationChoiceId", "value" },
    },
    parent = { column = "ChrCustomizationReqID", table = "ChrCustomizationReq", name = "chrCustomizationReqId" },
}
