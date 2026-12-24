#pragma once

#include <SDL3/SDL_stdinc.h>
#include <stdexcept>
#include <string>
#include <string_view>

namespace AM
{
namespace CliTool
{
/**
 * The kinds of failure that a command can report.
 *
 * Each kind maps to an exit code (see getExitCode()) and to the "kind" field
 * of a JSON error (see toString()).
 */
enum class ErrorKind : Uint8 {
    /** The command line was malformed (unknown command, wrong argument count,
        invalid value, etc). */
    Usage,
    /** A referenced thing (e.g. by name) doesn't exist. */
    NotFound,
    /** The request conflicts with existing data (e.g. a name is in use). */
    Conflict,
    /** The request was understood, but isn't valid (e.g. it would leave the
        data in a broken state). */
    Invalid,
    /** Reading or writing a file failed. */
    IO,
    /** Connecting or authenticating to a server failed. */
    Connection,
    /** The request isn't permitted. */
    Permission,
    /** An unexpected error occurred. */
    Internal
};

/**
 * Returns the given kind's name, as used in JSON output (e.g. "not-found").
 */
std::string_view toString(ErrorKind errorKind);

/**
 * Returns the process exit code for a failure of the given kind.
 * Usage errors return 1, all other failures return 2. Success is 0.
 */
int getExitCode(ErrorKind errorKind);

/**
 * Thrown by command handlers (and argument accessors) to fail the current
 * command.
 */
class CommandError : public std::runtime_error
{
public:
    CommandError(ErrorKind inKind, const std::string& message);

    ErrorKind getKind() const;

private:
    ErrorKind kind;
};

} // End namespace CliTool
} // End namespace AM
