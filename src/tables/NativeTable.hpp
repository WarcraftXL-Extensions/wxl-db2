// SPDX-License-Identifier: GPL-3.0-or-later
// A retail DB2 decoded straight into the client's table: its records, its index by id and its string block.

#pragma once

#include "tables/Binding.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::tables
{
    /// The fields of the client's WowClientDB<T> the load fills.
    struct ClientTable
    {
        int32_t* loaded;
        int32_t* numRecords;
        int32_t* maxID;
        int32_t* minID;
        const char** strings;
        void** records;
        void*** recordsById;
    };

    enum class Outcome : uint8_t
    {
        NoFile,   // the archives hold no such DB2: the client's own load runs
        Loaded,   // the table is filled from the DB2
        Refused,  // the DB2 does not decode under the binding: nothing written, the client's own load runs
    };

    /// What one load did and what it kept; memory in bytes.
    struct Report
    {
        Outcome outcome = Outcome::NoFile;
        uint32_t layout = 0;
        uint32_t rows = 0;               // records in the client's table (copies included)
        uint32_t stockRows = 0;          // of them, the client's own file's rows, kept as it loaded them
        uint32_t addedRows = 0;          // of them, the retail rows of ids the client's file lacks
        uint32_t shadowedRows = 0;       // retail rows left out: the client's file holds their id
        uint32_t copies = 0;
        uint32_t sections = 0;
        uint32_t encryptedSections = 0;  // sections under a key
        uint32_t encryptedSkipped = 0;   // their rows left out: no key, the records are zero
        uint32_t untranslated[8] = {};   // per Untranslated column: rows holding a non-zero id
        uint32_t unnamed = 0;            // FileDataIDs no content pack names when the table loads (fallback names)
        size_t fileBytes = 0;
        size_t recordBytes = 0;
        size_t byIdBytes = 0;
        size_t stringBytes = 0;
        size_t sourceStringBytes = 0;    // the DB2's string blocks, for comparison
        size_t peakBytes = 0;            // the file and the table at once, the most the load holds
        char why[160] = {};              // Refused: the reason
    };

    /// Fills `table` from `binding.file` when the archives hold it. The file is read through the client's file
    /// layer into one buffer of the client's allocator and freed before returning.
    Outcome LoadNative(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                       Report& report);

    /// Adds to `table`, which the client's own load just filled from its file (`stringBytes`: its string block's
    /// size), the retail rows of every id that file lacks: its rows, their bytes and strings stay as it loaded them,
    /// in one table with one index. A table the client left unloaded is filled as LoadNative fills it.
    Outcome AddNative(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, const char* file,
                      int32_t line, Report& report);

    /// Whether the client's archives answer `name`.
    bool FileExists(const char* name);

    /// Where the load's one line a table goes (warning true for a refused file); none by default.
    using LogFn = void (*)(bool warning, const char* text);
    void SetLog(LogFn log);
}
