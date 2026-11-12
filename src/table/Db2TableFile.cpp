// SPDX-License-Identifier: GPL-3.0-or-later
// Declared tables read from the client: a loose file, the Patch-Z folder, then the archives.

#include "Db2Table.hpp"

#include "decode/Fail.hpp"
#include "io/ClientFile.hpp"

#include <algorithm>

namespace wxl_db2
{
    namespace
    {
        constexpr const char* kTableFolder = "DBFilesClient\\";
        constexpr const char* kPatchFolder = "Data\\Patch-Z.MPQ\\"; // an unpacked patch archive beside the client

        std::string ArchivePath(std::string_view filename)
        {
            std::string path(filename);
            std::replace(path.begin(), path.end(), '/', '\\');
            if (path.find('\\') == std::string::npos) path.insert(0, kTableFolder);
            return path;
        }

        bool ReadTableFile(const std::string& path, std::vector<uint8_t>& bytes)
        {
            return ReadLooseFile(path, bytes) || ReadLooseFile(kPatchFolder + path, bytes) ||
                   ReadArchiveFile(path, bytes);
        }
    }

    bool Table::Load(const Definition& definition, std::string* error)
    {
        // Memory running out (the file's buffer, the names bound) refuses the table: nothing is thrown at the caller.
        try
        {
            std::vector<wdc5::FieldShape> shapes;
            if (!Bind(definition, shapes, error)) return false;

            const std::string path = ArchivePath(definition.filename);
            std::vector<uint8_t> bytes;
            if (!ReadTableFile(path, bytes)) return Fail(error, "DB2: unable to read " + path);
            if (m_table.Load(bytes.data(), bytes.size(), shapes, definition.layoutHash, error)) return true;
            // A refused file is named with its reason.
            if (error) *error = path + ": " + *error;
            return false;
        }
        catch (const std::exception&)
        {
            try
            {
                Fail(error, "DB2: not enough memory to read a table");
            }
            catch (...)
            {
            }
            return false;
        }
    }
}
