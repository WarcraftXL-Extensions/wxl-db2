// SPDX-License-Identifier: GPL-3.0-or-later
// The decoders' one way to refuse: record why, return false.

#pragma once

#include <string>
#include <string_view>

namespace wxl_db2
{
    inline bool Fail(std::string* error, std::string_view message)
    {
        if (error) error->assign(message);
        return false;
    }
}
