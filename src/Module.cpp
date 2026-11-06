// SPDX-License-Identifier: GPL-3.0-or-later
// The extension's entry: the native table loads, its services and the per-frame light refresh.

#include "Db2Settings.settings.hpp"
#include "names/PackNames.hpp"
#include "native/Install.hpp"
#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"

#include "wxl/wxl.hpp"

using namespace wxl;

class Db2 : public Extension
{
    Settings<Db2Settings> m_settings;

    void OnStart() override
    {
        m_settings.Start();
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
