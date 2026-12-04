// SPDX-License-Identifier: GPL-3.0-or-later
// The catalogue's decoded tables: one shared instance per entry, decoded on the first Hold, shared by every holder at
// that moment and freed when the last one lets go. A 32-bit address space cannot keep every table decoded for the whole
// session: a store that only joins or indexes a table drops its handle when it is done, a store that reads it for as
// long as it lives keeps the handle.

#pragma once

#include "catalog/CatalogEntry.hpp"
#include "table/Db2Table.hpp"

#include <memory>
#include <string>
#include <utility>

namespace wxl_db2::catalog
{
    /// A handle to an entry's decoded table. An empty handle (the table was not read, or was let go) reads as a table
    /// of no row and no field, so an optional table needs no test before each read. Pointers to rows stay valid while
    /// a handle to their table is held.
    class Held
    {
    public:
        Held() = default;
        explicit Held(std::shared_ptr<const Table> table) noexcept : m_table(std::move(table)) {}

        /// Whether a table is held.
        explicit operator bool() const noexcept { return m_table != nullptr; }
        const Table& operator*() const noexcept { return m_table ? *m_table : Empty(); }
        const Table* operator->() const noexcept { return &**this; }

        /// The table, null when none is held.
        const Table* Get() const noexcept { return m_table.get(); }
        /// Lets go of the table; the last handle to let go frees it.
        void Reset() noexcept { m_table.reset(); }

    private:
        static const Table& Empty() noexcept;

        std::shared_ptr<const Table> m_table;
    };

    /// The decoded table of `entry`. The first call reads and decodes it (from the calling thread), or takes what
    /// Prefetch decoded; a call while a handle is held, from any thread, gets the same instance; a call after every
    /// handle is gone decodes it again. An empty handle when the table cannot be read or decoded, `error` the reason: a
    /// refusal is kept for the process, so a table that failed once is not read again at each call. An entry outside the
    /// catalogue (a test's) must have an id of its own: the id keys the shared state. `absent`, when given, is true when the
    /// table is empty because its file could not be read, false when it was read and refused (or is held).
    Held Hold(const Entry& entry, std::string* error = nullptr, bool* absent = nullptr);

    /// Reads `entry`'s file on the calling thread (the client's files: the main thread only) and decodes it on a worker;
    /// the next Hold waits for it. False when the file cannot be read or the table failed before; true also when the
    /// table is already held or already being prefetched.
    bool Prefetch(const Entry& entry);

    /// Checks every definition of the catalogue as one set (ValidateDefinitions): the relations name tables across
    /// domains, so a subset would not validate. Hold and Prefetch refuse every entry when this is false. The check runs
    /// once; later calls repeat its answer.
    bool ValidateCatalog(std::string* error = nullptr);
}
