#include "Log.h"
#include "PrintHelpers.h"
#include "fmt/format.h"
#include <array>
#include <cstdio>
#include <cstdarg>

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

void Log::info(const char* expression, ...)
{
    std::va_list arg;
    va_start(arg, expression);
    print("", expression, arg);
    va_end(arg);
}

void Log::warn(const char* expression, ...)
{
    std::va_list arg;
    va_start(arg, expression);
    print("Warning: ", expression, arg);
    va_end(arg);
}

void Log::error(const char* fileName, int line, const char* expression, ...)
{
    std::string message{
        fmt::format("Error at file: {}, line: {}, during tick: {}\n", fileName,
                    line, getCurrentTick())};

    std::va_list arg;
    va_start(arg, expression);
    appendFormatted(message, expression, arg);
    va_end(arg);
    message += '\n';

    write(message, getConsoleErrorStream());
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

void Log::print(const char* prefix, const char* expression, std::va_list arg)
{
    // If there's nowhere to write to, skip formatting the message.
    std::FILE* consoleStream{getConsoleStream()};
    if ((logFilePtr == nullptr) && (consoleStream == nullptr)) {
        return;
    }

    std::string message{fmt::format("Tick {}: {}", getCurrentTick(), prefix)};
    appendFormatted(message, expression, arg);
    message += '\n';

    write(message, consoleStream);
}

void Log::appendFormatted(std::string& message, const char* expression,
                          std::va_list arg)
{
    // Copy the va_list in case we need to format twice, since it's undefined
    // to use it twice.
    std::va_list argCopy;
    va_copy(argCopy, arg);

    // Try to format into a stack buffer that's large enough for most messages.
    std::array<char, 1024> buffer{};
    int length{std::vsnprintf(buffer.data(), buffer.size(), expression, arg)};
    if (length < 0) {
        // Failed to format. The raw expression is better than nothing.
        message += expression;
    }
    else if (static_cast<std::size_t>(length) < buffer.size()) {
        message.append(buffer.data(), length);
    }
    else {
        // The message didn't fit. Format it directly into the string.
        // Note: vsnprintf's size includes the null terminator, which lands on
        //       the string's own terminator.
        std::size_t oldSize{message.size()};
        message.resize(oldSize + length);
        std::vsnprintf(message.data() + oldSize,
                       static_cast<std::size_t>(length) + 1, expression,
                       argCopy);
    }

    va_end(argCopy);
}

void Log::write(std::string_view message, std::FILE* consoleStream)
{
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
