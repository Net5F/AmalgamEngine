#include "PrintHelpers.h"
#include "fmt/format.h"
#include <stdexcept>
#include <system_error>

namespace AM
{

void PrintHelpers::print(std::FILE* stream, std::string_view text)
{
    // Note: We use fmt::print() because it handles converting UTF-8 for the
    //       Windows console.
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

} // End namespace AM
