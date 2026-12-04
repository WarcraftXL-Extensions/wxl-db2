// SPDX-License-Identifier: GPL-3.0-or-later
// The folder the appearance tests read the character tables from. The store reads DBFilesClient\<table>.db2 from the
// current folder, then from the client's archives: a unit test has no client, so a table absent from the folder would
// call into an address nothing is mapped at. The tests skip instead when the folder holds no ChrCustomizationChoice.

#pragma once

#include <cctype>
#include <filesystem>
#include <string>

namespace test
{
    inline std::string LowerName(const std::filesystem::path& p)
    {
        std::string s = p.filename().string();
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    /// Whether `dir` holds `name` (lower case), in any case.
    inline bool Holds(const std::filesystem::path& dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (LowerName(e.path()) == name)
                return true;
        return false;
    }

    /// `dir` when it holds DBFilesClient\ with the character tables, its parent when it is that DBFilesClient folder
    /// itself; empty when neither holds chrcustomizationchoice.db2.
    inline std::filesystem::path AppearanceRoot(const char* dir)
    {
        namespace fs = std::filesystem;
        const fs::path given = fs::absolute(dir);
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(given, ec))
            if (LowerName(e.path()) == "dbfilesclient" && Holds(e.path(), "chrcustomizationchoice.db2"))
                return given;
        const fs::path self = given.has_filename() ? given : given.parent_path();
        if (LowerName(self) == "dbfilesclient" && Holds(self, "chrcustomizationchoice.db2"))
            return self.parent_path();
        return {};
    }
}
