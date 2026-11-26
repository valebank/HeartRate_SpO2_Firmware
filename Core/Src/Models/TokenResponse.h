#ifndef MODELS_TOKENRESPONSE_H_
#define MODELS_TOKENRESPONSE_H_

#include "../Services/Json/JsonReader.h"
#include <stdint.h>
#include <string.h>

/** Longest token, of either kind, that this firmware keeps room for. */
#ifndef TOKEN_MAX_SIZE
#define TOKEN_MAX_SIZE 768
#endif

/**
 * Session answered by /account/token and by /account/refresh.
 *
 * Unlike the requests, this one owns its text: it is parsed out of a response
 * buffer that the request after it reuses, so pointing into it would leave the
 * session reading whatever came next.
 *
 * A token longer than the room kept for it is refused rather than cut, since
 * half a token authorises nothing and would only turn into a 401 later, far
 * away from the answer that caused it.
 *
 * Example:
 *   TokenResponse session;
 *
 *   if (session.TryParse(response.body)) { ... session.GetToken() ... }
 */
class TokenResponse
{
public:
  /** Longest token that fits, not counting the null terminator. */
  static const uint32_t TokenCapacity = TOKEN_MAX_SIZE - 1;

  TokenResponse() { Clear(); }

  /**
   * Reads a session out of the body of an answer.
   *
   * The refresh token is optional: a server that only hands out access tokens
   * still leaves a usable session, one that is renewed by logging in again.
   *
   * @param json Body of the answer, null terminated.
   *
   * @returns True when an access token was read.
   */
  bool TryParse(const char *json)
  {
    Clear();

    JsonReader reader(json);

    // A session without its access token is no session at all, so nothing of
    // what came with it is kept either.
    if (!reader.TryGetString("token", token, sizeof(token)) || token[0] == 0)
    {
      Clear();
      return false;
    }

    if (!reader.TryGetString("refreshToken", refreshToken, sizeof(refreshToken)))
      refreshToken[0] = 0;

    return true;
  }

  /** Leaves the session as if no one had ever logged in. */
  void Clear()
  {
    token[0] = 0;
    refreshToken[0] = 0;
  }

  const char *GetToken() const { return token; }
  const char *GetRefreshToken() const { return refreshToken; }

  bool HasToken() const { return token[0] != 0; }
  bool HasRefreshToken() const { return refreshToken[0] != 0; }

private:
  char token[TOKEN_MAX_SIZE];
  char refreshToken[TOKEN_MAX_SIZE];
};

#endif /* MODELS_TOKENRESPONSE_H_ */
