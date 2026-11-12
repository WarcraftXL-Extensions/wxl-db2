// SPDX-License-Identifier: GPL-3.0-or-later
// What a call under test did: returned, let a C++ exception out, or faulted (an access violation, say).

#pragma once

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
        constexpr unsigned long kCppException = 0xE06D7363;   // MSVC's code for a C++ throw: left to its catch

        /// No object to unwind here: the only kind of function a __try may sit in.
        inline unsigned long Guarded(void (*thunk)(void*), void* context)
        {
            __try
            {
                thunk(context);
            }
            __except (GetExceptionCode() == kCppException ? EXCEPTION_CONTINUE_SEARCH : EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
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
