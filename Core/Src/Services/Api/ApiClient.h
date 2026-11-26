#ifndef SERVICES_API_APICLIENT_H_
#define SERVICES_API_APICLIENT_H_

#include "../../Interfaces/Http/HttpResponse.h"
#include "../../Interfaces/Http/IHttpClient.h"
#include "../../Models/MeasurementRequest.h"
#include "../../Models/RefreshRequest.h"
#include "../../Models/TokenResponse.h"
#include <stdint.h>

class Headers;
class IMutex;

/**
 * Talks to the measurement API, and is the only place that knows its session.
 *
 * Blocking and thread-safe, like the client it is built on: the calling task
 * describes what it wants and stays blocked until the exchange finishes or the
 * budget runs out. Blocking only suspends the caller, so the rest of the
 * system keeps running while the request is in flight.
 *
 * A task that must not wait for the network does not call this directly: it
 * hands the measurement over to HttpRequestTask, which owns a client of its
 * own and serves measurements from a queue.
 *
 * The session is kept here and renewed on its own. A request the server
 * answers with a 401 is not lost: the refresh token is spent first, the
 * credentials only if that is refused too, and the request is then tried once
 * more. That way a token expiring in the middle of a measurement costs a few
 * seconds instead of the measurement itself.
 *
 * The buffers are members rather than locals because a body carrying two
 * tokens is far larger than the stack of a task.
 *
 * Example:
 *   ApiClient api(&http, "https://host", "mail@example.com", "Pass");
 *
 *   api.Authenticate();
 *   api.SendMeasurement(MeasurementRequest(72.0, 98.0));
 */
class ApiClient
{
public:
  enum class ResultEnum
  {
    Success,         /* The server took the request.                       */
    Busy,            /* Another task held the client for the whole timeout.*/
    InvalidRequest,  /* The request could not be laid out to be sent.      */
    TransportFailed, /* The request never made it to the server.           */
    Unauthorized,    /* The server refused the session and the credentials.*/
    ServerRefused,   /* The server answered, and it answered with an error.*/
    InvalidResponse  /* The answer is not something this client can read.  */
  };

  /**
   * Time a whole operation is allowed to take, renewals included.
   *
   * It is several times the timeout of a single request on purpose: one
   * measurement may cost a refresh, a login and two attempts at the same post.
   */
  static const uint32_t DefaultTimeoutMs = 60000;

  /**
   * @param httpClient The client every request is run through.
   * @param baseUrl Root of the API, with no trailing slash.
   * @param email Email the session is opened with.
   * @param password Password the session is opened with.
   *
   * The three strings are kept by pointer and have to outlive this client.
   */
  ApiClient(IHttpClient *httpClient, const char *baseUrl, const char *email, const char *password);

  virtual ~ApiClient();

  /**
   * Opens a session, so the first measurement does not have to pay for it.
   *
   * Renews the one already open when there is one, and logs in from scratch
   * otherwise.
   *
   * @param timeoutMs Maximum time the whole operation is allowed to take.
   *
   * @returns The result of the operation.
   */
  ResultEnum Authenticate(uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Posts a finished measurement, opening or renewing the session as needed.
   *
   * @param measurement The measurement to post.
   * @param timeoutMs Maximum time the whole operation is allowed to take.
   *
   * @returns The result of the operation.
   */
  ResultEnum SendMeasurement(const MeasurementRequest &measurement, uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Tells whether a session is currently held.
   *
   * Read without reserving the client, so it describes the last thing that
   * happened rather than what the next request will find. It is meant for
   * traces and displays, not for deciding whether to send.
   */
  bool IsAuthenticated() const;

  /**
   * Gets a short name for a result, meant for logs and displays.
   *
   * @param result The result to describe.
   *
   * @returns A null terminated name that is never null.
   */
  static const char *GetResultName(ResultEnum result);

private:
  /** Endpoints, appended to the base URL. */
  static const char *TokenPath;
  static const char *RefreshPath;
  static const char *MeasurementPath;

  /** Longest URL this client builds: the base plus the longest endpoint. */
  static const uint32_t UrlMaxSize = 128;

  /** Room for the largest body, which is the one carrying both tokens. */
  static const uint32_t BodyMaxSize = RefreshRequest::JsonMaxSize;

  /** Room for "Bearer " followed by a token of the largest size. */
  static const uint32_t AuthorizationMaxSize = TokenResponse::TokenCapacity + 8;

  IHttpClient *httpClient;
  IMutex *mutex;
  const char *baseUrl;
  const char *email;
  const char *password;

  TokenResponse session;
  HttpResponse response;
  char url[UrlMaxSize];
  char body[BodyMaxSize];
  char authorization[AuthorizationMaxSize];

  /** Gets a session back, spending the refresh token before the credentials. */
  ResultEnum RenewSession(uint32_t deadlineMs);

  /** Opens a session from the credentials. */
  ResultEnum Login(uint32_t deadlineMs);

  /** Trades the tokens of an expired session for a new pair. */
  ResultEnum Refresh(uint32_t deadlineMs);

  /** Posts the body already laid out, and reads the session out of the answer. */
  ResultEnum PostSession(const char *path, uint32_t deadlineMs);

  /** Posts a measurement with the session attached to it. */
  ResultEnum PostMeasurement(const MeasurementRequest &measurement, uint32_t deadlineMs);

  /** Posts the body already laid out to the given endpoint. */
  ResultEnum Post(const char *path, const Headers *headers, uint32_t deadlineMs);

  /** Lays the full URL of an endpoint out. False when it does not fit. */
  bool BuildUrl(const char *path);

  /** Lays the value of the Authorization header out. False when it does not fit. */
  bool BuildAuthorization();

  /** Time left for a single request, capped at what one is allowed to take. */
  static uint32_t GetRequestTimeoutMs(uint32_t deadlineMs);

  /** Says what a result of the underlying client means for this one. */
  static ResultEnum Translate(IHttpClient::ResultEnum result);
};

#endif /* SERVICES_API_APICLIENT_H_ */
