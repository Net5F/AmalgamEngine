#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace AM
{
namespace CliTool
{
/**
 * Splits lines from a batch file into arguments.
 */
class BatchLineTokenizer
{
public:
    /**
     * Splits the given line into arguments.
     *
     * Rules:
     *   - Arguments are separated by whitespace.
     *   - Double quotes group text (including whitespace) into one argument.
     *     They may appear mid-argument (e.g. a"b c" -> ab c).
     *   - Inside double quotes, \" is a literal quote and \\ is a literal
     *     backslash. All other backslashes are literal (so Windows paths work).
     *   - A # at the start of an argument (outside quotes) begins a comment
     *     that runs to the end of the line.
     *
     * Throws CommandError (ErrorKind::Usage) if a quote isn't closed.
     */
    static std::vector<std::string> tokenize(std::string_view line);
};

} // End namespace CliTool
} // End namespace AM
