// SPDX-License-Identifier: GPL-3.0-or-later
// Loading a WDC1/2/3 table and indexing its records by id.

#include "Wdc123File.hpp"

#include "decode/Wdc123Decode.hpp"
#include "io/ClientFile.hpp"

#include "wxl/Extension.hpp"

#include <algorithm>
#include <string>

namespace wxl_db2
{
    bool Wdc123File::Load(const char* fileName)
    {
        if (m_loaded) return true;
        const std::string path = std::string("DBFilesClient\\") + fileName;
        std::vector<uint8_t> bytes;
        if (!ReadLooseFile(path, bytes) && !ReadArchiveFile(path, bytes))
        {
            wxl::Log(WXL_LOG_INFO, "DB2: %s not found", fileName);
            return false;
        }
        return LoadBytes(bytes.data(), static_cast<uint32_t>(bytes.size()), fileName);
    }

    bool Wdc123File::LoadBytes(const uint8_t* data, uint32_t size, const char* nameForLog)
    {
        if (!data || size < sizeof(uint32_t))
        {
            wxl::Log(WXL_LOG_WARN, "DB2: empty/short data for %s", nameForLog);
            return false;
        }

        wdc123::Decoded decoded;
        if (!wdc123::Decode(data, size, decoded, m_stringSlots))
        {
            wxl::Log(WXL_LOG_ERROR, "DB2: %s is not a supported DB2 (WDC1/2/3) / malformed", nameForLog);
            return false;
        }
        if (decoded.rowSize != m_rowSize)
        {
            wxl::Log(WXL_LOG_ERROR, "DB2: %s decoded record size %u != definition %u%s", nameForLog, decoded.rowSize,
                     m_rowSize, decoded.hasRelationship ? " (note: a trailing relationship column is appended)" : "");
            return false;
        }

        m_records = std::move(decoded.records);
        m_ids = std::move(decoded.ids);
        m_strings = std::move(decoded.strings);
        m_rowById.reserve(m_ids.size());
        for (uint32_t i = 0; i < m_ids.size(); ++i) m_rowById[m_ids[i]] = i;
        m_loaded = true;

        const auto [minId, maxId] = std::minmax_element(m_ids.begin(), m_ids.end());
        wxl::Log(WXL_LOG_INFO, "DB2: loaded %s (%u rows, id %d..%d)", nameForLog, RowCount(), *minId, *maxId);
        return true;
    }

    const void* Wdc123File::RowById(int32_t id) const
    {
        const auto it = m_rowById.find(id);
        if (it == m_rowById.end()) return nullptr;
        return m_records.data() + static_cast<size_t>(it->second) * m_rowSize;
    }

    const void* Wdc123File::RowByIndex(uint32_t index) const
    {
        if (index >= RowCount()) return nullptr;
        return m_records.data() + static_cast<size_t>(index) * m_rowSize;
    }

    const char* Wdc123File::Str(uint32_t offset) const
    {
        if (offset >= m_strings.size()) return "";
        return m_strings.data() + offset;
    }
}
