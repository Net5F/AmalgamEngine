#pragma once

#include "fmt/base.h"
#include <cstddef>
#include <type_traits>

namespace AM
{
/**
 * Used by Log to check format strings against their arguments at compile time.
 *
 * Wraps fmt::format_string, which errors if an argument is missing or has the
 * wrong type. We add:
 *   An error if an argument isn't used. This catches printf-style strings,
 *   e.g. LOG_INFO("%d", value).
 *
 *   Support for enums (including entt::entity). fmt doesn't support them, so
 *   we convert them to their underlying integer type.
 */
template<typename... Args>
class LogFormatString
{
private:
    /** The type that we pass to fmt for a given argument type. */
    template<typename T>
    struct FormatArg {
        using type = const T&;
    };
    template<typename T>
        requires std::is_enum_v<T>
    struct FormatArg<T> {
        using type = std::underlying_type_t<T>;
    };

public:
    template<std::size_t N>
    consteval LogFormatString(const char (&string)[N])
    : formatString{string}
    {
        // Count the replacement fields, skipping escaped braces ("{{").
        std::size_t fieldCount{0};
        for (std::size_t i{0}; i < N; ++i) {
            if (string[i] == '{') {
                if (string[i + 1] == '{') {
                    ++i;
                }
                else {
                    ++fieldCount;
                }
            }
        }

        // Note: This function isn't constexpr, so calling it is an error.
        if (fieldCount < sizeof...(Args)) {
            errorLogArgumentIsNotUsedByFormatString();
        }
    }

    fmt::string_view get() const { return formatString.get(); }

    /**
     * Packs the given arguments so they can be passed to a non-template
     * function as fmt::format_args.
     *
     * Note: The result refers to the arguments, so it must be used within the
     *       same expression.
     */
    static auto packArgs(const Args&... args)
    {
        // Note: make_format_args() doesn't accept temporaries (which converted
        //       enums are), so we go through a lambda to give them names.
        return [](const auto&... formatArgs) {
            return fmt::make_format_args(formatArgs...);
        }(static_cast<typename FormatArg<Args>::type>(args)...);
    }

private:
    static void errorLogArgumentIsNotUsedByFormatString() {}

    fmt::format_string<typename FormatArg<Args>::type...> formatString;
};

} // End namespace AM
