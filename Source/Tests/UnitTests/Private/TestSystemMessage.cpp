#include "catch2/catch_all.hpp"
#include "SystemMessage.h"
#include "Serialize.h"
#include "Deserialize.h"
#include <SDL3/SDL_stdinc.h>
#include <array>
#include <string>

using namespace AM;

TEST_CASE("TestSystemMessage")
{
    constexpr std::size_t MAX_LENGTH{SystemMessage::MAX_LENGTH};

    SECTION("Messages within the limit aren't changed")
    {
        REQUIRE(SystemMessage{}.messageString.empty());
        REQUIRE(SystemMessage{""}.messageString.empty());
        REQUIRE(SystemMessage{"Test"}.messageString == "Test");

        std::string message(MAX_LENGTH, 'a');
        REQUIRE(SystemMessage{message}.messageString == message);
    }

    SECTION("Long messages are truncated")
    {
        std::string message(MAX_LENGTH + 1, 'a');
        REQUIRE(SystemMessage{message}.messageString
                == std::string(MAX_LENGTH, 'a'));
    }

    SECTION("Multi-byte characters aren't split")
    {
        // A 3-byte character that would have 2 bytes within the limit.
        std::string prefix(MAX_LENGTH - 2, 'a');
        REQUIRE(SystemMessage{prefix + "\xE2\x82\xAC"}.messageString == prefix);

        // The same character, ending exactly at the limit.
        std::string fits{std::string(MAX_LENGTH - 3, 'a') + "\xE2\x82\xAC"};
        REQUIRE(SystemMessage{fits + "a"}.messageString == fits);
    }

    SECTION("Truncated messages can be sent and received")
    {
        SystemMessage sent{std::string(MAX_LENGTH * 20, 'a')};
        std::array<Uint8, MAX_LENGTH * 2> buffer{};
        std::size_t size{
            Serialize::toBuffer(buffer.data(), buffer.size(), sent)};

        SystemMessage received{};
        REQUIRE(Deserialize::fromBuffer(buffer.data(), size, received));
        REQUIRE(received.messageString == sent.messageString);
    }
}
