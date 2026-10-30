// SPDX-License-Identifier: GPL-3.0-or-later
// The extension's entry: publishes its services and starts the per-frame light refresh.

#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"

#include "wxl/Extension.hpp"

WXL_DECLARE_EXTENSION("wxl-db2", 1)

void AddScripts()
{
    wxl_db2::PublishDb2();
    wxl_db2::PublishFdid();
    wxl_db2::PublishLight();
    wxl_db2::PublishModelData();
    wxl_db2::PublishAppearance();
    wxl_db2::light::InstallRefresh();
    wxl::Log(WXL_LOG_INFO, "DB2 table service + FileDataID resolver + lighting tables + ModelFileData"
                           " + appearance recipes published");
}
