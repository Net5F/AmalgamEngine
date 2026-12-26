target_sources(SharedLib
    PRIVATE
        Private/AssetCache.cpp
        Private/ByteHelpers.cpp
        Private/IDPool.cpp
        Private/Log.cpp
        Private/LoopTimingStats.cpp
        Private/Morton.cpp
        Private/Paths.cpp
        Private/PeriodicCaller.cpp
        Private/PeriodicCallerGroup.cpp
        Private/PrintHelpers.cpp
        Private/SDL.cpp
        Private/SDLHelpers.cpp
        Private/SDLRenderer.cpp
        Private/SDLWindow.cpp
        Private/StringHelpers.cpp
        Private/Timer.cpp
        Private/TlsHelpers.cpp
        Private/Transforms.cpp
    PUBLIC
        Public/AMAssert.h
        Public/AssetCache.h
        Public/BinaryBuffer.h
        Public/ByteHelpers.h
        Public/ConstexprHelpers.h
        Public/Deserialize.h
        Public/HashHelpers.h
        Public/IDPool.h
        Public/OSEventHandler.h
        Public/Log.h
        Public/LogFormatString.h
        Public/LoopTimingStats.h
        Public/Morton.h
        Public/Paths.h
        Public/PeriodicCaller.h
        Public/PeriodicCallerGroup.h
        Public/PrintHelpers.h
        Public/SDLHelpers.h
        Public/Secret.h
        Public/SecretString.h
        Public/Serialize.h
        Public/SerializeBuffer.h
        Public/StringHelpers.h
        Public/Timer.h
        Public/TlsHelpers.h
        Public/Transforms.h
        Public/VariantHelpers.h
        Public/SDL_Wrappers/SDL.h
        Public/SDL_Wrappers/SDLRenderer.h
        Public/SDL_Wrappers/SDLWindow.h
)

target_include_directories(SharedLib
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Private
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Public
)

# Build our precompiled header.
# CMake causes issues when using precompiled headers with GCC on macOS,
# so precompiled headers are disabled for that target.
if ((NOT APPLE) OR (CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang"))
	# Only generate for C++ translation units, since pch.h contains C++ headers.
    target_precompile_headers(SharedLib PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/Private/pch.h>"
    )
endif()
