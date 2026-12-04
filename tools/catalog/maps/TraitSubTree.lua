-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitSubTree: a sub-tree of a talent tree, by its tree. Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "TraitSubTree",
    layout = 0x716FF6FB, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitsubtree.db2",
    fields = {
        { "Name_lang", "name", "string" },
        { "Description_lang", "description", "string" },
        { "UiTextureAtlasElementID", "uiTextureAtlasElementId", "value" },
    },
    parent = { column = "TraitTreeID", table = "TraitTree", name = "traitTreeId" },
}
