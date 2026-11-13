// SPDX-License-Identifier: GPL-3.0-or-later
// Milliseconds for the load lines: how long a table's file took to read, to decode, to join.

#pragma once

#include <chrono>

namespace wxl_db2
{
    /// Started when made; Ms() reads it, Lap() reads it and starts it again.
    class Stopwatch
    {
    public:
        double Ms() const noexcept { return std::chrono::duration<double, std::milli>(Clock::now() - m_start).count(); }

        double Lap() noexcept
        {
            const Clock::time_point now = Clock::now();
            const double ms = std::chrono::duration<double, std::milli>(now - m_start).count();
            m_start = now;
            return ms;
        }

    private:
        using Clock = std::chrono::steady_clock;
        Clock::time_point m_start = Clock::now();
    };
}
