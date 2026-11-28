#pragma once

#include "AccountClientMessageType.h"
#include "AccountDefs.h"
#include <string>

namespace AM
{

/**
 * Sent by the client to lift an account's active silence.
 *
 * AccountServer checks the requester's role against the target's, lifts the
 * silence, records it in the moderation log, and responds with an
 * UnsilenceResponse. It then sends an AccountSilenceChangedNotice to every
 * service, so ChatServer can accept the target's chat again.
 */
struct UnsilenceRequest {
    // The message enum value that this message corresponds to.
    // Declares this struct as a message that the Network can send and receive.
    static constexpr AccountClientMessageType MESSAGE_TYPE{
        AccountClientMessageType::UnsilenceRequest};

    /** This message holds secrets, so its buffers are wiped. */
    static constexpr bool IS_SENSITIVE{true};

    /** The client's current account session token. Identifies the
        requester. */
    SessionToken accountSessionToken{};

    /** The username of the account to unsilence. */
    std::string targetUsername{};

    /** (Optional) Why the silence was lifted. Recorded in the moderation
        log. */
    std::string reason{};
};

template<typename S>
void serialize(S& serializer, UnsilenceRequest& unsilenceRequest)
{
    serializer.container1b(unsilenceRequest.accountSessionToken.get());
    serializer.text1b(unsilenceRequest.targetUsername, USERNAME_MAX_LENGTH);
    serializer.text1b(unsilenceRequest.reason, MODERATION_REASON_MAX_LENGTH);
}

} // End namespace AM
