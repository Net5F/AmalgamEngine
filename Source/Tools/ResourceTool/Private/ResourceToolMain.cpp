#include "CliTool.h"
#include "ResourceSession.h"
#include "ResourceCommands.h"

using namespace AM;

/**
 * ResourceTool: A command line tool for viewing and editing a project's
 * resource data (ResourceData.json and the sprite sheet images), without
 * opening ResourceImporter.
 *
 * Note: Don't run this while ResourceImporter has the same project open.
 *       ResourceImporter's next save would overwrite this tool's changes.
 */
int main(int argc, char** argv)
{
    ResourceTool::ResourceSession session{};

    CliTool::CliTool tool{
        "ResourceTool",
        "View and edit resource data (ResourceData.json and sprite sheets). "
        "Don't run this while ResourceImporter has the project open."};
    ResourceTool::ResourceCommands::registerAll(tool, session);
    tool.setOnBeginSession([&](const CliTool::CommandArgs& globalArgs) {
        session.begin(globalArgs);
    });
    tool.setOnEndSession([&]() { session.end(); });

    return tool.run(argc, argv);
}
