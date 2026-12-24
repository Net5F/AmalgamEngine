#pragma once

#include "nlohmann/json.hpp"
#include <string>
#include <vector>

namespace AM
{
namespace CliTool
{
/**
 * Helpers for formatting command results as text for a human reader.
 */
class OutputFormatter
{
public:
    /**
     * Formats the given value as indented "key: value" lines.
     *
     * If the value is an object with a string "message" field, the message is
     * printed first, on its own line, followed by the rest of the fields.
     */
    static std::string formatGeneric(const nlohmann::ordered_json& value);

    /**
     * A column in a table. See formatTable().
     */
    struct TableColumn {
        /** The key to read from each row object. */
        std::string key{};

        /** The column's header text. */
        std::string header{};
    };

    /**
     * Formats the given array of objects as a table with aligned columns.
     *
     * Nulls are shown as "-", arrays as comma-separated values, and objects as
     * compact JSON.
     */
    static std::string formatTable(const nlohmann::ordered_json& rows,
                                   const std::vector<TableColumn>& columns);

    /**
     * Formats a single value for display in a table cell or after a "key: ".
     */
    static std::string formatScalar(const nlohmann::ordered_json& value);

private:
    /** Returns true if the given value fits on one line after a "key: ". */
    static bool isInline(const nlohmann::ordered_json& value);

    static void appendIndent(std::string& output, int indent);

    static void appendObjectFields(std::string& output,
                                   const nlohmann::ordered_json& object,
                                   int indent, bool skipMessage);

    static void appendValue(std::string& output,
                            const nlohmann::ordered_json& value, int indent);
};

} // End namespace CliTool
} // End namespace AM
