#pragma once

#include "AccountClientMessageType.h"
#include "AccountDefs.h"
#include <SDL3/SDL_stdinc.h>
#include <string>

namespace AM
{

/**
 * Sent by the client to silence an account (prevent it from sending chat),
 * either permanently or for a duration.
 *
 * AccountServer checks the requester's role against the target's, applies the
 * silence, records it in the moderation log, and responds with a
 * SilenceResponse. It then sends an AccountSilenceChangedNotice to every
 * service, so ChatServer can stop accepting the target's chat.
 */
struct SilenceRequest {
    // The message enum value that this message corresponds to.
    // Declares this struct as a message that the Network can send and receive.
    static constexpr AccountClientMessageType MESSAGE_TYPE{
        AccountClientMessageType::SilenceRequest};

    /** This message holds secrets, so its buffers are wiped. */
    static constexpr bool IS_SENSITIVE{true};

    /** The client's current account session token. Identifies the
        requester. */
    SessionToken accountSessionToken{};

    /** The username of the account to silence. */
    std::string targetUsername{};

    /** How long the silence lasts, in seconds. 0 means permanent.
        Must be at most BAN_MAX_DURATION_S. */
    Sint64 durationS{0};

    /** (Optional) Why the silence was given. Recorded in the moderation
        log. */
    std::string reason{};
};

template<typename S>
void serialize(S& serializer, SilenceRequest& silenceRequest)
{
    serializer.container1b(silenceRequest.accountSessionToken.get());
    serializer.text1b(silenceRequest.targetUsername, USERNAME_MAX_LENGTH);
    serializer.value8b(silenceRequest.durationS);
    serializer.text1b(silenceRequest.reason, MODERATION_REASON_MAX_LENGTH);
}

} // End namespace AM
