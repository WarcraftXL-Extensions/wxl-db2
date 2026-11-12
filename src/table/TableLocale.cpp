// SPDX-License-Identifier: GPL-3.0-or-later
// The language of the tables' texts: the client's locale, as GetLocale gives it, and the locale's files.

#include "TableLocale.hpp"

#include "wxl/offsets/free/S.hpp"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>

namespace wxl_db2::locale
{
    namespace
    {
        // The client's names, in its order (Client.cpp s_iniLocaleNames 0x00AD2FE0); the DB2 header's locale bit is
        // 1 << index (wowdev TextWowEnum, same order; enUS 0x1 and frFR 0x4 measured on the 12.1.7 files).
        constexpr const char* kNames[] = {"enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW", "esES", "esMX", "ruRU"};
        constexpr int kCount = static_cast<int>(sizeof kNames / sizeof kNames[0]);

        bool g_on = false;
        LogFn g_log = nullptr;
        bool g_test = false;
        std::string g_testName;

        std::once_flag g_resolved;
        std::string g_current;
        std::mutex g_noteLock;
        std::set<std::string, std::less<>> g_noted;

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        /// What Script_GetLocale (0x004DBFD0) pushes: s_iniLocaleNames[s_locale], s_locale (0x00B38C5C) written by
        /// InitializeWowConfig (0x00405DD0) before the tables load. The locale CVar (s_localeCode 0x00C5DE88) is only logged.
        void ResolveFromClient()
        {
            const int32_t index = *reinterpret_cast<const int32_t*>(wxl::offsets::s_locale);
            const char* const* names = reinterpret_cast<const char* const*>(wxl::offsets::s_iniLocaleNames);
            const char* name = index >= 0 && index < kCount ? names[index] : nullptr;
            char code[5] = {};
            std::memcpy(code, reinterpret_cast<const char*>(wxl::offsets::s_localeCode), 4);

            char text[400];
            if (!name || Index(name) < 0)
            {
                std::snprintf(text, sizeof text,
                              "texts: locale unknown (s_locale %d; CVar locale \"%s\"): every table from its own file (enUS)",
                              index, code);
                Log(true, text);
                return;
            }
            g_current = std::strcmp(name, "enUS") == 0 ? std::string() : std::string(name);
            std::snprintf(text, sizeof text,
                          "texts: locale %s (GetLocale: s_iniLocaleNames[s_locale], s_locale %d; CVar locale \"%s\"): %s", name,
                          index, code,
                          g_current.empty() ? "every table from its own file (enUS)"
                                            : ("tables read from DBFilesClient\\" + g_current + "\\ first (setting LocalizedTables)").c_str());
            Log(false, text);
        }
    }

    void Configure(bool on, LogFn log)
    {
        g_on = on;
        g_log = log;
        if (!on)
            Log(false, "texts: localized tables off (LocalizedTables): every table from its own file (enUS)");
    }

    void SetLocaleForTest(const char* name)
    {
        g_test = name != nullptr;
        g_testName = name && std::strcmp(name, "enUS") != 0 ? name : "";
        std::lock_guard lock(g_noteLock);
        g_noted.clear();
    }

    const std::string& Current()
    {
        static const std::string kNone;
        if (g_test)
            return g_testName;
        if (!g_on)
            return kNone;
        std::call_once(g_resolved, ResolveFromClient);
        return g_current;
    }

    int Index(std::string_view name)
    {
        for (int i = 0; i < kCount; ++i)
            if (name == kNames[i])
                return i;
        return -1;
    }

    bool HeaderLocale(const uint8_t* bytes, size_t size, uint32_t& locale)
    {
        // WDC5: magic, version, 128-byte schema string, then the WDC3 fields; locale is the ninth 32-bit field.
        size_t at = 0;
        if (size >= 4 && std::memcmp(bytes, "WDC5", 4) == 0)
            at = 4 + 4 + 128 + 8 * 4;
        else if (size >= 4 && (std::memcmp(bytes, "WDC3", 4) == 0 || std::memcmp(bytes, "WDC4", 4) == 0))
            at = 4 + 8 * 4;
        else
            return false;
        if (size < at + 4)
            return false;
        std::memcpy(&locale, bytes + at, 4);
        return true;
    }

    std::string LocalizedPath(std::string_view path, std::string_view name)
    {
        const size_t slash = path.find_last_of("\\/");
        const size_t file = slash == std::string_view::npos ? 0 : slash + 1;
        std::string out(path.substr(0, file));
        out.append(name).append("\\").append(path.substr(file));
        return out;
    }

    bool Accept(const uint8_t* bytes, size_t size, std::string_view name, std::string* why)
    {
        const int index = Index(name);
        uint32_t locale = 0;
        if (index < 0 || !HeaderLocale(bytes, size, locale))
        {
            if (why)
                *why = "not a WDC3/4/5 file";
            return false;
        }
        const uint32_t wanted = 1u << index;
        if (locale == wanted)
            return true;
        if (why)
        {
            char text[96];
            std::snprintf(text, sizeof text, "header locale 0x%X, %.*s is 0x%X", locale, static_cast<int>(name.size()),
                          name.data(), wanted);
            *why = text;
        }
        return false;
    }

    void Note(std::string_view path, bool localized, std::string_view why)
    {
        {
            std::lock_guard lock(g_noteLock);
            if (!g_noted.emplace(path).second)
                return;
        }
        char text[400];
        if (localized)
            std::snprintf(text, sizeof text, "texts: %.*s read in %s", static_cast<int>(path.size()), path.data(),
                          Current().c_str());
        else
            std::snprintf(text, sizeof text, "texts: %.*s in enUS (%.*s)", static_cast<int>(path.size()), path.data(),
                          static_cast<int>(why.size()), why.data());
        Log(!localized && !why.starts_with("no "), text);
    }
}
