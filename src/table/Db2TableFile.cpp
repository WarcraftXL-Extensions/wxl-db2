// SPDX-License-Identifier: GPL-3.0-or-later
// Declared tables read from the client: a loose file, the Patch-Z folder, then the archives; the client's locale's file
// first (table/TableLocale.hpp).

#include "Db2Table.hpp"

#include "decode/Fail.hpp"
#include "decode/Stopwatch.hpp"
#include "io/ClientFile.hpp"
#include "table/TableLocale.hpp"

#include <algorithm>

namespace wxl_db2
{
    namespace
    {
        constexpr const char* kTableFolder = "DBFilesClient\\";
        constexpr const char* kPatchFolder = "Data\\Patch-Z.MPQ\\"; // an unpacked patch archive beside the client

        LoadTimeFn g_loadTimeLog = nullptr;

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

    bool ReadTableBytes(std::string_view filename, std::vector<uint8_t>& bytes, std::string& path, bool& localized, std::string& why)
    {
        path      = ArchivePath(filename);
        localized = false;
        why.clear();
        bytes.clear();
        if (const std::string& name = locale::Current(); !name.empty())
        {
            const std::string localizedPath = locale::LocalizedPath(path, name);
            if (!ReadTableFile(localizedPath, bytes))
                why = "no " + localizedPath;
            else if (locale::Accept(bytes.data(), bytes.size(), name, &why))
            {
                localized = true;
                return true;
            }
            else
                why = localizedPath + " refused: " + why;
        }
        return ReadTableFile(path, bytes);
    }

    void SetLoadTimeLog(LoadTimeFn log) { g_loadTimeLog = log; }

    bool Table::Load(const Definition& definition, std::string* error, bool* absent)
    {
        LoadTime time;
        time.path = definition.filename;
        if (absent) *absent = false;
        const bool loaded = ReadAndDecode(definition, error, time, absent);
        time.loaded = loaded;
        time.rows = loaded ? m_table.Rows().size() : 0;
        if (g_loadTimeLog) g_loadTimeLog(time);
        return loaded;
    }

    bool Table::ReadAndDecode(const Definition& definition, std::string* error, LoadTime& time, bool* absent)
    {
        // Memory running out (the file's buffer, the names bound) refuses the table: nothing is thrown at the caller.
        try
        {
            std::vector<wdc5::FieldShape> shapes;
            if (!Bind(definition, shapes, error)) return false;

            const std::string path = ArchivePath(definition.filename);
            std::vector<uint8_t> bytes;
            Stopwatch watch;
            const auto read = [&](const std::string& name) {
                watch.Lap();
                const bool found = ReadTableFile(name, bytes);
                time.readMs += watch.Lap();
                time.fileBytes = found ? bytes.size() : 0;
                return found;
            };
            const auto decode = [&](std::string* why) {
                watch.Lap();
                const bool decoded = m_table.Load(bytes.data(), bytes.size(), shapes, definition.layoutHash, why);
                time.decodeMs += watch.Lap();
                return decoded;
            };

            // A retail file holds one locale's texts: the client's locale's file when the data holds one (the same rows,
            // its texts in that language), else the plain file (enUS).
            if (const std::string& name = locale::Current(); !name.empty())
            {
                const std::string localized = locale::LocalizedPath(path, name);
                std::string why;
                if (!read(localized))
                    why = "no " + localized;
                else if (locale::Accept(bytes.data(), bytes.size(), name, &why))
                {
                    if (decode(&why))
                    {
                        locale::Note(path, true, {});
                        return true;
                    }
                    why = localized + ": " + why;
                    // A refused file leaves the table unbound: bound again for the plain file.
                    shapes.clear();
                    if (!Bind(definition, shapes, error)) return false;
                }
                else
                    why = localized + " refused: " + why;
                locale::Note(path, false, why);
            }

            if (!read(path))
            {
                if (absent) *absent = true;
                return Fail(error, "DB2: unable to read " + path);
            }
            if (decode(error)) return true;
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
