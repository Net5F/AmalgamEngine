target_sources(ResourceImporterLib
    PRIVATE
        Private/SpriteHelpers.cpp
    PUBLIC
        Public/SpriteHelpers.h
)

target_include_directories(ResourceImporterLib
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Private
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Public
)
