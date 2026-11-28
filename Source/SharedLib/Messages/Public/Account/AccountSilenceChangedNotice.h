#pragma once

#include "AccountServiceMessageType.h"
#include <SDL3/SDL_stdinc.h>

namespace AM
{

/**
 * Sent by AccountServer to every connected service when an account is
 * silenced or unsilenced. ChatServer should update whether it accepts the
 * account's chat.
 *
 * Unlike our other AccountServer messages, this isn't a response to a request.
 */
struct AccountSilenceChangedNotice {
    static constexpr AccountServiceMessageType MESSAGE_TYPE{
        AccountServiceMessageType::AccountSilenceChangedNotice};

    /** The account that was silenced or unsilenced. */
    Sint64 accountID{0};

    /** True if the account was silenced, false if it was unsilenced. */
    bool isSilenced{false};

    /** If isSilenced, this is the Unix timestamp at which the silence will
        expire. 0 if the silence is permanent. */
    Sint64 expiresAt{0};
};

template<typename S>
void serialize(S& serializer, AccountSilenceChangedNotice& notice)
{
    serializer.value8b(notice.accountID);
    serializer.value1b(notice.isSilenced);
    serializer.value8b(notice.expiresAt);
}

} // End namespace AM
