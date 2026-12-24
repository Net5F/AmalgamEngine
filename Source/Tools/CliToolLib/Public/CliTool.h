#pragma once

#include "CommandDef.h"
#include "CommandArgs.h"
#include "CommandError.h"
#include "nlohmann/json.hpp"
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace AM
{
namespace CliTool
{
/**
 * A command line tool made of git-style commands, e.g.
 * "ResourceTool [global options] <command> [arguments] [options]".
 *
 * Usage: Register your global options and commands, set the session
 * callbacks, then "return tool.run(argc, argv);" from main().
 *
 * Conventions (shared by every tool that uses this class):
 *   - Fully non-interactive. Nothing is ever prompted for.
 *   - "--help", "help", and "help <command>" show help. With --json, help is
 *     printed as a JSON description of the tool's commands.
 *   - "--json": stdout will contain exactly one JSON document, either
 *     {"result": ...} or {"error": {"kind": ..., "message": ...}}.
 *     Without it, results go to stdout as text and errors go to stderr.
 *   - "--verbose": engine log output is written to stderr. Otherwise, only
 *     engine errors are written (to stderr).
 *   - Exit codes: 0 on success, 1 on a usage error, 2 if the command failed.
 *   - "run <file>" (or "run -" for stdin) runs one command per line, in a
 *     single session. It stops at the first failure, in which case the
 *     session isn't ended (e.g. ResourceTool doesn't save). See
 *     BatchLineTokenizer.h for the line syntax.
 *   - Global options may appear anywhere on the command line, but not inside
 *     a batch file.
 *   - "--name=value" and "--name value" are equivalent. "--" ends option
 *     parsing for the command, so later arguments may begin with "--".
 */
class CliTool
{
public:
    CliTool(std::string_view inName, std::string_view inDescription);

    /**
     * Adds an option that applies to every command, e.g. "--resources <dir>".
     * Its value is available through the CommandArgs given to session
     * callbacks and command handlers.
     */
    void addGlobalOption(const OptionDef& optionDef);

    /**
     * Adds a command.
     */
    void addCommand(const CommandDef& commandDef);

    /**
     * Sets a callback to run once before the first command (e.g. to load
     * data). Isn't called for help.
     * The given args only contain global options.
     * Throw a CommandError to fail.
     */
    void setOnBeginSession(
        std::function<void(const CommandArgs& globalArgs)> inOnBeginSession);

    /**
     * Sets a callback to run once after every command has succeeded (e.g. to
     * save data). Isn't called if a command fails.
     * Throw a CommandError to fail.
     */
    void setOnEndSession(std::function<void()> inOnEndSession);

    /**
     * Parses the given command line, runs the requested command(s), and
     * prints the result.
     *
     * @return The process exit code.
     */
    int run(int argc, char** argv);

private:
    // Built-in global options.
    inline static const OptionDef JSON_OPTION{"json", "",
                                              "Print the result as JSON."};
    inline static const OptionDef VERBOSE_OPTION{
        "verbose", "", "Print engine log output to stderr."};
    inline static const OptionDef HELP_OPTION{"help", "", "Show help."};

    // Built-in commands. These are handled by CliTool itself.
    static constexpr const char* HELP_COMMAND_NAME{"help"};
    static constexpr const char* RUN_COMMAND_NAME{"run"};

    /** A failed command, as reported to the user. */
    struct Failure {
        ErrorKind kind{};
        std::string message{};
        /** If the failure happened in a batch, the 1-based line number. */
        std::optional<std::size_t> line{};
        /** If the failure happened in a batch, the line's text. */
        std::string lineText{};
    };

    /** A completed batch command. */
    struct BatchResult {
        std::size_t line{};
        std::string lineText{};
        nlohmann::ordered_json result{};
    };

    /**
     * Removes any global options from the given arguments and returns them.
     */
    CommandArgs extractGlobalArgs(std::vector<std::string>& args) const;

    /**
     * Parses the given command arguments against the given command's
     * definition, adding them to a copy of the given global args.
     */
    CommandArgs parseCommandArgs(const CommandDef& commandDef,
                                 const std::vector<std::string>& args,
                                 const CommandArgs& globalArgs) const;

    const CommandDef& findCommand(std::string_view commandName) const;
    const OptionDef* findGlobalOption(std::string_view optionName) const;

    /** Handles "help" and "--help". */
    int runHelp(const std::string* commandName);

    /** Runs a single, non-batch command. */
    int runSingle(const CommandDef& commandDef,
                  const std::vector<std::string>& commandArgs,
                  const CommandArgs& globalArgs);

    /** Runs "run <file>". */
    int runBatch(const std::vector<std::string>& commandArgs,
                 const CommandArgs& globalArgs);

    /** Reads every line from the given file, or stdin if path == "-". */
    std::vector<std::string> readBatchLines(const std::string& path) const;

    /** Prints a command's result. */
    void printResult(const CommandDef& commandDef,
                     const nlohmann::ordered_json& result) const;

    /**
     * Prints the given failure and returns the matching exit code.
     * @param completed If non-null, the batch commands that completed before
     *                  the failure.
     */
    int printFailure(const Failure& failure,
                     const std::vector<BatchResult>* completed) const;

    std::string getToolUsage() const;
    std::string getCommandUsage(const CommandDef& commandDef) const;
    std::string getToolHelpText() const;
    std::string getCommandHelpText(const CommandDef& commandDef) const;
    nlohmann::ordered_json
        getCommandHelpJson(const CommandDef& commandDef) const;

    /** Returns true if the given argument looks like an option ("--x"). */
    bool isOption(std::string_view arg) const;

    /** Splits "--name=value" into name and (optional) value. */
    std::pair<std::string, std::optional<std::string>>
        splitOption(std::string_view arg) const;

    std::string formatOptionUsage(const OptionDef& optionDef) const;

    /** Appends aligned "  left  right" lines. */
    void appendTwoColumnLines(
        std::string& output,
        const std::vector<std::pair<std::string, std::string>>& lines) const;

    nlohmann::ordered_json toJson(const OptionDef& optionDef) const;

    /**
     * Prints the given UTF-8 text to the given stream, and flushes it.
     *
     * We use fmt::print() because it properly prints non-ASCII text to the
     * Windows console. It throws on failure, but a printing issue (e.g. a
     * closed pipe) shouldn't interrupt a command or batch, so we handle that
     * here.
     */
    void printText(std::FILE* stream, std::string_view text) const;

    /** Prints the given JSON to stdout. */
    void printJson(const nlohmann::ordered_json& json) const;

    std::string name;
    std::string description;
    std::vector<OptionDef> globalOptions;
    std::vector<CommandDef> commands;
    std::function<void(const CommandArgs& globalArgs)> onBeginSession;
    std::function<void()> onEndSession;

    /** If true, print output as JSON. */
    bool jsonOutput;
};

} // End namespace CliTool
} // End namespace AM
