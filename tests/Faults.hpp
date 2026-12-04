// SPDX-License-Identifier: GPL-3.0-or-later
// What a call under test did: returned, let a C++ exception out, or faulted (an access violation, say).

#pragma once

#include "wxl/Common.hpp"

#include <windows.h>

#include <cstdio>
#include <exception>
#include <string>
#include <type_traits>

namespace test
{
    struct Ran
    {
        bool threw = false;      // a C++ exception left the call
        bool faulted = false;    // a structured exception stopped it
        unsigned long code = 0;  // the fault's code
        std::string what;        // the exception's text

        bool Clean() const { return !threw && !faulted; }

        std::string Text() const
        {
            if (threw)
                return "an exception left it: " + what;
            if (!faulted)
                return "returned";
            char text[48];
            std::snprintf(text, sizeof text, "faulted (0x%08lX)", code);
            return text;
        }
    };

    namespace detail
    {
        /// Runs `thunk(context)` under the SDK's guard (MSVC's __try, a hand-made frame elsewhere); the fault's
        /// code, or 0. A C++ exception never gets here: Run's own catch ends it first.
        inline unsigned long Guarded(void (*thunk)(void*), void* context)
        {
            WXL_SEH_TRY(::wxl::seh::Catch::Any)
            {
                thunk(context);
            }
            WXL_SEH_EXCEPT
            {
                return WXL_SEH_CODE();
            }
            return 0;
        }
    }

    /// Runs `f`; what stopped it, if anything, instead of ending the test program.
    template <class F>
    Ran Run(F&& f)
    {
        Ran ran;
        struct Context
        {
            std::remove_reference_t<F>* f;
            Ran* ran;
        } context{&f, &ran};
        ran.code = detail::Guarded(
            [](void* p) {
                auto* c = static_cast<Context*>(p);
                try
                {
                    (*c->f)();
                }
                catch (const std::exception& e)
                {
                    c->ran->threw = true;
                    c->ran->what = e.what();
                }
                catch (...)
                {
                    c->ran->threw = true;
                    c->ran->what = "not a std::exception";
                }
            },
            &context);
        ran.faulted = ran.code != 0;
        return ran;
    }
}
