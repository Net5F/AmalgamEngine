#include "CommandError.h"

namespace AM
{
namespace CliTool
{
std::string_view toString(ErrorKind errorKind)
{
    switch (errorKind) {
        case ErrorKind::Usage:
            return "usage";
        case ErrorKind::NotFound:
            return "not-found";
        case ErrorKind::Conflict:
            return "conflict";
        case ErrorKind::Invalid:
            return "invalid";
        case ErrorKind::IO:
            return "io";
        case ErrorKind::Connection:
            return "connection";
        case ErrorKind::Permission:
            return "permission";
        case ErrorKind::Internal:
            return "internal";
    }

    return "internal";
}

int getExitCode(ErrorKind errorKind)
{
    return (errorKind == ErrorKind::Usage) ? 1 : 2;
}

CommandError::CommandError(ErrorKind inKind, const std::string& message)
: std::runtime_error{message}
, kind{inKind}
{
}

ErrorKind CommandError::getKind() const
{
    return kind;
}

} // End namespace CliTool
} // End namespace AM
