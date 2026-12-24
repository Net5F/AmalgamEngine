cmake_minimum_required(VERSION 3.16)

message(STATUS "Configuring Amalgam Engine ResourceImporter Library")

# Add our static library target.
add_library(ResourceImporterLib STATIC "")

# Provide an alias that can be used whether the target comes from
# add_subdirectory() or find_package().
add_library(AmalgamEngine::ResourceImporterLib ALIAS ResourceImporterLib)

# Inherit Shared's precompiled header.
# CMake causes issues when using precompiled headers with GCC on macOS,
# so precompiled headers are disabled for that target.
if ((NOT APPLE) OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang"))
    target_precompile_headers(ResourceImporterLib REUSE_FROM SharedLib)
endif()

target_link_libraries(ResourceImporterLib
    PUBLIC
        SDL3::SDL3
        SDL3_image::SDL3_image
        EnTT::EnTT
        nlohmann_json::nlohmann_json
        SharedLib
)

# Compile with C++23.
target_compile_features(ResourceImporterLib PUBLIC cxx_std_23)
set_target_properties(ResourceImporterLib PROPERTIES CXX_EXTENSIONS OFF)

# Enable compile warnings.
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(ResourceImporterLib PUBLIC -Wall -Wextra)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(ResourceImporterLib PUBLIC /W3 /permissive-)
endif()

# Build all of the subdirectories.
add_subdirectory(DataModel)
add_subdirectory(Utility)
