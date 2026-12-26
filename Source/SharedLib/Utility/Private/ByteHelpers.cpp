#include "ByteHelpers.h"
#include "Log.h"
#include "AMAssert.h"
#include <SDL3/SDL_endian.h>
#include "lz4.h"
#include <openssl/crypto.h>

// If the system has data access alignment restrictions, our casting may fail.
#if defined(sparc) || defined(mips) || defined(__arm__)
#error                                                                         \
    "ByteHelpers does not yet support systems with data access alignment restrictions."
#endif

// Uint8 should simply be an alias for unsigned char, but it isn't required
// to be by the standard. This check makes sure there's isn't any extra weird
// stuff in the Uint8 implementation on this platform.
// See: https://stackoverflow.com/a/26746305/4258629
static_assert(std::is_same<Uint8, unsigned char>::value,
              "We require Uint8 to be implemented as unsigned char.");

namespace AM
{
Uint16 ByteHelpers::read16(const Uint8* buffer)
{
    return SDL_Swap16LE(*reinterpret_cast<const Uint16*>(buffer));
}

Uint32 ByteHelpers::read32(const Uint8* buffer)
{
    return SDL_Swap32LE(*reinterpret_cast<const Uint32*>(buffer));
}

void ByteHelpers::write16(Uint16 value, Uint8* buffer)
{
    // Note: SwapLE16 does nothing on little endian systems.
    *reinterpret_cast<Uint16*>(buffer) = SDL_Swap16LE(value);
}

void ByteHelpers::write32(Uint32 value, Uint8* buffer)
{
    *reinterpret_cast<Uint32*>(buffer) = SDL_Swap32LE(value);
}

std::size_t ByteHelpers::compressBound(std::size_t sourceLength)
{
    return LZ4_compressBound(static_cast<int>(sourceLength));
}

std::size_t ByteHelpers::compress(const Uint8* sourceBuffer,
                                  std::size_t sourceLength, Uint8* destBuffer,
                                  std::size_t destLength)
{
    // Check that destBuffer is large enough for efficient compression.
    AM_ASSERT((destLength >= compressBound(sourceLength)),
              "Please increase destLength to at least {}B.",
              compressBound(sourceLength));

    // Compress the data.
    int compressedLength{LZ4_compress_default(
        reinterpret_cast<const char*>(sourceBuffer),
        reinterpret_cast<char*>(destBuffer), static_cast<int>(sourceLength),
        static_cast<int>(destLength))};

    // Check for errors.
    if (compressedLength <= 0) {
        LOG_FATAL("Error during compression.");
    }

    return compressedLength;
}

std::size_t ByteHelpers::decompress(const Uint8* sourceBuffer,
                                    std::size_t sourceLength, Uint8* destBuffer,
                                    std::size_t destLength)
{
    // Decompress the data.
    int decompressedLength{LZ4_decompress_safe(
        reinterpret_cast<const char*>(sourceBuffer),
        reinterpret_cast<char*>(destBuffer), static_cast<int>(sourceLength),
        static_cast<int>(destLength))};

    // Check for errors.
    if (decompressedLength < 0) {
        LOG_FATAL("Error during decompression.");
    }

    return decompressedLength;
}

void ByteHelpers::wipe(void* data, std::size_t size) noexcept
{
    OPENSSL_cleanse(data, size);
}

BinaryBufferSharedPtr ByteHelpers::makeWipedOnRelease(BinaryBuffer&& buffer)
{
    // Note: Moving the vector transfers its storage, so the original bytes
    //       aren't left behind in a copy.
    return BinaryBufferSharedPtr{
        new BinaryBuffer(std::move(buffer)), [](BinaryBuffer* wipedBuffer) {
            wipe(wipedBuffer->data(), wipedBuffer->size());
            delete wipedBuffer;
        }};
}

} // End namespace AM
