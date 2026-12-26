#pragma once

#include <cstdio>
#include <string_view>

namespace AM
{
/**
 * Static functions for printing text to the console or a file.
 */
class PrintHelpers
{
public:
    /**
     * Prints the given UTF-8 text to the given stream, and flushes it.
     *
     * Non-ASCII text is printed properly, including to the Windows console.
     *
     * The text is written with a single call, so text from different threads
     * doesn't get mixed together.
     *
     * If the text fails to print (e.g. because of a closed pipe), does nothing.
     * A printing issue shouldn't interrupt the program.
     */
    static void print(std::FILE* stream, std::string_view text);
};

} // End namespace AM
