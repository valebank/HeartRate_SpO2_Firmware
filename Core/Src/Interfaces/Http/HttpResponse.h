#ifndef HTTPRESPONSE_H_
#define HTTPRESPONSE_H_

#include <stdint.h>
#include <string.h>

/**
 * Room kept for a body.
 *
 * The largest answer of this API is the one that opens a session, which
 * carries an access token and a refresh token, so the capacity has to hold a
 * pair of them with the JSON around them to spare.
 */
#ifndef HTTP_RESPONSE_BODY_MAX_SIZE
#define HTTP_RESPONSE_BODY_MAX_SIZE 2048
#endif

/**
 * Holds the result of an HTTP request.
 *
 * The body is always null terminated, so it can be handed straight to the
 * string functions. A body longer than the capacity is truncated, and
 * IsTruncated() reports it.
 */
struct HttpResponse
{
  /** Largest body that fits, not counting the null terminator. */
  static const uint32_t BodyCapacity = HTTP_RESPONSE_BODY_MAX_SIZE - 1;

  uint16_t statusCode;
  char body[HTTP_RESPONSE_BODY_MAX_SIZE];
  uint32_t bodyLength;
  bool truncated;

  HttpResponse() { Clear(); }

  /** Leaves the response as if no request had ever been made. */
  void Clear()
  {
    statusCode = 0;
    bodyLength = 0;
    truncated = false;
    body[0] = '\0';
  }

  /** True when the server answered with a 2xx status code. */
  bool IsSuccessful() const { return statusCode >= 200 && statusCode < 300; }

  /** True when the body did not fit and was cut short. */
  bool IsTruncated() const { return truncated; }
};

#endif /* HTTPRESPONSE_H_ */
