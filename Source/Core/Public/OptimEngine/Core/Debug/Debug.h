#pragma once

#include <fmt/base.h>
#include <fmt/color.h>
#include <utility>

namespace Debug
{

template <typename... ARGS>
inline void PrintLn(fmt::format_string<ARGS...> fmt, ARGS&&... args)
{
#if !defined(NDEBUG)
  fmt::println(stdout, fmt, std::forward<ARGS&&>(args)...);
#endif
}

template <typename... ARGS>
inline void Print(fmt::format_string<ARGS...> fmt, ARGS&&... args)
{
#if !defined(NDEBUG)
  fmt::print(stdout, fmt, std::forward<ARGS&&>(args)...);
#endif
}

template <typename... ARGS>
inline void PrintError(fmt::format_string<ARGS...> fmt, ARGS&&... args)
{
#if !defined(NDEBUG)
  fmt::println(stderr, fg(fmt::color::red), fmt, std::forward<ARGS&&>(args)...);
#endif
}

template <typename... ARGS>
inline void PrintWarning(fmt::format_string<ARGS...> fmt, ARGS&&... args)
{
#if !defined(NDEBUG)
  fmt::println(stdout, fg(fmt::color::orange), fmt, std::forward<ARGS&&>(args)...);
#endif
}

}; // namespace Debug
