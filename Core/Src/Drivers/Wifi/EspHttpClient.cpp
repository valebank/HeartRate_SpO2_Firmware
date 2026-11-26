#include "EspHttpClient.h"
#include "../../FreeRTOS/Task.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/** Media type assumed when a request carries a body and none was given. */
static const char *DefaultContentType = "application/json";

/** Time kept aside to close the connection, even after the request timed out. */
static const uint32_t CloseConnectionTimeoutMs = 2000;

/** Shortest start line that still carries a status code: "HTTP/1.1 200". */
static const uint32_t StatusLineMinLength = 12;

/** Offset of the status code inside the start line. */
static const uint32_t StatusCodeOffset = 9;

/** Amount of digits of a status code. */
static const uint32_t StatusCodeDigits = 3;

// ---------------------------------------------------------------------------
// Text helpers
// ---------------------------------------------------------------------------

static char ToLower(char character)
{
  return (character >= 'A' && character <= 'Z') ? (char)(character - 'A' + 'a') : character;
}

/** Case insensitive search of a null terminated needle inside a bounded text. */
static const char *FindIgnoreCase(const char *text, uint32_t length, const char *needle)
{
  uint32_t needleLength = strlen(needle);

  if (needleLength == 0 || needleLength > length)
    return nullptr;

  for (uint32_t start = 0; start + needleLength <= length; start++)
  {
    uint32_t matched = 0;

    while (matched < needleLength && ToLower(text[start + matched]) == ToLower(needle[matched]))
      matched++;

    if (matched == needleLength)
      return text + start;
  }

  return nullptr;
}

/** Tells whether the header block announces a body streamed in chunks. */
static bool HasChunkedEncoding(const char *headers, uint32_t length)
{
  const char *field = FindIgnoreCase(headers, length, "transfer-encoding:");

  if (field == nullptr)
    return false;

  // Only the value of that field counts, so the search stops at its line.
  uint32_t remaining = length - (uint32_t)(field - headers);
  const char *lineEnd = (const char *)memchr(field, '\n', remaining);
  uint32_t fieldLength = (lineEnd != nullptr) ? (uint32_t)(lineEnd - field) : remaining;

  return FindIgnoreCase(field, fieldLength, "chunked") != nullptr;
}

static bool IsHexDigit(char character)
{
  return (character >= '0' && character <= '9') ||
         (character >= 'a' && character <= 'f') ||
         (character >= 'A' && character <= 'F');
}

static uint32_t GetHexValue(char character)
{
  if (character >= '0' && character <= '9')
    return (uint32_t)(character - '0');

  return (uint32_t)(ToLower(character) - 'a' + 10);
}

/**
 * Rebuilds a body streamed in chunks into the plain content, in place.
 *
 * Each chunk is announced by its size in hexadecimal on a line of its own, and
 * a size of zero closes the body. Only the content is kept, so what the caller
 * ends up reading is the same it would get from a body sent in one piece.
 */
static void DecodeChunkedBody(char *body, uint32_t &length)
{
  uint32_t read = 0;
  uint32_t written = 0;

  while (read < length)
  {
    uint32_t chunkLength = 0;
    bool hasDigits = false;

    while (read < length && IsHexDigit(body[read]))
    {
      chunkLength = chunkLength * 16 + GetHexValue(body[read]);
      read++;
      hasDigits = true;
    }

    if (!hasDigits)
      break;

    // Whatever follows the size, such as a chunk extension, is not content.
    while (read < length && body[read] != '\n')
      read++;

    read++;

    if (chunkLength == 0)
      break;

    // A stream cut short by a timeout leaves less than announced, and what did
    // arrive is still worth keeping.
    if (read >= length)
      break;

    if (chunkLength > length - read)
      chunkLength = length - read;

    memmove(body + written, body + read, chunkLength);
    written += chunkLength;
    read += chunkLength;

    // The chunk closes with its own line break before the next size.
    while (read < length && (body[read] == '\r' || body[read] == '\n'))
      read++;
  }

  body[written] = '\0';
  length = written;
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

EspHttpClient::EspHttpClient(EspAtDriver *driver)
{
  this->driver = driver;
  requestBuffer[0] = '\0';
  rawResponseBuffer[0] = '\0';
}

// ---------------------------------------------------------------------------
// IHttpClient
// ---------------------------------------------------------------------------

IHttpClient::ResultEnum EspHttpClient::Get(const char *url, HttpResponse &response,
                                           const Headers *headers, uint32_t timeoutMs)
{
  return Execute("GET", url, nullptr, nullptr, response, headers, timeoutMs);
}

IHttpClient::ResultEnum EspHttpClient::Post(const char *url, const char *body, HttpResponse &response,
                                            const char *contentType, const Headers *headers,
                                            uint32_t timeoutMs)
{
  return Execute("POST", url, body, contentType, response, headers, timeoutMs);
}

IHttpClient::ResultEnum EspHttpClient::Put(const char *url, const char *body, HttpResponse &response,
                                           const char *contentType, const Headers *headers,
                                           uint32_t timeoutMs)
{
  return Execute("PUT", url, body, contentType, response, headers, timeoutMs);
}

IHttpClient::ResultEnum EspHttpClient::Delete(const char *url, HttpResponse &response,
                                              const Headers *headers, uint32_t timeoutMs)
{
  return Execute("DELETE", url, nullptr, nullptr, response, headers, timeoutMs);
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

IHttpClient::ResultEnum EspHttpClient::Execute(const char *method, const char *url, const char *body,
                                               const char *contentType, HttpResponse &response,
                                               const Headers *headers, uint32_t timeoutMs)
{
  response.Clear();

  Url parsed(url);

  if (!parsed.IsValid())
    return ResultEnum::InvalidUrl;

  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  // The exchange spans several commands, and another task slipping one in
  // between would answer the wrong request with the wrong data.
  if (!driver->BeginSession(timeoutMs))
    return ResultEnum::Busy;

  uint32_t requestLength = 0;

  if (!BuildRequest(method, parsed, body, contentType, headers, requestLength))
  {
    driver->EndSession();
    return ResultEnum::RequestTooLarge;
  }

  if (!driver->OpenConnection(parsed.GetHost(), parsed.GetPort(), parsed.IsSsl(),
                              Task::GetRemainingMs(deadline)))
  {
    driver->EndSession();
    return ResultEnum::ConnectionFailed;
  }

  // From here on a connection is open, and every path has to close it.
  ResultEnum result = ResultEnum::Success;

  if (!driver->SendData(requestBuffer, requestLength, Task::GetRemainingMs(deadline)))
  {
    result = ResultEnum::SendFailed;
  }
  else
  {
    bool truncated = false;
    uint32_t rawLength = driver->ReadIncomingData(rawResponseBuffer, sizeof(rawResponseBuffer),
                                                  Task::GetRemainingMs(deadline), &truncated);

    if (rawLength == 0)
      result = ResultEnum::ReceiveFailed;
    else if (!ParseResponse(rawResponseBuffer, rawLength, response))
      result = ResultEnum::InvalidResponse;
    else if (truncated)
      response.truncated = true;
  }

  // Closing gets a budget of its own: the request may have run out of time,
  // and leaving the connection open would break the request after this one.
  driver->CloseConnection(CloseConnectionTimeoutMs);
  driver->EndSession();

  return result;
}

bool EspHttpClient::BuildRequest(const char *method, const Url &url, const char *body,
                                 const char *contentType, const Headers *headers, uint32_t &length)
{
  uint32_t position = 0;

  if (!AppendToRequest(position, "%s %s HTTP/1.1\r\nHost: %s\r\n",
                       method, url.GetPath(), url.GetHost()))
    return false;

  if (body != nullptr)
  {
    const char *type = (contentType != nullptr) ? contentType : DefaultContentType;

    if (!AppendToRequest(position, "Content-Type: %s\r\nContent-Length: %u\r\n",
                         type, (unsigned int)strlen(body)))
      return false;
  }

  if (headers != nullptr)
  {
    for (uint8_t index = 0; index < headers->GetCount(); index++)
    {
      if (!AppendToRequest(position, "%s: %s\r\n",
                           headers->GetKey(index), headers->GetValue(index)))
        return false;
    }
  }

  // Asking the server to close is what marks the end of the answer: the module
  // reports the closed connection, and nothing else would say where it ends.
  if (!AppendToRequest(position, "Connection: close\r\n\r\n"))
    return false;

  if (body != nullptr && !AppendToRequest(position, "%s", body))
    return false;

  length = position;
  return true;
}

bool EspHttpClient::AppendToRequest(uint32_t &position, const char *format, ...)
{
  uint32_t room = sizeof(requestBuffer) - position;

  va_list arguments;
  va_start(arguments, format);
  int written = vsnprintf(requestBuffer + position, room, format, arguments);
  va_end(arguments);

  // A piece that had to be cut to fit would travel as a malformed request.
  if (written <= 0 || (uint32_t)written >= room)
    return false;

  position += (uint32_t)written;
  return true;
}

bool EspHttpClient::ParseResponse(const char *raw, uint32_t rawLength, HttpResponse &response)
{
  if (rawLength < StatusLineMinLength || strncmp(raw, "HTTP/1.", 7) != 0)
    return false;

  const char *statusCode = raw + StatusCodeOffset;
  uint16_t parsedStatusCode = 0;

  for (uint32_t digit = 0; digit < StatusCodeDigits; digit++)
  {
    if (statusCode[digit] < '0' || statusCode[digit] > '9')
      return false;

    parsedStatusCode = parsedStatusCode * 10 + (uint16_t)(statusCode[digit] - '0');
  }

  response.statusCode = parsedStatusCode;

  // An answer with no empty line is a header block that never ended, which is
  // still worth reporting: the status code alone tells what happened.
  const char *separator = strstr(raw, "\r\n\r\n");

  if (separator == nullptr)
    return true;

  const char *bodyStart = separator + 4;
  uint32_t headerLength = (uint32_t)(separator - raw);
  uint32_t bodyLength = rawLength - (uint32_t)(bodyStart - raw);

  if (bodyLength > HttpResponse::BodyCapacity)
  {
    bodyLength = HttpResponse::BodyCapacity;
    response.truncated = true;
  }

  memcpy(response.body, bodyStart, bodyLength);
  response.body[bodyLength] = '\0';
  response.bodyLength = bodyLength;

  // A server is free to stream the body in chunks even when the connection is
  // asked to close, and that framing is not part of the content.
  if (HasChunkedEncoding(raw, headerLength))
    DecodeChunkedBody(response.body, response.bodyLength);

  return true;
}
