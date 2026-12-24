#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace AM
{
namespace CliTool
{
/**
 * The parsed arguments of a command, including the tool's global options.
 *
 * Accessors throw CommandError on failure: ErrorKind::Usage if the user's
 * input is bad (e.g. a non-numeric value where a number is expected), and
 * ErrorKind::Internal if the name doesn't match the command's definition
 * (a bug in the tool).
 */
class CommandArgs
{
public:
    /**
     * Returns the value of the given positional argument.
     */
    const std::string& get(std::string_view positionalName) const;

    /**
     * Returns the value of the given positional argument, parsed as a number.
     */
    int getInt(std::string_view positionalName) const;
    float getFloat(std::string_view positionalName) const;

    /**
     * Returns the value of the given option, or nullopt if it wasn't given.
     */
    std::optional<std::string> getOption(std::string_view optionName) const;

    /**
     * Returns true if the given switch was given.
     */
    bool isSet(std::string_view switchName) const;

    /**
     * Parses the given value as a number.
     *
     * @param argName The argument that the value came from, for use in the
     *                error message.
     */
    static int parseInt(std::string_view value, std::string_view argName);
    static float parseFloat(std::string_view value, std::string_view argName);

    // Note: These are filled by CliTool. Commands should use the accessors
    //       above.
    std::map<std::string, std::string, std::less<>> positionals{};
    std::map<std::string, std::string, std::less<>> options{};
    std::set<std::string, std::less<>> switches{};
};

} // End namespace CliTool
} // End namespace AM
