#include "AccountHelpers.h"
#include "AccountDefs.h"
#include "StringHelpers.h"

namespace AM
{

AccountHelpers::ValidateResult
    AccountHelpers::validateUsername(std::string_view username)
{
    ValidateResult result{};
    if (username.length() < static_cast<std::size_t>(USERNAME_MIN_LENGTH)) {
        result.tooShort = true;
    }

    if (!StringHelpers::isAscii(username)) {
        result.invalidCharacter = true;
    }

    return result;
}

AccountHelpers::ValidateResult
    AccountHelpers::validatePassword(std::string_view password)
{
    ValidateResult result{};
    if (password.length() < static_cast<std::size_t>(PASSWORD_MIN_LENGTH)) {
        result.tooShort = true;
    }
    if (password.length() > static_cast<std::size_t>(PASSWORD_MAX_LENGTH)) {
        result.tooLong = true;
    }

    if (!StringHelpers::isAscii(password)) {
        result.invalidCharacter = true;
    }

    return result;
}

} // End namespace AM
