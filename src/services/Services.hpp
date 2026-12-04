// SPDX-License-Identifier: GPL-3.0-or-later
// The services this extension publishes; each function publishes one table of src/api/.

#pragma once

namespace wxl_db2
{
    void PublishDb2();        // wxl.db2, api/Db2Api.h
    void PublishFdid();       // wxl.fdid, api/FdidApi.h
    void PublishLight();      // wxl.light, wxl/abi/Light.h (SDK)
    void PublishModelData();  // wxl.modeldata, api/ModelDataApi.h
    void PublishAppearance(); // wxl.appearance, api/AppearanceApi.h
    void PublishSound();      // wxl.sound, api/SoundApi.h
}
