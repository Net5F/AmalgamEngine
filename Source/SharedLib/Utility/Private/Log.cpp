#include "Log.h"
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
    Uint32 currentTick{getCurrentTick()};

    // Get the va_list into arg.
    std::va_list arg;
    va_start(arg, expression);

    // If enabled, write to file.
    if (logFilePtr != nullptr) {
        // Copy the va_list since it's undefined to use it twice.
        std::va_list argCopy;
        va_copy(argCopy, arg);

        std::fprintf(logFilePtr,
                     "Error at file: %s, line: %d, during tick: %u\n", fileName,
                     line, currentTick);
        std::vfprintf(logFilePtr, expression, argCopy);
        std::fprintf(logFilePtr, "\n");
        std::fflush(logFilePtr);

        va_end(argCopy);
    }

    // Write to the console.
    std::FILE* consoleErrorStream{getConsoleErrorStream()};
    std::fprintf(consoleErrorStream,
                 "Error at file: %s, line: %d, during tick: %u\n", fileName,
                 line, currentTick);
    std::vfprintf(consoleErrorStream, expression, arg);
    std::fprintf(consoleErrorStream, "\n");
    std::fflush(consoleErrorStream);

    va_end(arg);
}

void Log::enableFileLogging(const std::string& fileName)
{
    // Open the log file.
    logFilePtr = std::fopen(fileName.c_str(), "w");
    if (logFilePtr == nullptr) {
        std::FILE* consoleErrorStream{getConsoleErrorStream()};
        std::fprintf(consoleErrorStream,
                     "Failed to open log file for writing: %s\n",
                     fileName.c_str());
        std::fflush(consoleErrorStream);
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
    Uint32 currentTick{getCurrentTick()};

    // If enabled, write to file.
    if (logFilePtr != nullptr) {
        // Copy the va_list since it's undefined to use it twice.
        std::va_list argCopy;
        va_copy(argCopy, arg);

        std::fprintf(logFilePtr, "Tick %u: %s", currentTick, prefix);
        std::vfprintf(logFilePtr, expression, argCopy);
        std::fprintf(logFilePtr, "\n");
        std::fflush(logFilePtr);

        va_end(argCopy);
    }

    // If enabled, write to the console.
    if (std::FILE* consoleStream{getConsoleStream()}) {
        std::fprintf(consoleStream, "Tick %u: %s", currentTick, prefix);
        std::vfprintf(consoleStream, expression, arg);
        std::fprintf(consoleStream, "\n");
        std::fflush(consoleStream);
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
