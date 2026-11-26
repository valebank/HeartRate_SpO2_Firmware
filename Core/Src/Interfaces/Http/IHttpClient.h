#ifndef IHTTPCLIENT_H_
#define IHTTPCLIENT_H_

#include "Headers.h"
#include "HttpResponse.h"
#include <stdint.h>

/**
 * Interface to perform HTTP and HTTPS requests.
 *
 * Thread-safe and blocking: the calling task describes the request and stays
 * blocked until the exchange finishes or the timeout expires. Blocking only
 * suspends the caller, so the rest of the system keeps running while the
 * transfer is in flight, and no polling loop ever runs in task context.
 *
 * A task that must not wait for the network should not call these methods
 * directly: it can hand the request over to HttpRequestTask, which owns a
 * client and serves requests from a queue.
 *
 * Pass the full URL — scheme, host and path in one string. The port and the
 * use of SSL are derived from the scheme, and an explicit port overrides it.
 *
 * Example:
 *   HttpResponse response;
 *
 *   if (http->Get("https://api.example.com/data", response) == IHttpClient::ResultEnum::Success)
 *   {
 *     // response.statusCode and response.body hold the answer.
 *   }
 */
class IHttpClient
{
public:
  enum class ResultEnum
  {
    Success,          /* The server answered and the response was parsed.   */
    Busy,             /* Another task held the client for the whole timeout.*/
    InvalidUrl,       /* The URL is malformed or uses an unsupported scheme.*/
    RequestTooLarge,  /* The request does not fit in the request buffer.    */
    ConnectionFailed, /* The TCP or SSL connection could not be opened.     */
    SendFailed,       /* The request could not be pushed to the module.     */
    ReceiveFailed,    /* No answer arrived before the timeout expired.      */
    InvalidResponse   /* The answer is not a response this client can read. */
  };

  /** Default time a whole request is allowed to take before giving up. */
  static const uint32_t DefaultTimeoutMs = 20000;

  virtual ~IHttpClient() {}

  /**
   * Performs an HTTP GET request and waits for the answer.
   *
   * @param url Full URL, e.g. "https://api.example.com/v1/data".
   * @param response Filled with the answer when the result is Success.
   * @param headers Extra headers to send, or null to send none.
   * @param timeoutMs Maximum time to wait for the whole exchange.
   *
   * @returns The result of the request.
   */
  virtual ResultEnum Get(const char *url,
                         HttpResponse &response,
                         const Headers *headers = nullptr,
                         uint32_t timeoutMs = DefaultTimeoutMs) = 0;

  /**
   * Performs an HTTP POST request and waits for the answer.
   *
   * @param url Full URL.
   * @param body Request body, null terminated.
   * @param response Filled with the answer when the result is Success.
   * @param contentType Media type of the body.
   * @param headers Extra headers to send, or null to send none.
   * @param timeoutMs Maximum time to wait for the whole exchange.
   *
   * @returns The result of the request.
   */
  virtual ResultEnum Post(const char *url,
                          const char *body,
                          HttpResponse &response,
                          const char *contentType = "application/json",
                          const Headers *headers = nullptr,
                          uint32_t timeoutMs = DefaultTimeoutMs) = 0;

  /**
   * Performs an HTTP PUT request and waits for the answer.
   *
   * @param url Full URL.
   * @param body Request body, null terminated.
   * @param response Filled with the answer when the result is Success.
   * @param contentType Media type of the body.
   * @param headers Extra headers to send, or null to send none.
   * @param timeoutMs Maximum time to wait for the whole exchange.
   *
   * @returns The result of the request.
   */
  virtual ResultEnum Put(const char *url,
                         const char *body,
                         HttpResponse &response,
                         const char *contentType = "application/json",
                         const Headers *headers = nullptr,
                         uint32_t timeoutMs = DefaultTimeoutMs) = 0;

  /**
   * Performs an HTTP DELETE request and waits for the answer.
   *
   * @param url Full URL.
   * @param response Filled with the answer when the result is Success.
   * @param headers Extra headers to send, or null to send none.
   * @param timeoutMs Maximum time to wait for the whole exchange.
   *
   * @returns The result of the request.
   */
  virtual ResultEnum Delete(const char *url,
                            HttpResponse &response,
                            const Headers *headers = nullptr,
                            uint32_t timeoutMs = DefaultTimeoutMs) = 0;

  /**
   * Gets a short name for a result, meant for logs and displays.
   *
   * @param result The result to describe.
   *
   * @returns A null terminated name that is never null.
   */
  static const char *GetResultName(ResultEnum result);
};

#endif /* IHTTPCLIENT_H_ */
