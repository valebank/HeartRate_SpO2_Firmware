#include "ApiClient.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Task.h"
#include "../../Interfaces/Http/Headers.h"
#include "../../Models/LoginRequest.h"
#include <stdio.h>
#include <string.h>

const char *ApiClient::TokenPath = "/api/account/token";
const char *ApiClient::RefreshPath = "/api/account/refresh";
const char *ApiClient::MeasurementPath = "/api/measurement";

/** Media type every body of this API travels as. */
static const char *JsonContentType = "application/json-patch+json";

/** Status code the server answers with when it does not accept the session. */
static const uint16_t UnauthorizedStatusCode = 401;

/**
 * Budget under which a request is not worth starting.
 *
 * Opening a connection alone takes longer than this, so what is left would
 * only buy a timeout, and the caller learns the same thing without waiting.
 */
static const uint32_t MinimumRequestTimeoutMs = 250;

ApiClient::ApiClient(IHttpClient *httpClient, const char *baseUrl, const char *email, const char *password)
{
  this->httpClient = httpClient;
  this->baseUrl = baseUrl;
  this->email = email;
  this->password = password;

  // Two tasks asking for a request at the same time would otherwise overwrite
  // the buffers of each other, and worse, the session both of them depend on.
  this->mutex = new Mutex();

  this->url[0] = 0;
  this->body[0] = 0;
  this->authorization[0] = 0;
}

ApiClient::~ApiClient()
{
  delete mutex;
}

// ---------------------------------------------------------------------------
// Operations
// ---------------------------------------------------------------------------

ApiClient::ResultEnum ApiClient::Authenticate(uint32_t timeoutMs)
{
  // The budget is taken before reserving the client, so waiting for another
  // task to finish comes out of it instead of doubling the wait of the caller.
  uint32_t deadlineMs = Task::GetDeadlineMs(timeoutMs);

  if (!mutex->Lock(Task::GetRemainingMs(deadlineMs)))
    return ResultEnum::Busy;

  ResultEnum result = RenewSession(deadlineMs);

  mutex->Unlock();

  return result;
}

ApiClient::ResultEnum ApiClient::SendMeasurement(const MeasurementRequest &measurement, uint32_t timeoutMs)
{
  uint32_t deadlineMs = Task::GetDeadlineMs(timeoutMs);

  if (!mutex->Lock(Task::GetRemainingMs(deadlineMs)))
    return ResultEnum::Busy;

  ResultEnum result = ResultEnum::Success;

  // Without a token there is nothing to authorise the post with, so the
  // session is opened first instead of spending a request that can only come
  // back as a 401.
  if (!session.HasToken())
    result = RenewSession(deadlineMs);

  if (result == ResultEnum::Success)
  {
    result = PostMeasurement(measurement, deadlineMs);

    // A token the server stopped accepting expired on its own schedule, and
    // says nothing about the measurement, which is still perfectly good: it is
    // worth one renewal and one more attempt before it is given up on.
    if (result == ResultEnum::Unauthorized && RenewSession(deadlineMs) == ResultEnum::Success)
      result = PostMeasurement(measurement, deadlineMs);
  }

  mutex->Unlock();

  return result;
}

bool ApiClient::IsAuthenticated() const { return session.HasToken(); }

const char *ApiClient::GetResultName(ResultEnum result)
{
  switch (result)
  {
  case ResultEnum::Success:
    return "Success";

  case ResultEnum::Busy:
    return "Busy";

  case ResultEnum::InvalidRequest:
    return "Bad request";

  case ResultEnum::TransportFailed:
    return "No connection";

  case ResultEnum::Unauthorized:
    return "Login refused";

  case ResultEnum::ServerRefused:
    return "Server error";

  case ResultEnum::InvalidResponse:
    return "Bad response";
  }

  return "Unknown";
}

// ---------------------------------------------------------------------------
// Session
// ---------------------------------------------------------------------------

ApiClient::ResultEnum ApiClient::RenewSession(uint32_t deadlineMs)
{
  if (session.HasRefreshToken())
  {
    ResultEnum result = Refresh(deadlineMs);

    if (result == ResultEnum::Success)
      return result;

    // A refresh that never reached the server says nothing about the session,
    // so the credentials are not spent on a network that is not there.
    if (result == ResultEnum::TransportFailed || result == ResultEnum::Busy)
      return result;

    // The server turned the pair of tokens down, so the whole session is gone
    // and there is nothing left to renew: only the credentials can open it.
    session.Clear();
  }

  return Login(deadlineMs);
}

ApiClient::ResultEnum ApiClient::Login(uint32_t deadlineMs)
{
  LoginRequest request(email, password);

  memset(body, 0, sizeof(body));
  if (!request.ToJson(body, sizeof(body)))
    return ResultEnum::InvalidRequest;

  return PostSession(TokenPath, deadlineMs);
}

ApiClient::ResultEnum ApiClient::Refresh(uint32_t deadlineMs)
{
  RefreshRequest request(session.GetToken(), session.GetRefreshToken());

  // The body is laid out before the request runs, so the answer is free to
  // overwrite the very session the tokens were read from.
  memset(body, 0, sizeof(body));
  if (!request.ToJson(body, sizeof(body)))
    return ResultEnum::InvalidRequest;

  return PostSession(RefreshPath, deadlineMs);
}

ApiClient::ResultEnum ApiClient::PostSession(const char *path, uint32_t deadlineMs)
{
  ResultEnum result = Post(path, nullptr, deadlineMs);

  if (result != ResultEnum::Success)
    return result;

  // This is the only answer whose body is read, so it is also the only one a
  // truncation ruins: a token cut in the middle still looks like a token.
  if (response.IsTruncated())
  {
    session.Clear();
    return ResultEnum::InvalidResponse;
  }

  // An answer that cannot be read leaves no session behind: keeping the old
  // tokens would only send the next request into a 401 it cannot recover from.
  if (!session.TryParse(response.body))
    return ResultEnum::InvalidResponse;

  return ResultEnum::Success;
}

// ---------------------------------------------------------------------------
// Requests
// ---------------------------------------------------------------------------

ApiClient::ResultEnum ApiClient::PostMeasurement(const MeasurementRequest &measurement, uint32_t deadlineMs)
{
  memset(body, 0, sizeof(body));
  if (!measurement.ToJson(body, sizeof(body)) || !BuildAuthorization())
    return ResultEnum::InvalidRequest;

  Headers headers;
  headers.Add("Authorization", authorization);

  return Post(MeasurementPath, &headers, deadlineMs);
}

ApiClient::ResultEnum ApiClient::Post(const char *path, const Headers *headers, uint32_t deadlineMs)
{
  if (!BuildUrl(path))
    return ResultEnum::InvalidRequest;

  uint32_t timeoutMs = GetRequestTimeoutMs(deadlineMs);

  if (timeoutMs == 0)
    return ResultEnum::TransportFailed;

  IHttpClient::ResultEnum result = httpClient->Post(url, body, response, JsonContentType, headers, timeoutMs);

  if (result != IHttpClient::ResultEnum::Success)
    return Translate(result);

  // Told apart from the rest of the errors because it is the only one worth
  // renewing the session for.
  if (response.statusCode == UnauthorizedStatusCode)
    return ResultEnum::Unauthorized;

  if (!response.IsSuccessful())
    return ResultEnum::ServerRefused;

  // Whether the body arrived whole is left to whoever reads it: a measurement
  // the server already took is not worth reporting as a failure over an answer
  // nobody looks at.
  return ResultEnum::Success;
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

bool ApiClient::BuildUrl(const char *path)
{
  int written = snprintf(url, sizeof(url), "%s%s", baseUrl, path);

  return written > 0 && (uint32_t)written < sizeof(url);
}

bool ApiClient::BuildAuthorization()
{
  int written = snprintf(authorization, sizeof(authorization), "Bearer %s", session.GetToken());

  return written > 0 && (uint32_t)written < sizeof(authorization);
}

uint32_t ApiClient::GetRequestTimeoutMs(uint32_t deadlineMs)
{
  uint32_t remainingMs = Task::GetRemainingMs(deadlineMs);

  if (remainingMs < MinimumRequestTimeoutMs)
    return 0;

  // No single request is allowed to eat the whole budget: what is left has to
  // still pay for the renewal and the second attempt that may follow it.
  if (remainingMs > IHttpClient::DefaultTimeoutMs)
    return IHttpClient::DefaultTimeoutMs;

  return remainingMs;
}

ApiClient::ResultEnum ApiClient::Translate(IHttpClient::ResultEnum result)
{
  switch (result)
  {
  case IHttpClient::ResultEnum::Success:
    return ResultEnum::Success;

  case IHttpClient::ResultEnum::Busy:
    return ResultEnum::Busy;

  case IHttpClient::ResultEnum::InvalidUrl:
  case IHttpClient::ResultEnum::RequestTooLarge:
    return ResultEnum::InvalidRequest;

  case IHttpClient::ResultEnum::ConnectionFailed:
  case IHttpClient::ResultEnum::SendFailed:
  case IHttpClient::ResultEnum::ReceiveFailed:
    return ResultEnum::TransportFailed;

  case IHttpClient::ResultEnum::InvalidResponse:
    return ResultEnum::InvalidResponse;
  }

  return ResultEnum::InvalidResponse;
}
