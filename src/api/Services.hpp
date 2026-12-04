// SPDX-License-Identifier: GPL-3.0-or-later
// The traits of wxl-db2's tables, so `Service<WXL_LightApi> light;` finds them; Fdid and Db2Tables have their wrappers.

#pragma once

#include "AppearanceApi.h"
#include "Db2Api.h"
#include "Db2Tables.hpp"
#include "Fdid.hpp"
#include "LightApi.h"
#include "ModelDataApi.h"
#include "SoundApi.h"

#include <wxl/Service.hpp>

template <>
struct wxl::ServiceTraits<WXL_Db2Api>
{
    using Table                           = WXL_Db2Api;
    static constexpr const char* kName    = "wxl.db2";
    static constexpr uint32_t    kVersion = WXL_DB2_API_VERSION;
};

template <>
struct wxl::ServiceTraits<wxl_db2::Db2Tables>
{
    using Table                           = WXL_Db2Api;
    static constexpr const char* kName    = "wxl.db2";
    static constexpr uint32_t    kVersion = WXL_DB2_API_VERSION;
};

template <>
struct wxl::ServiceTraits<WXL_LightApi>
{
    using Table                           = WXL_LightApi;
    static constexpr const char* kName    = "wxl.light";
    static constexpr uint32_t    kVersion = WXL_LIGHT_API_VERSION;
};

template <>
struct wxl::ServiceTraits<WXL_ModelDataApi>
{
    using Table                           = WXL_ModelDataApi;
    static constexpr const char* kName    = "wxl.modeldata";
    static constexpr uint32_t    kVersion = WXL_MODEL_DATA_API_VERSION;
};

template <>
struct wxl::ServiceTraits<WXL_AppearanceApi>
{
    using Table                           = WXL_AppearanceApi;
    static constexpr const char* kName    = "wxl.appearance";
    static constexpr uint32_t    kVersion = WXL_APPEARANCE_API_VERSION;
};

template <>
struct wxl::ServiceTraits<WXL_SoundApi>
{
    using Table                           = WXL_SoundApi;
    static constexpr const char* kName    = "wxl.sound";
    static constexpr uint32_t    kVersion = WXL_SOUND_API_VERSION;
};
