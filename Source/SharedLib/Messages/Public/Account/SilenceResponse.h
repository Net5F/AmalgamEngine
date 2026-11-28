#pragma once

#include "AccountClientMessageType.h"
#include "AccountDefs.h"
#include <SDL3/SDL_stdinc.h>
#include <string>

namespace AM
{

/**
 * Sent by AccountServer in response to a SilenceRequest.
 */
struct SilenceResponse {
    // The message enum value that this message corresponds to.
    // Declares this struct as a message that the Network can send and receive.
    static constexpr AccountClientMessageType MESSAGE_TYPE{
        AccountClientMessageType::SilenceResponse};

    enum Result : Uint8 {
        Success,
        /** The requester lacks the Silence permission, or doesn't outrank
            the target. */
        NotPermitted,
        /** The requester's session is invalid or expired. */
        InvalidSession,
        /** No account has the given username. */
        TargetNotFound,
        /** The request couldn't be processed (e.g. the server couldn't be
            reached). */
        InternalError
    };
    Result result{Result::InternalError};

    /** The target's username, as given in the request. If result == Success,
        this is the username as it was registered (which may differ in case
        from the request). */
    std::string targetUsername{};

    /** The silence's duration, in seconds. 0 means permanent. */
    Sint64 durationS{0};
};

template<typename S>
void serialize(S& serializer, SilenceResponse& silenceResponse)
{
    serializer.value1b(silenceResponse.result);
    serializer.text1b(silenceResponse.targetUsername, USERNAME_MAX_LENGTH);
    serializer.value8b(silenceResponse.durationS);
}

} // End namespace AM
