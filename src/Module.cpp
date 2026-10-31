// SPDX-License-Identifier: GPL-3.0-or-later
// The extension's entry: publishes its services and starts the per-frame light refresh.

#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"

#include "wxl/wxl.hpp"

using namespace wxl;

class Db2 : public Extension
{
    void OnStart() override
    {
        wxl_db2::PublishDb2();
        wxl_db2::PublishFdid();
        wxl_db2::PublishLight();
        wxl_db2::PublishModelData();
        wxl_db2::PublishAppearance();
        wxl_db2::light::InstallRefresh();
        Log::Info("DB2 table service + FileDataID resolver + lighting tables + ModelFileData"
                  " + appearance recipes published");
    }
};

Export<Db2> extension;
