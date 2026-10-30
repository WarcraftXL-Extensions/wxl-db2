// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-db2: what every translation unit of this DLL shares: its log and its installers.

#pragma once

#include "wxl/Extension.hpp"

namespace wxl_db2
{
    bool InstallLightStore(); // schemas/LightStore.cpp
}

#define WLOG_TRACE(...) ::wxl::Log(WXL_LOG_TRACE, __VA_ARGS__)
#define WLOG_DEBUG(...) ::wxl::Log(WXL_LOG_DEBUG, __VA_ARGS__)
#define WLOG_INFO(...)  ::wxl::Log(WXL_LOG_INFO, __VA_ARGS__)
#define WLOG_WARN(...)  ::wxl::Log(WXL_LOG_WARN, __VA_ARGS__)
#define WLOG_ERROR(...) ::wxl::Log(WXL_LOG_ERROR, __VA_ARGS__)
