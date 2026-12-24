#include "OutputFormatter.h"
#include <algorithm>

namespace AM
{
namespace CliTool
{
std::string OutputFormatter::formatGeneric(const nlohmann::ordered_json& value)
{
    std::string output{};

    // If there's a top-level message, print it first, on its own.
    bool hasMessage{value.is_object() && value.contains("message")
                    && value["message"].is_string()};
    if (hasMessage) {
        output += value["message"].get<std::string>();
        output += "\n";
        appendObjectFields(output, value, 0, true);
    }
    else {
        appendValue(output, value, 0);
    }

    return output;
}

std::string
    OutputFormatter::formatTable(const nlohmann::ordered_json& rows,
                                 const std::vector<TableColumn>& columns)
{
    // Format every cell, tracking each column's width.
    std::vector<std::size_t> widths{};
    for (const TableColumn& column : columns) {
        widths.push_back(column.header.size());
    }

    std::vector<std::vector<std::string>> cells{};
    for (const nlohmann::ordered_json& row : rows) {
        std::vector<std::string>& rowCells{cells.emplace_back()};
        for (std::size_t i{0}; i < columns.size(); ++i) {
            auto it{row.find(columns[i].key)};
            rowCells.push_back((it != row.end()) ? formatScalar(*it) : "-");
            widths[i] = std::max(widths[i], rowCells.back().size());
        }
    }

    // Print the header, then each row.
    std::string output{};
    auto appendRow = [&](const std::vector<std::string>& rowCells) {
        std::string line{};
        for (std::size_t i{0}; i < rowCells.size(); ++i) {
            line += rowCells[i];
            if ((i + 1) < rowCells.size()) {
                line.append((widths[i] - rowCells[i].size() + 2), ' ');
            }
        }
        output += line;
        output += "\n";
    };

    std::vector<std::string> headers{};
    for (const TableColumn& column : columns) {
        headers.push_back(column.header);
    }
    appendRow(headers);
    for (const std::vector<std::string>& rowCells : cells) {
        appendRow(rowCells);
    }

    if (cells.empty()) {
        output += "(none)\n";
    }

    return output;
}

std::string OutputFormatter::formatScalar(const nlohmann::ordered_json& value)
{
    if (value.is_null()) {
        return "-";
    }
    else if (value.is_string()) {
        return value.get<std::string>();
    }
    else if (value.is_array()) {
        if (value.empty()) {
            return "-";
        }

        std::string output{};
        for (const nlohmann::ordered_json& element : value) {
            if (!output.empty()) {
                output += ", ";
            }
            output += formatScalar(element);
        }
        return output;
    }
    else if (value.is_object()) {
        return value.empty() ? "-" : value.dump();
    }

    // Numbers and booleans.
    return value.dump();
}

bool OutputFormatter::isInline(const nlohmann::ordered_json& value)
{
    if (value.is_object()) {
        return value.empty();
    }
    if (value.is_array()) {
        // Arrays of scalars are shown inline, comma-separated.
        return std::ranges::none_of(value,
                                    [](const nlohmann::ordered_json& element) {
                                        return element.is_structured();
                                    });
    }
    return true;
}

void OutputFormatter::appendIndent(std::string& output, int indent)
{
    output.append(static_cast<std::size_t>(indent) * 2, ' ');
}

void OutputFormatter::appendObjectFields(std::string& output,
                                         const nlohmann::ordered_json& object,
                                         int indent, bool skipMessage)
{
    for (const auto& [key, fieldValue] : object.items()) {
        if (skipMessage && (key == "message")) {
            continue;
        }

        appendIndent(output, indent);
        output += key;
        output += ":";
        if (isInline(fieldValue)) {
            output += " ";
            output += formatScalar(fieldValue);
            output += "\n";
        }
        else {
            output += "\n";
            appendValue(output, fieldValue, (indent + 1));
        }
    }
}

void OutputFormatter::appendValue(std::string& output,
                                  const nlohmann::ordered_json& value,
                                  int indent)
{
    if (value.is_object()) {
        appendObjectFields(output, value, indent, false);
    }
    else if (value.is_array()) {
        for (const nlohmann::ordered_json& element : value) {
            appendIndent(output, indent);
            output += "-";
            if (isInline(element)) {
                output += " ";
                output += formatScalar(element);
                output += "\n";
            }
            else {
                output += "\n";
                appendValue(output, element, (indent + 1));
            }
        }
    }
    else {
        appendIndent(output, indent);
        output += formatScalar(value);
        output += "\n";
    }
}

} // End namespace CliTool
} // End namespace AM
