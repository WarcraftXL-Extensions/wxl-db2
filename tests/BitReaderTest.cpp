// SPDX-License-Identifier: GPL-3.0-or-later
// The record bit reader (decode/ByteCursor.hpp) against a bit-by-bit reading of the same bytes: every start bit and every
// width from 0 to 65 in records of 1 to 13 bytes of random bits, read after read, the refusals past the record's end
// included; and the reader never touches a byte past the record (each record copied to the end of its own block).

#include "decode/ByteCursor.hpp"

#include "Check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
    /// The reading the decoder made before 2026-11-14: one bit at a time.
    bool Reference(const uint8_t* data, size_t bits, size_t& at, uint32_t count, uint64_t& out)
    {
        if (count > 64 || at > bits || count > bits - at) return false;
        out = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            const size_t source = at + i;
            out |= static_cast<uint64_t>((data[source >> 3] >> (source & 7)) & 1u) << i;
        }
        at += count;
        return true;
    }
}

int main()
{
    std::mt19937 random(20261114u);
    uint64_t reads = 0, mismatches = 0;
    for (size_t bytes = 1; bytes <= 13; ++bytes)
    {
        // The record at the very end of an allocation of its own: a read past it would fault (or be seen by a checker).
        std::vector<uint8_t> source(bytes);
        for (uint8_t& b : source) b = static_cast<uint8_t>(random());
        std::unique_ptr<uint8_t[]> block(new uint8_t[bytes]);
        std::memcpy(block.get(), source.data(), bytes);
        for (size_t start = 0; start <= bytes * 8; ++start)
            for (uint32_t count = 0; count <= 65; ++count)
            {
                wxl_db2::BitReader reader(block.get(), bytes);
                const bool seek = reader.SeekBit(start);
                size_t at = start;
                uint64_t got = 0xA5A5A5A5A5A5A5A5ull, want = 0;
                const bool ok = seek && reader.Read(count, got);
                const bool wantOk = Reference(source.data(), bytes * 8, at, count, want);
                // The next read goes on from where the first left (or refuses alike).
                uint64_t got2 = 0, want2 = 0;
                const bool ok2 = ok && reader.Read(7, got2);
                const bool wantOk2 = wantOk && Reference(source.data(), bytes * 8, at, 7, want2);
                ++reads;
                if (ok != wantOk || (ok && got != want) || ok2 != wantOk2 || (ok2 && got2 != want2)) ++mismatches;
            }
    }
    test::Check(mismatches == 0, ("BitReader::Read gives the bit-by-bit reading's values and refusals in " +
                                  std::to_string(reads) + " reads (" + std::to_string(mismatches) + " differ)").c_str());
    return test::Result();
}
