cmake_minimum_required(VERSION 3.16)

message(STATUS "Configuring ResourceTool")

add_executable(ResourceTool
    Private/ResourceCommands.cpp
    Private/ResourceJsonConverter.cpp
    Private/ResourceSession.cpp
    Private/ResourceToolMain.cpp
    Private/ResourceTypeHelpers.cpp
    Public/ResourceCommands.h
    Public/ResourceJsonConverter.h
    Public/ResourceSession.h
    Public/ResourceType.h
    Public/ResourceTypeHelpers.h
)

target_include_directories(ResourceTool
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Private
        ${CMAKE_CURRENT_SOURCE_DIR}/Public
)

target_link_libraries(ResourceTool
    PRIVATE
        CliToolLib
        ResourceImporterLib
        SharedLib
        SDL3::SDL3
        SDL3_image::SDL3_image
)

# Compile with C++23.
target_compile_features(ResourceTool PRIVATE cxx_std_23)
set_target_properties(ResourceTool PROPERTIES CXX_EXTENSIONS OFF)

# Enable compile warnings.
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(ResourceTool PUBLIC -Wall -Wextra)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(ResourceTool PUBLIC /W3 /permissive-)
endif()

# On Windows, copy runtime DLLs into the build folder so we can run our executable.
if (CMAKE_SYSTEM_NAME STREQUAL "Windows")
    add_custom_command(TARGET ResourceTool POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:ResourceTool>
            ${AM_OPENSSL_RUNTIME_DLLS}
            $<TARGET_FILE_DIR:ResourceTool>
        COMMAND_EXPAND_LISTS
    )
endif()
