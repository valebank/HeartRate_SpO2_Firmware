#ifndef ESPHTTPCLIENT_H_
#define ESPHTTPCLIENT_H_

#include "../../Interfaces/Http/IHttpClient.h"
#include "../../Interfaces/Http/Url.h"
#include "EspAtDriver.h"

/**
 * Room kept for a whole request: start line, headers and body.
 *
 * A single header can take most of it on its own, because the token of the
 * Authorization one is far longer than everything else put together, and the
 * body that renews a session carries two of those tokens.
 */
#ifndef ESP_HTTP_REQUEST_MAX_SIZE
#define ESP_HTTP_REQUEST_MAX_SIZE 2048
#endif

/** Room kept for an answer as it arrives, header block included. */
#ifndef ESP_HTTP_RAW_RESPONSE_MAX_SIZE
#define ESP_HTTP_RAW_RESPONSE_MAX_SIZE 3072
#endif

/**
 * HTTP and HTTPS client built on top of an ESP module driven by AT commands.
 *
 * Blocking and thread-safe: the whole exchange runs inside a session of the
 * driver, so two tasks asking for a request at the same time are serialised
 * on the module instead of corrupting each other. SSL is chosen from the
 * scheme of the URL.
 *
 * The buffers are members rather than locals because a whole request and its
 * raw answer are far larger than the stack of a task.
 *
 * Example:
 *   EspHttpClient http(&esp);
 *   HttpResponse response;
 *
 *   if (http.Get("https://api.example.com/data", response) == ResultEnum::Success)
 *   {
 *     // response.statusCode and response.body hold the answer.
 *   }
 */
class EspHttpClient : public IHttpClient
{
public:
  EspHttpClient(EspAtDriver *driver);

  ResultEnum Get(const char *url,
                 HttpResponse &response,
                 const Headers *headers = nullptr,
                 uint32_t timeoutMs = DefaultTimeoutMs) override;

  ResultEnum Post(const char *url,
                  const char *body,
                  HttpResponse &response,
                  const char *contentType = "application/json",
                  const Headers *headers = nullptr,
                  uint32_t timeoutMs = DefaultTimeoutMs) override;

  ResultEnum Put(const char *url,
                 const char *body,
                 HttpResponse &response,
                 const char *contentType = "application/json",
                 const Headers *headers = nullptr,
                 uint32_t timeoutMs = DefaultTimeoutMs) override;

  ResultEnum Delete(const char *url,
                    HttpResponse &response,
                    const Headers *headers = nullptr,
                    uint32_t timeoutMs = DefaultTimeoutMs) override;

private:
  EspAtDriver *driver;
  char requestBuffer[ESP_HTTP_REQUEST_MAX_SIZE];
  char rawResponseBuffer[ESP_HTTP_RAW_RESPONSE_MAX_SIZE];

  /** Runs a whole exchange: connect, send, read the answer and disconnect. */
  ResultEnum Execute(const char *method, const char *url, const char *body,
                     const char *contentType, HttpResponse &response,
                     const Headers *headers, uint32_t timeoutMs);

  /** Lays the request out in the request buffer. False when it does not fit. */
  bool BuildRequest(const char *method, const Url &url, const char *body,
                    const char *contentType, const Headers *headers, uint32_t &length);

  /** Appends a formatted piece to the request, keeping it inside the buffer. */
  bool AppendToRequest(uint32_t &position, const char *format, ...);

  /** Splits a raw answer into a status code and a body. */
  bool ParseResponse(const char *raw, uint32_t rawLength, HttpResponse &response);
};

#endif /* ESPHTTPCLIENT_H_ */
