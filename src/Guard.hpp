// SPDX-License-Identifier: GPL-3.0-or-later
// The last frame of this extension's code before the client's or another extension's: no C++ exception leaves it.
// The client's frames unwind nothing and a service's caller is another module: an exception crossing either ends the
// game. A load refuses its file with a reason of its own; these frames stop what is left (memory running out).

#pragma once

#include "wxl/Log.hpp"

#include <exception>
#include <type_traits>

namespace wxl_db2::guard
{
    /// One line the first time an entry stops an exception: a caller of every frame would repeat it.
    inline void Stopped(const char* where, const char* what, bool& logged) noexcept
    {
        if (logged)
            return;
        logged = true;
        try
        {
            wxl::Log::Error("db2: {} stopped an exception ({}): it answers nothing, the game goes on", where, what);
        }
        catch (...)
        {
        }
    }

    /// Runs `f`; what it throws goes to `failed(text)`, which must not throw, never to the caller. For a load
    /// run once (std::call_once): an exception out of it would leave the flag unset and the load run again.
    template <class F, class G>
    void Contained(F&& f, G&& failed) noexcept
    {
        try
        {
            f();
        }
        catch (const std::exception& e)
        {
            failed(e.what());
        }
        catch (...)
        {
            failed("an exception that is no std::exception");
        }
    }

    template <auto Fn>
    struct Entry;

#if defined(_MSC_VER)
#define WXL_DB2_GUARD_NAME __FUNCSIG__
#else
#define WXL_DB2_GUARD_NAME __PRETTY_FUNCTION__
#endif

#define WXL_DB2_GUARD_ENTRY(convention)                                                                                \
    template <class R, class... A, R(convention* Fn)(A...)>                                                            \
    struct Entry<Fn>                                                                                                   \
    {                                                                                                                  \
        /** `Fn` with its own signature; a value-initialised result (0, null, nothing) when it threw. */               \
        static R convention Call(A... args)                                                                            \
        {                                                                                                              \
            static bool logged = false;                                                                                \
            try                                                                                                        \
            {                                                                                                          \
                return Fn(args...);                                                                                    \
            }                                                                                                          \
            catch (const std::exception& e)                                                                            \
            {                                                                                                          \
                Stopped(WXL_DB2_GUARD_NAME, e.what(), logged);                                                         \
            }                                                                                                          \
            catch (...)                                                                                                \
            {                                                                                                          \
                Stopped(WXL_DB2_GUARD_NAME, "an exception that is no std::exception", logged);                         \
            }                                                                                                          \
            if constexpr (!std::is_void_v<R>)                                                                          \
                return R{};                                                                                            \
        }                                                                                                              \
    };

    // The conventions of the entries: a service's table (__cdecl) and the client's functions replaced (__cdecl,
    // __fastcall standing for __thiscall). One type on a target without them.
    WXL_DB2_GUARD_ENTRY(__cdecl)
#if defined(_M_IX86) || defined(__i386__)
    WXL_DB2_GUARD_ENTRY(__fastcall)
#endif
#undef WXL_DB2_GUARD_ENTRY
}

/// `fn` (a function's name) as an entry no exception leaves: the pointer to publish or to attach in its place.
#define WXL_DB2_ENTRY(fn) (&::wxl_db2::guard::Entry<&fn>::Call)
