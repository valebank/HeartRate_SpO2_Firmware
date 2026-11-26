#ifndef MODELS_REFRESHREQUEST_H_
#define MODELS_REFRESHREQUEST_H_

#include "../Services/Json/JsonWriter.h"
#include "TokenResponse.h"
#include <stdint.h>

/**
 * Pair of tokens posted to /account/refresh to renew an expired session.
 *
 * The access token travels in a field named "accessToken" here, while the
 * answers of the API call the same thing "token". That is the contract of the
 * endpoint, and both names are kept apart on purpose so neither one drifts
 * into the other.
 *
 * Stores pointers only, like LoginRequest: the session it was built from has
 * to stay untouched until the body is laid out.
 */
class RefreshRequest
{
public:
  /** Buffer size that holds a body carrying two tokens of the largest size. */
  static const uint32_t JsonMaxSize = 2 * TokenResponse::TokenCapacity + 64;

  /**
   * @param accessToken The token that is no longer accepted.
   * @param refreshToken The token that buys a new one.
   */
  RefreshRequest(const char *accessToken, const char *refreshToken)
  {
    this->accessToken = accessToken;
    this->refreshToken = refreshToken;
  }

  const char *GetAccessToken() const { return accessToken; }
  const char *GetRefreshToken() const { return refreshToken; }

  /**
   * Lays the request out as JSON.
   *
   * @param buffer Where the body is written. Always null terminated.
   * @param bufferSize Capacity of the buffer, including the null terminator.
   *
   * @returns True when the whole body fitted.
   */
  bool ToJson(char *buffer, uint32_t bufferSize) const
  {
    JsonWriter writer(buffer, bufferSize);

    writer.BeginObject();
    writer.WriteString("accessToken", accessToken);
    writer.WriteString("refreshToken", refreshToken);
    writer.EndObject();

    return writer.IsValid();
  }

private:
  const char *accessToken;
  const char *refreshToken;
};

#endif /* MODELS_REFRESHREQUEST_H_ */
