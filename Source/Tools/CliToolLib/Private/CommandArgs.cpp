#include "CommandArgs.h"
#include "CommandError.h"
#include <charconv>
#include <cmath>

namespace AM
{
namespace CliTool
{
const std::string& CommandArgs::get(std::string_view positionalName) const
{
    auto it{positionals.find(positionalName)};
    if (it == positionals.end()) {
        throw CommandError{ErrorKind::Internal,
                           "Tried to get undefined argument: "
                               + std::string{positionalName}};
    }

    return it->second;
}

int CommandArgs::getInt(std::string_view positionalName) const
{
    return parseInt(get(positionalName), positionalName);
}

float CommandArgs::getFloat(std::string_view positionalName) const
{
    return parseFloat(get(positionalName), positionalName);
}

std::optional<std::string>
    CommandArgs::getOption(std::string_view optionName) const
{
    auto it{options.find(optionName)};
    if (it == options.end()) {
        return std::nullopt;
    }

    return it->second;
}

bool CommandArgs::isSet(std::string_view switchName) const
{
    return switches.contains(switchName);
}

int CommandArgs::parseInt(std::string_view value, std::string_view argName)
{
    int result{};
    const char* end{value.data() + value.size()};
    auto [ptr, errorCode]{std::from_chars(value.data(), end, result)};
    if (value.empty() || (errorCode != std::errc{}) || (ptr != end)) {
        throw CommandError{ErrorKind::Usage,
                           "Invalid value for " + std::string{argName} + ": \""
                               + std::string{value}
                               + "\" (expected a whole number)."};
    }

    return result;
}

float CommandArgs::parseFloat(std::string_view value, std::string_view argName)
{
    float result{};
    const char* end{value.data() + value.size()};
    auto [ptr, errorCode]{std::from_chars(value.data(), end, result)};
    if (value.empty() || (errorCode != std::errc{}) || (ptr != end)
        || !std::isfinite(result)) {
        throw CommandError{ErrorKind::Usage, "Invalid value for "
                                                 + std::string{argName} + ": \""
                                                 + std::string{value}
                                                 + "\" (expected a number)."};
    }

    return result;
}

} // End namespace CliTool
} // End namespace AM
