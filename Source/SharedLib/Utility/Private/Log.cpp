#include "Log.h"
#include "PrintHelpers.h"
#include "fmt/format.h"
#include <cstdio>
#include <exception>
#include <iterator>

namespace AM
{
const std::atomic<Uint32>* Log::currentTickPtr{nullptr};
std::atomic<bool> Log::tickPtrIsRegistered{false};
std::FILE* Log::logFilePtr{nullptr};
Log::ConsoleOutput Log::consoleOutput{Log::ConsoleOutput::Stdout};

void Log::registerCurrentTickPtr(const std::atomic<Uint32>* inCurrentTickPtr)
{
    currentTickPtr = inCurrentTickPtr;
    tickPtrIsRegistered = true;
}

void Log::enableFileLogging(const std::string& fileName)
{
    // Open the log file.
    logFilePtr = std::fopen(fileName.c_str(), "w");
    if (logFilePtr == nullptr) {
        PrintHelpers::print(getConsoleErrorStream(),
                            "Failed to open log file for writing: " + fileName
                                + "\n");
    }
}

void Log::setConsoleOutput(ConsoleOutput newConsoleOutput)
{
    consoleOutput = newConsoleOutput;
}

Uint32 Log::getCurrentTick()
{
    // If the app hasn't registered a tick count, default to 0.
    if (tickPtrIsRegistered) {
        return *currentTickPtr;
    }
    return 0;
}

void Log::print(std::string_view prefix, fmt::string_view formatString,
                fmt::format_args args)
{
    // If there's nowhere to write to, skip formatting the message.
    std::FILE* consoleStream{getConsoleStream()};
    if ((logFilePtr == nullptr) && (consoleStream == nullptr)) {
        return;
    }

    write(fmt::format("Tick {}: {}", getCurrentTick(), prefix), formatString,
          args, consoleStream);
}

void Log::printError(const char* fileName, int line,
                     fmt::string_view formatString, fmt::format_args args)
{
    write(fmt::format("Error at file: {}, line: {}, during tick: {}\n",
                      fileName, line, getCurrentTick()),
          formatString, args, getConsoleErrorStream());
}

void Log::write(std::string_view prefix, fmt::string_view formatString,
                fmt::format_args args, std::FILE* consoleStream)
{
    fmt::memory_buffer buffer{};
    buffer.append(prefix);

    // Note: Format strings are checked at compile time, but formatting can
    //       still throw (e.g. if given a null const char*). A logging issue
    //       shouldn't interrupt the program, so we handle that here.
    try {
        fmt::vformat_to(std::back_inserter(buffer), formatString, args);
    } catch (const std::exception& e) {
        // Failed to format. The raw format string is better than nothing.
        buffer.resize(prefix.size());
        fmt::format_to(std::back_inserter(buffer), "{} (Failed to format: {})",
                       formatString, e.what());
    }
    buffer.push_back('\n');

    std::string_view message{buffer.data(), buffer.size()};
    if (logFilePtr != nullptr) {
        PrintHelpers::print(logFilePtr, message);
    }
    if (consoleStream != nullptr) {
        PrintHelpers::print(consoleStream, message);
    }
}

std::FILE* Log::getConsoleStream()
{
    switch (consoleOutput) {
        case ConsoleOutput::Stdout:
            return stdout;
        case ConsoleOutput::Stderr:
            return stderr;
        case ConsoleOutput::StderrErrorsOnly:
            return nullptr;
    }
    return stdout;
}

std::FILE* Log::getConsoleErrorStream()
{
    return (consoleOutput == ConsoleOutput::Stdout) ? stdout : stderr;
}

} // namespace AM
