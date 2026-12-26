#pragma once

#include "LogFormatString.h"
#include "fmt/base.h"
#include <SDL3/SDL_stdinc.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>

/**
 * Use these macros instead of calling the functions directly.
 */
#define LOG_INFO(...)                                                          \
    do {                                                                       \
        AM::Log::info(__VA_ARGS__);                                            \
    } while (false)

#ifdef NDEBUG
#define LOG_DEBUG(...)                                                         \
    do {                                                                       \
    } while (false)

#define LOG_ERROR(...)                                                         \
    do {                                                                       \
        AM::Log::error(__FILE__, __LINE__, __VA_ARGS__);                       \
    } while (false)
#else
#define LOG_DEBUG(...)                                                         \
    do {                                                                       \
        AM::Log::info(__VA_ARGS__);                                            \
    } while (false)

#define LOG_ERROR(...)                                                         \
    do {                                                                       \
        AM::Log::error(__FILE__, __LINE__, __VA_ARGS__);                       \
        std::abort();                                                          \
    } while (false)
#endif

#define LOG_WARN(...)                                                          \
    do {                                                                       \
        AM::Log::warn(__VA_ARGS__);                                            \
    } while (false)

#define LOG_FATAL(...)                                                         \
    do {                                                                       \
        AM::Log::error(__FILE__, __LINE__, __VA_ARGS__);                       \
        std::abort();                                                          \
    } while (false)

namespace AM
{
/**
 * Facilitates logging info and errors to the console (stdout or stderr, see
 * setConsoleOutput()) and/or a log file.
 *
 * Our logging system has 5 levels:
 *   LOG_INFO: Print the given string in release and debug.
 *   LOG_DEBUG: Print the given string in debug.
 *   LOG_WARN: Print "Warning: " followed by the given string in release and
 *             debug. Never aborts.
 *   LOG_ERROR: Print file name, line number, and the given string. In debug
 *              this will also std::abort().
 *   LOG_FATAL: Print file name, line number, and the given string. In debug
 *              and release this will also std::abort().
 *
 * Use LOG_INFO for general info.
 * Use LOG_DEBUG for info that you don't want to show to players.
 * Use LOG_WARN for data errors (e.g. a save that fails to load).
 * Use LOG_ERROR for code errors that are recoverable in Release (make sure you
 * write appropriate recovery logic after the LOG_ERROR).
 * Use LOG_FATAL for code errors that are unrecoverable.
 *
 * Messages use fmt's format syntax, which is checked at compile time. E.g.:
 *   LOG_INFO("Name: {}, ID: {}", name, id);
 * See LogFormatString.h for details.
 */
class Log
{
public:
    static void
        registerCurrentTickPtr(const std::atomic<Uint32>* inCurrentTickPtr);

    /**
     * Prints the given info to the console (see setConsoleOutput()) and a
     * file (if enableFileLogging() was called), then flushes the buffer.
     */
    template<typename... Args>
    static void
        info(LogFormatString<std::type_identity_t<Args>...> formatString,
             const Args&... args)
    {
        print("", formatString.get(), formatString.packArgs(args...));
    }

    /**
     * Prints "Warning: " followed by the given info to the console (see
     * setConsoleOutput()) and a file (if enableFileLogging() was called), then
     * flushes the buffer.
     */
    template<typename... Args>
    static void
        warn(LogFormatString<std::type_identity_t<Args>...> formatString,
             const Args&... args)
    {
        print("Warning: ", formatString.get(), formatString.packArgs(args...));
    }

    /**
     * Prints the given info to the console (see setConsoleOutput()) and a
     * file (if enableFileLogging() was called), then flushes the buffer.
     */
    template<typename... Args>
    static void
        error(const char* fileName, int line,
              LogFormatString<std::type_identity_t<Args>...> formatString,
              const Args&... args)
    {
        printError(fileName, line, formatString.get(),
                   formatString.packArgs(args...));
    }

    /**
     * Opens a file with the given file name and enables file logging.
     *
     * Note: This isn't thread-safe. Call it once at startup, before any other
     *       threads may log.
     */
    static void enableFileLogging(const std::string& fileName);

    /** Where console log output should go. */
    enum class ConsoleOutput : Uint8 {
        /** Write to stdout (the default). */
        Stdout,
        /** Write to stderr (e.g. so command line tools can keep stdout for
            their own output). */
        Stderr,
        /** Only write errors (LOG_ERROR, LOG_FATAL), to stderr. Info and
            warnings aren't written to the console. */
        StderrErrorsOnly
    };

    /**
     * Sets where console log output should go. File logging is unaffected.
     *
     * Note: This isn't thread-safe. Call it at startup, before any other
     *       threads may log.
     */
    static void setConsoleOutput(ConsoleOutput newConsoleOutput);

private:
    /**
     * Should be passed the sim's tick through registerCurrentTickPtr.
     * Used to print a timestamp that's more relevant than wall time.
     */
    static const std::atomic<Uint32>* currentTickPtr;

    /** Used to safely test if currentTickPtr is ready to use. */
    static std::atomic<bool> tickPtrIsRegistered;

    /** The file to write logs to, or nullptr if file logging isn't enabled. */
    static std::FILE* logFilePtr;

    /** Where console output should go. See setConsoleOutput().
        Note: We store the setting instead of a FILE*, since stdout/stderr
              aren't constants and this may be used during static
              initialization. */
    static ConsoleOutput consoleOutput;

    /**
     * Returns the registered tick, or 0 if none has been registered.
     */
    static Uint32 getCurrentTick();

    /**
     * Prints "Tick <tick>: <prefix>", followed by the formatted message, to
     * the console (and a file, if enabled).
     */
    static void print(std::string_view prefix, fmt::string_view formatString,
                      fmt::format_args args);

    /**
     * Prints the given error location, followed by the formatted message, to
     * the console (and a file, if enabled).
     */
    static void printError(const char* fileName, int line,
                           fmt::string_view formatString,
                           fmt::format_args args);

    /**
     * Formats the given message, then writes it to the log file (if enabled)
     * and the given console stream (if non-null).
     *
     * @param prefix Text to write before the formatted message.
     */
    static void write(std::string_view prefix, fmt::string_view formatString,
                      fmt::format_args args, std::FILE* consoleStream);

    /**
     * Returns the stream that console info and warnings should be written to,
     * or nullptr if they shouldn't be written to the console.
     */
    static std::FILE* getConsoleStream();

    /**
     * Returns the stream that console errors should be written to.
     */
    static std::FILE* getConsoleErrorStream();
};

} /* End namespace AM */
