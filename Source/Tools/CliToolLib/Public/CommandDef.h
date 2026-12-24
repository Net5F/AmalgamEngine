#pragma once

#include "nlohmann/json.hpp"
#include <functional>
#include <string>
#include <vector>

namespace AM
{
namespace CliTool
{
class CommandArgs;

/**
 * A required positional argument, e.g. the "<name>" in "add-entity <name>".
 */
struct PositionalDef {
    /** The argument's name, as shown in help and passed to
        CommandArgs::get(). */
    std::string name{};

    /** A one-line description, shown in help. */
    std::string description{};
};

/**
 * A "--name value" option, or a "--name" switch.
 */
struct OptionDef {
    /** The option's name, without the leading "--". */
    std::string name{};

    /** If non-empty, this option takes a value, shown in help as
        "--name <valueName>". If empty, this option is a switch. */
    std::string valueName{};

    /** A one-line description, shown in help. */
    std::string description{};
};

/**
 * A command that a CliTool can run, e.g. "list" in "ResourceTool list
 * sprites".
 */
struct CommandDef {
    /** The command's name, as typed on the command line. */
    std::string name{};

    /** A one-line description, shown in the tool's command list. */
    std::string summary{};

    /** Optional extra text, shown in the command's help after the summary. */
    std::string description{};

    /** The command's positional arguments, in order. All are required. */
    std::vector<PositionalDef> positionals{};

    /** The command's options. */
    std::vector<OptionDef> options{};

    /**
     * Runs the command.
     *
     * @return The command's result. Printed as-is with --json, or formatted
     *         with formatText (if set) or a generic text format otherwise.
     * @throws CommandError If the command fails.
     */
    std::function<nlohmann::ordered_json(const CommandArgs& args)> handler{};

    /**
     * Optional. Formats the given result (as returned by handler) as text for
     * a human reader. If not set, a generic format is used (see
     * OutputFormatter.h).
     */
    std::function<std::string(const nlohmann::ordered_json& result)>
        formatText{};
};

} // End namespace CliTool
} // End namespace AM
