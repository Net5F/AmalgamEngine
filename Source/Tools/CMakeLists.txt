# Configure tools.
# Note: ResourceImporterLib is used by both ResourceImporter and ResourceTool.
add_subdirectory(ResourceImporterLib)

if (AM_BUILD_RESOURCE_IMPORTER)
    add_subdirectory(ResourceImporter)
endif()

if (AM_BUILD_CLI_TOOLS)
    add_subdirectory(CliToolLib)

    add_subdirectory(ResourceTool)
endif()
