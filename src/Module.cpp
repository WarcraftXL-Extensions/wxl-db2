// SPDX-License-Identifier: GPL-3.0-or-later
// The extension's entry: the native table loads, its services and the per-frame light refresh.

#include "Db2Settings.settings.hpp"
#include "names/PackNames.hpp"
#include "native/Install.hpp"
#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"
#include "table/TableLocale.hpp"

#include "wxl/wxl.hpp"

using namespace wxl;

namespace
{
    void LogTexts(bool warning, const char* text)
    {
        if (warning)
            Log::Warn("{}", text);
        else
            Log::Info("{}", text);
    }
}

class Db2 : public Extension
{
    Settings<Db2Settings> m_settings;

    void OnStart() override
    {
        m_settings.Start();
        // Before any table load: the locale itself is read at the first one (the client sets it after the archives open).
        wxl_db2::locale::Configure(m_settings.Values().LocalizedTables, &LogTexts);
        wxl_db2::InstallNative(m_settings.Values());
        wxl_db2::names::SetListfileFallback(m_settings.Values().ListfileFallback);
        wxl_db2::PublishDb2();
        wxl_db2::PublishFdid();
        wxl_db2::PublishLight();
        wxl_db2::PublishModelData();
        wxl_db2::PublishAppearance();
        wxl_db2::PublishSound();
        wxl_db2::light::InstallRefresh();
        Log::Info("DB2 table service + FileDataID resolver + lighting tables + ModelFileData"
                  " + appearance recipes + sound kits published");
    }
};

Export<Db2> extension;
