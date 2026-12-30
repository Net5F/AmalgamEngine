#pragma once

#include "EngineMessageType.h"
#include <string>
#include <string_view>

namespace AM
{
/**
 * A message sent by the server, intended to show up in a client's chat window.
 *
 * Used for various things, such as to tell a player "You must be closer to do
 * that." when they try to interact with something.
 */
struct SystemMessage {
    // The EngineMessageType enum value that this message corresponds to.
    // Declares this struct as a message that the Network can send and receive.
    static constexpr EngineMessageType MESSAGE_TYPE{
        EngineMessageType::SystemMessage};

    /** The maximum length of messageString, in bytes. Longer messages will be
        truncated. */
    static constexpr std::size_t MAX_LENGTH{500};

    /** The message string to display to the user.
        Note: Set this through the constructor, so that it gets truncated. */
    std::string messageString{};

    SystemMessage() = default;

    /**
     * Note: Messages may contain text that we don't control the length of (e.g.
     *       script errors), so we truncate here instead of relying on every
     *       sender to check it.
     */
    explicit SystemMessage(std::string_view message)
    : messageString{truncate(message)}
    {
    }

private:
    /**
     * Returns the given message, truncated to fit within MAX_LENGTH.
     */
    static std::string_view truncate(std::string_view message)
    {
        if (message.size() <= MAX_LENGTH) {
            return message;
        }

        // If the cut would split a multi-byte UTF-8 character, move it back to
        // the start of that character.
        std::size_t length{MAX_LENGTH};
        while ((length > 0) && ((message[length] & 0xC0) == 0x80)) {
            length--;
        }

        return message.substr(0, length);
    }
};

template<typename S>
void serialize(S& serializer, SystemMessage& systemMessage)
{
    serializer.text1b(systemMessage.messageString, SystemMessage::MAX_LENGTH);
}

} // End namespace AM
