cmake_minimum_required(VERSION 3.16)

message(STATUS "Configuring CliToolLib")

# Shared conventions for command line tools: command registry, argument
# parsing, help, --json output, exit codes, and batch mode. See CliTool.h.
add_library(CliToolLib STATIC
    Private/BatchLineTokenizer.cpp
    Private/CliTool.cpp
    Private/CommandArgs.cpp
    Private/CommandError.cpp
    Private/OutputFormatter.cpp
    Public/BatchLineTokenizer.h
    Public/CliTool.h
    Public/CommandArgs.h
    Public/CommandDef.h
    Public/CommandError.h
    Public/OutputFormatter.h
)
add_library(AmalgamEngine::CliToolLib ALIAS CliToolLib)

target_include_directories(CliToolLib
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Private
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Public
)

target_link_libraries(CliToolLib
    PUBLIC
        nlohmann_json::nlohmann_json
        SharedLib
)

# On Windows, make every tool that links this library use UTF-8 for its
# arguments and file paths. (Our data files are UTF-8, but Windows defaults to
# a legacy code page.)
if (MSVC)
    target_sources(CliToolLib
        INTERFACE
            ${CMAKE_CURRENT_SOURCE_DIR}/Utf8.manifest
    )
endif()

# Compile with C++23.
target_compile_features(CliToolLib PUBLIC cxx_std_23)
set_target_properties(CliToolLib PROPERTIES CXX_EXTENSIONS OFF)

# Enable compile warnings.
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(CliToolLib PUBLIC -Wall -Wextra)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(CliToolLib PUBLIC /W3 /permissive-)
endif()
