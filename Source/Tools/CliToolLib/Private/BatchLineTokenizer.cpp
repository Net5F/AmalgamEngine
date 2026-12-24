#include "BatchLineTokenizer.h"
#include "CommandError.h"
#include <cctype>

namespace AM
{
namespace CliTool
{
std::vector<std::string> BatchLineTokenizer::tokenize(std::string_view line)
{
    std::vector<std::string> tokens{};
    std::string currentToken{};
    bool inToken{false};
    bool inQuotes{false};

    for (std::size_t i{0}; i < line.size(); ++i) {
        char character{line[i]};

        if (inQuotes) {
            if ((character == '\\') && ((i + 1) < line.size())
                && ((line[i + 1] == '"') || (line[i + 1] == '\\'))) {
                currentToken += line[i + 1];
                i++;
            }
            else if (character == '"') {
                inQuotes = false;
            }
            else {
                currentToken += character;
            }
        }
        else if (std::isspace(static_cast<unsigned char>(character))) {
            if (inToken) {
                tokens.push_back(std::move(currentToken));
                currentToken.clear();
                inToken = false;
            }
        }
        else if ((character == '#') && !inToken) {
            // Comment. Ignore the rest of the line.
            break;
        }
        else if (character == '"') {
            inQuotes = true;
            inToken = true;
        }
        else {
            currentToken += character;
            inToken = true;
        }
    }

    if (inQuotes) {
        throw CommandError{ErrorKind::Usage, "Unclosed quote."};
    }
    if (inToken) {
        tokens.push_back(std::move(currentToken));
    }

    return tokens;
}

} // End namespace CliTool
} // End namespace AM
