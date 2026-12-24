#include "CliTool.h"
#include "OutputFormatter.h"
#include "BatchLineTokenizer.h"
#include "Log.h"
#include "fmt/format.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <system_error>

namespace AM
{
namespace CliTool
{
CliTool::CliTool(std::string_view inName, std::string_view inDescription)
: name{inName}
, description{inDescription}
, globalOptions{JSON_OPTION, VERBOSE_OPTION, HELP_OPTION}
, commands{}
, onBeginSession{}
, onEndSession{}
, jsonOutput{false}
{
    // Add the built-in commands (so they show up in help).
    commands.push_back(CommandDef{
        .name{HELP_COMMAND_NAME},
        .summary{"Show help for the tool, or for the given command."},
        .description{"Usage: help [<command>]"}});
    commands.push_back(CommandDef{
        .name{RUN_COMMAND_NAME},
        .summary{"Run commands from a file (or \"-\" for stdin), one per "
                 "line, as a single batch."},
        .description{
            "Stops at the first command that fails. If any command fails, "
            "the batch isn't completed (e.g. ResourceTool doesn't save).\n"
            "Syntax: One command per line, without the tool name. Arguments "
            "are separated by whitespace. Use double quotes for arguments "
            "that contain whitespace (inside quotes, use \\\" for a quote and "
            "\\\\ for a backslash). Lines that start with # are comments. "
            "Global options (e.g. --json) go on the \"run\" command line, not "
            "in the file."},
        .positionals{{"file", "The file to read, or \"-\" for stdin."}}});
}

void CliTool::addGlobalOption(const OptionDef& optionDef)
{
    globalOptions.push_back(optionDef);
}

void CliTool::addCommand(const CommandDef& commandDef)
{
    commands.push_back(commandDef);
}

void CliTool::setOnBeginSession(
    std::function<void(const CommandArgs& globalArgs)> inOnBeginSession)
{
    onBeginSession = std::move(inOnBeginSession);
}

void CliTool::setOnEndSession(std::function<void()> inOnEndSession)
{
    onEndSession = std::move(inOnEndSession);
}

int CliTool::run(int argc, char** argv)
{
    std::vector<std::string> args{};
    for (int i{1}; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    // Check for the output-related switches first, so any errors below are
    // reported in the right format.
    // Note: We stop at "--", since anything after it isn't an option.
    for (const std::string& arg : args) {
        if (arg == "--") {
            break;
        }
        else if (arg == "--json") {
            jsonOutput = true;
        }
    }
    bool verbose{std::ranges::any_of(
        args, [](const std::string& arg) { return arg == "--verbose"; })};
    Log::setConsoleOutput(verbose ? Log::ConsoleOutput::Stderr
                                  : Log::ConsoleOutput::StderrErrorsOnly);

    try {
        CommandArgs globalArgs{extractGlobalArgs(args)};

        // If no command was given, show help. If help wasn't asked for, this
        // is a usage error.
        if (args.empty()) {
            if (globalArgs.isSet(HELP_OPTION.name)) {
                return runHelp(nullptr);
            }
            throw CommandError{ErrorKind::Usage,
                               "No command given.\n" + getToolUsage()};
        }

        // Handle "help [<command>]" and "<command> --help".
        const std::string& commandName{args[0]};
        if (commandName == HELP_COMMAND_NAME) {
            if (args.size() > 2) {
                throw CommandError{ErrorKind::Usage, "Usage: help [<command>]"};
            }
            return runHelp((args.size() == 2) ? &(args[1]) : nullptr);
        }
        if (globalArgs.isSet(HELP_OPTION.name)) {
            return runHelp(&commandName);
        }

        // Run the command.
        const CommandDef& commandDef{findCommand(commandName)};
        std::vector<std::string> commandArgs(args.begin() + 1, args.end());
        if (commandName == RUN_COMMAND_NAME) {
            return runBatch(commandArgs, globalArgs);
        }
        else {
            return runSingle(commandDef, commandArgs, globalArgs);
        }
    } catch (CommandError& error) {
        return printFailure({error.getKind(), error.what()}, nullptr);
    } catch (std::exception& exception) {
        return printFailure({ErrorKind::Internal, exception.what()}, nullptr);
    }
}

CommandArgs CliTool::extractGlobalArgs(std::vector<std::string>& args) const
{
    CommandArgs globalArgs{};
    std::vector<std::string> remainingArgs{};

    for (std::size_t i{0}; i < args.size(); ++i) {
        const std::string& arg{args[i]};

        // "--" ends option parsing. Pass it and everything after it through.
        if (arg == "--") {
            remainingArgs.insert(remainingArgs.end(), (args.begin() + i),
                                 args.end());
            break;
        }

        // If this isn't a global option, pass it through.
        if (!isOption(arg)) {
            remainingArgs.push_back(arg);
            continue;
        }
        auto [optionName, inlineValue]{splitOption(arg)};
        const OptionDef* optionDef{findGlobalOption(optionName)};
        if (!optionDef) {
            remainingArgs.push_back(arg);
            continue;
        }

        // Add the global option.
        if (optionDef->valueName.empty()) {
            if (inlineValue) {
                throw CommandError{ErrorKind::Usage,
                                   "--" + optionName
                                       + " doesn't take a value."};
            }
            globalArgs.switches.insert(optionName);
        }
        else if (inlineValue) {
            globalArgs.options[optionName] = *inlineValue;
        }
        else if ((i + 1) < args.size()) {
            globalArgs.options[optionName] = args[i + 1];
            i++;
        }
        else {
            throw CommandError{ErrorKind::Usage,
                               "Missing value for "
                                   + formatOptionUsage(*optionDef) + "."};
        }
    }

    args = std::move(remainingArgs);
    return globalArgs;
}

CommandArgs CliTool::parseCommandArgs(const CommandDef& commandDef,
                                      const std::vector<std::string>& args,
                                      const CommandArgs& globalArgs) const
{
    CommandArgs commandArgs{globalArgs};
    std::vector<std::string> positionals{};
    bool optionsEnded{false};

    for (std::size_t i{0}; i < args.size(); ++i) {
        const std::string& arg{args[i]};

        if (!optionsEnded && (arg == "--")) {
            optionsEnded = true;
            continue;
        }
        if (optionsEnded || !isOption(arg)) {
            positionals.push_back(arg);
            continue;
        }

        // This is an option. Find its definition.
        auto [optionName, inlineValue]{splitOption(arg)};
        if (findGlobalOption(optionName)) {
            // This can only happen in a batch file, since we extract global
            // options from the real command line.
            throw CommandError{ErrorKind::Usage,
                               "Global options (--" + optionName
                                   + ") must be given on the \"run\" "
                                     "command line, not in a batch file."};
        }
        auto optionIt{std::ranges::find_if(
            commandDef.options, [&](const OptionDef& optionDef) {
                return optionDef.name == optionName;
            })};
        if (optionIt == commandDef.options.end()) {
            throw CommandError{ErrorKind::Usage,
                               "Unknown option: --" + optionName + "\n"
                                   + getCommandUsage(commandDef)};
        }

        // Add it.
        if (optionIt->valueName.empty()) {
            if (inlineValue) {
                throw CommandError{ErrorKind::Usage,
                                   "--" + optionName
                                       + " doesn't take a value."};
            }
            commandArgs.switches.insert(optionName);
        }
        else if (inlineValue) {
            commandArgs.options[optionName] = *inlineValue;
        }
        else if ((i + 1) < args.size()) {
            commandArgs.options[optionName] = args[i + 1];
            i++;
        }
        else {
            throw CommandError{ErrorKind::Usage,
                               "Missing value for "
                                   + formatOptionUsage(*optionIt) + "."};
        }
    }

    // Match up the positional arguments.
    if (positionals.size() != commandDef.positionals.size()) {
        throw CommandError{
            ErrorKind::Usage,
            "Expected " + std::to_string(commandDef.positionals.size())
                + " argument(s), got " + std::to_string(positionals.size())
                + ".\n" + getCommandUsage(commandDef)};
    }
    for (std::size_t i{0}; i < positionals.size(); ++i) {
        commandArgs.positionals[commandDef.positionals[i].name]
            = positionals[i];
    }

    return commandArgs;
}

const CommandDef& CliTool::findCommand(std::string_view commandName) const
{
    auto it{std::ranges::find_if(commands, [&](const CommandDef& commandDef) {
        return commandDef.name == commandName;
    })};
    if (it == commands.end()) {
        throw CommandError{ErrorKind::Usage,
                           "Unknown command: " + std::string{commandName}
                               + "\nRun \"" + name
                               + " help\" for a list of commands."};
    }

    return *it;
}

const OptionDef* CliTool::findGlobalOption(std::string_view optionName) const
{
    auto it{
        std::ranges::find_if(globalOptions, [&](const OptionDef& optionDef) {
            return optionDef.name == optionName;
        })};
    return (it != globalOptions.end()) ? &(*it) : nullptr;
}

int CliTool::runHelp(const std::string* commandName)
{
    // Find the command, if one was given (throws if not found).
    const CommandDef* commandDef{commandName ? &(findCommand(*commandName))
                                             : nullptr};

    if (jsonOutput) {
        nlohmann::ordered_json result{};
        if (commandDef) {
            result = getCommandHelpJson(*commandDef);
        }
        else {
            result["tool"] = name;
            result["description"] = description;
            result["globalOptions"] = nlohmann::ordered_json::array();
            for (const OptionDef& optionDef : globalOptions) {
                result["globalOptions"].push_back(toJson(optionDef));
            }
            result["commands"] = nlohmann::ordered_json::array();
            for (const CommandDef& command : commands) {
                result["commands"].push_back(getCommandHelpJson(command));
            }
        }
        printJson({{"result", result}});
    }
    else {
        printText(stdout, commandDef ? getCommandHelpText(*commandDef)
                                     : getToolHelpText());
    }

    return 0;
}

int CliTool::runSingle(const CommandDef& commandDef,
                       const std::vector<std::string>& commandArgs,
                       const CommandArgs& globalArgs)
{
    // Parse the args before starting the session, so usage errors are
    // reported without doing any work.
    CommandArgs args{parseCommandArgs(commandDef, commandArgs, globalArgs)};

    if (onBeginSession) {
        onBeginSession(globalArgs);
    }
    nlohmann::ordered_json result = commandDef.handler(args);
    if (onEndSession) {
        onEndSession();
    }

    printResult(commandDef, result);
    return 0;
}

int CliTool::runBatch(const std::vector<std::string>& commandArgs,
                      const CommandArgs& globalArgs)
{
    const CommandDef& runDef{findCommand(RUN_COMMAND_NAME)};
    CommandArgs runArgs{parseCommandArgs(runDef, commandArgs, globalArgs)};
    std::vector<std::string> lines{readBatchLines(runArgs.get("file"))};

    // Parse every line before running anything, so a usage error anywhere in
    // the file is caught before any changes are made.
    struct ParsedLine {
        std::size_t lineNumber{};
        const CommandDef* commandDef{};
        CommandArgs args{};
    };
    std::vector<ParsedLine> parsedLines{};
    for (std::size_t i{0}; i < lines.size(); ++i) {
        try {
            std::vector<std::string> tokens{
                BatchLineTokenizer::tokenize(lines[i])};
            if (tokens.empty()) {
                continue;
            }

            const std::string& commandName{tokens[0]};
            if ((commandName == RUN_COMMAND_NAME)
                || (commandName == HELP_COMMAND_NAME)) {
                throw CommandError{ErrorKind::Usage,
                                   "\"" + commandName
                                       + "\" can't be used in a batch file."};
            }
            const CommandDef& commandDef{findCommand(commandName)};
            std::vector<std::string> lineArgs(tokens.begin() + 1, tokens.end());
            parsedLines.push_back(
                {(i + 1), &commandDef,
                 parseCommandArgs(commandDef, lineArgs, globalArgs)});
        } catch (CommandError& error) {
            return printFailure(
                {error.getKind(), error.what(), (i + 1), lines[i]}, nullptr);
        }
    }

    // Run each line.
    std::vector<BatchResult> completed{};
    try {
        if (onBeginSession) {
            onBeginSession(globalArgs);
        }
    } catch (CommandError& error) {
        return printFailure({error.getKind(), error.what()}, nullptr);
    }

    for (const ParsedLine& parsedLine : parsedLines) {
        const std::string& lineText{lines[parsedLine.lineNumber - 1]};
        nlohmann::ordered_json result{};
        try {
            result = parsedLine.commandDef->handler(parsedLine.args);
        } catch (CommandError& error) {
            return printFailure({error.getKind(), error.what(),
                                 parsedLine.lineNumber, lineText},
                                &completed);
        } catch (std::exception& exception) {
            return printFailure({ErrorKind::Internal, exception.what(),
                                 parsedLine.lineNumber, lineText},
                                &completed);
        }

        // In text mode, print each result as we go.
        if (!jsonOutput) {
            printText(stdout, fmt::format("> {}\n", lineText));
            printResult(*(parsedLine.commandDef), result);
        }
        completed.push_back(
            {parsedLine.lineNumber, lineText, std::move(result)});
    }

    try {
        if (onEndSession) {
            onEndSession();
        }
    } catch (CommandError& error) {
        return printFailure({error.getKind(), error.what()}, &completed);
    }

    if (jsonOutput) {
        nlohmann::ordered_json results = nlohmann::ordered_json::array();
        for (const BatchResult& batchResult : completed) {
            results.push_back({{"line", batchResult.line},
                               {"command", batchResult.lineText},
                               {"result", batchResult.result}});
        }
        printJson({{"result", results}});
    }
    else {
        printText(stdout, fmt::format("Batch completed: {} command(s).\n",
                                      completed.size()));
    }

    return 0;
}

std::vector<std::string> CliTool::readBatchLines(const std::string& path) const
{
    std::vector<std::string> lines{};
    auto readLines = [&](std::istream& stream) {
        std::string line{};
        while (std::getline(stream, line)) {
            // Handle CRLF line endings.
            if (!(line.empty()) && (line.back() == '\r')) {
                line.pop_back();
            }
            lines.push_back(line);
        }
    };

    if (path == "-") {
        readLines(std::cin);
    }
    else {
        std::ifstream file{path};
        if (!(file.is_open())) {
            throw CommandError{ErrorKind::IO,
                               "Failed to open batch file: " + path};
        }
        readLines(file);
    }

    return lines;
}

void CliTool::printResult(const CommandDef& commandDef,
                          const nlohmann::ordered_json& result) const
{
    if (jsonOutput) {
        printJson({{"result", result}});
    }
    else {
        std::string text{commandDef.formatText
                             ? commandDef.formatText(result)
                             : OutputFormatter::formatGeneric(result)};
        if (!(text.empty()) && (text.back() != '\n')) {
            text += '\n';
        }
        printText(stdout, text);
    }
}

int CliTool::printFailure(const Failure& failure,
                          const std::vector<BatchResult>* completed) const
{
    if (jsonOutput) {
        nlohmann::ordered_json error{{"kind", toString(failure.kind)},
                                     {"message", failure.message}};
        if (failure.line) {
            error["line"] = *(failure.line);
            error["command"] = failure.lineText;
        }

        nlohmann::ordered_json output{{"error", error}};
        if (completed) {
            output["completed"] = nlohmann::ordered_json::array();
            for (const BatchResult& batchResult : *completed) {
                output["completed"].push_back(
                    {{"line", batchResult.line},
                     {"command", batchResult.lineText},
                     {"result", batchResult.result}});
            }
        }
        printJson(output);
    }
    else {
        if (failure.line) {
            printText(stderr, fmt::format("Error at line {} ({}): {}\n"
                                          "Batch stopped at line {}.\n",
                                          *(failure.line), failure.lineText,
                                          failure.message, *(failure.line)));
        }
        else {
            printText(stderr, fmt::format("Error: {}\n", failure.message));
        }
    }

    return getExitCode(failure.kind);
}

std::string CliTool::getToolUsage() const
{
    return "Usage: " + name + " [global options] <command> [arguments]\n"
           + "Run \"" + name + " help\" for a list of commands.";
}

std::string CliTool::getCommandUsage(const CommandDef& commandDef) const
{
    std::string usage{"Usage: " + name + " [global options] "
                      + commandDef.name};
    for (const PositionalDef& positionalDef : commandDef.positionals) {
        usage += " <" + positionalDef.name + ">";
    }
    for (const OptionDef& optionDef : commandDef.options) {
        usage += " [" + formatOptionUsage(optionDef) + "]";
    }
    return usage;
}

std::string CliTool::getToolHelpText() const
{
    std::string text{name + " - " + description + "\n\n"};
    text += "Usage: " + name + " [global options] <command> [arguments]\n\n";

    text += "Commands:\n";
    std::vector<std::pair<std::string, std::string>> lines{};
    for (const CommandDef& commandDef : commands) {
        std::string left{commandDef.name};
        for (const PositionalDef& positionalDef : commandDef.positionals) {
            left += " <" + positionalDef.name + ">";
        }
        lines.emplace_back(left, commandDef.summary);
    }
    appendTwoColumnLines(text, lines);

    text += "\nGlobal options:\n";
    lines.clear();
    for (const OptionDef& optionDef : globalOptions) {
        lines.emplace_back(formatOptionUsage(optionDef), optionDef.description);
    }
    appendTwoColumnLines(text, lines);

    text += "\nRun \"" + name
            + " help <command>\" for more information on a command.\n";
    return text;
}

std::string CliTool::getCommandHelpText(const CommandDef& commandDef) const
{
    std::string text{getCommandUsage(commandDef) + "\n\n"};
    text += commandDef.summary + "\n";
    if (!(commandDef.description.empty())) {
        text += "\n" + commandDef.description + "\n";
    }

    std::vector<std::pair<std::string, std::string>> lines{};
    if (!(commandDef.positionals.empty())) {
        text += "\nArguments:\n";
        for (const PositionalDef& positionalDef : commandDef.positionals) {
            lines.emplace_back("<" + positionalDef.name + ">",
                               positionalDef.description);
        }
        appendTwoColumnLines(text, lines);
    }

    if (!(commandDef.options.empty())) {
        text += "\nOptions:\n";
        lines.clear();
        for (const OptionDef& optionDef : commandDef.options) {
            lines.emplace_back(formatOptionUsage(optionDef),
                               optionDef.description);
        }
        appendTwoColumnLines(text, lines);
    }

    return text;
}

nlohmann::ordered_json
    CliTool::getCommandHelpJson(const CommandDef& commandDef) const
{
    nlohmann::ordered_json json{{"name", commandDef.name},
                                {"summary", commandDef.summary},
                                {"description", commandDef.description},
                                {"usage", getCommandUsage(commandDef)}};
    json["arguments"] = nlohmann::ordered_json::array();
    for (const PositionalDef& positionalDef : commandDef.positionals) {
        json["arguments"].push_back(
            {{"name", positionalDef.name},
             {"description", positionalDef.description}});
    }
    json["options"] = nlohmann::ordered_json::array();
    for (const OptionDef& optionDef : commandDef.options) {
        json["options"].push_back(toJson(optionDef));
    }
    return json;
}

bool CliTool::isOption(std::string_view arg) const
{
    return arg.starts_with("--") && (arg.size() > 2);
}

std::pair<std::string, std::optional<std::string>>
    CliTool::splitOption(std::string_view arg) const
{
    std::string_view nameAndValue{arg.substr(2)};
    std::size_t equalsIndex{nameAndValue.find('=')};
    if (equalsIndex == std::string_view::npos) {
        return {std::string{nameAndValue}, std::nullopt};
    }

    return {std::string{nameAndValue.substr(0, equalsIndex)},
            std::string{nameAndValue.substr(equalsIndex + 1)}};
}

std::string CliTool::formatOptionUsage(const OptionDef& optionDef) const
{
    std::string usage{"--" + optionDef.name};
    if (!(optionDef.valueName.empty())) {
        usage += " <" + optionDef.valueName + ">";
    }
    return usage;
}

void CliTool::appendTwoColumnLines(
    std::string& output,
    const std::vector<std::pair<std::string, std::string>>& lines) const
{
    std::size_t leftWidth{0};
    for (const auto& [left, right] : lines) {
        leftWidth = std::max(leftWidth, left.size());
    }
    for (const auto& [left, right] : lines) {
        output += "  " + left;
        output.append((leftWidth - left.size() + 3), ' ');
        output += right + "\n";
    }
}

nlohmann::ordered_json CliTool::toJson(const OptionDef& optionDef) const
{
    nlohmann::ordered_json json{{"name", optionDef.name},
                                {"description", optionDef.description}};
    json["value"] = optionDef.valueName.empty()
                        ? nlohmann::ordered_json(nullptr)
                        : nlohmann::ordered_json(optionDef.valueName);
    return json;
}

void CliTool::printText(std::FILE* stream, std::string_view text) const
{
    try {
        fmt::print(stream, "{}", text);
    } catch (const std::system_error&) {
        // Failed to write. There's nothing useful to do.
    } catch (const std::runtime_error&) {
        // The text isn't valid UTF-8, so it can't be converted for the Windows
        // console. Write it as is.
        std::fwrite(text.data(), 1, text.size(), stream);
    }
    std::fflush(stream);
}

void CliTool::printJson(const nlohmann::ordered_json& json) const
{
    printText(stdout, json.dump(2) + "\n");
}

} // End namespace CliTool
} // End namespace AM
