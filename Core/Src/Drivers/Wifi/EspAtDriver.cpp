#include "EspAtDriver.h"
#include "../../FreeRTOS/Mutex.h"
#include "../../FreeRTOS/Task.h"
#include <stdio.h>
#include <string.h>

/** Time the module needs to settle after a reset before it takes commands. */
static const uint32_t ModuleSettleMs = 500;

/** Size of the scratch used to drop the part of an answer that does not fit. */
static const uint32_t DiscardChunkSize = 32;

/** Length of the header that announces an incoming frame. */
static const uint32_t IpdMarkerLength = 5;

EspAtDriver::EspAtDriver(ISerialCommunication *serial)
{
  this->serial = serial;
  // Recursive, so a method called inside a session does not deadlock against
  // the very task that opened it.
  sessionMutex = new RecursiveMutex();
  responseIndex = 0;
  lineIndex = 0;
  commandBuffer[0] = '\0';
  responseBuffer[0] = '\0';
  lineBuffer[0] = '\0';
}

EspAtDriver::~EspAtDriver()
{
  delete sessionMutex;
}

// ---------------------------------------------------------------------------
// Session
// ---------------------------------------------------------------------------

bool EspAtDriver::BeginSession(uint32_t timeoutMs) { return sessionMutex->Lock(timeoutMs); }

void EspAtDriver::EndSession() { sessionMutex->Unlock(); }

// ---------------------------------------------------------------------------
// Module and network
// ---------------------------------------------------------------------------

bool EspAtDriver::Initialize(uint32_t timeoutMs)
{
  sessionMutex->Lock();

  // Some firmware versions announce the end of the boot with "ready" and some
  // stay quiet, so the reset does not decide the outcome: the first command
  // that has to work is the one turning the echo off.
  SendCommand("AT+RST\r\n", "ready", timeoutMs);
  Task::Delay(ModuleSettleMs);
  DiscardPendingInput();

  bool result = SendCommand("ATE0\r\n", "OK", timeoutMs) &&
                SendCommand("AT+CWMODE=1\r\n", "OK", timeoutMs) &&
                SendCommand("AT+CIPMUX=0\r\n", "OK", timeoutMs);

  sessionMutex->Unlock();
  return result;
}

bool EspAtDriver::ConnectToWifi(const char *ssid, const char *password, uint32_t timeoutMs)
{
  if (ssid == nullptr || password == nullptr)
    return false;

  sessionMutex->Lock();

  int written = snprintf(commandBuffer, sizeof(commandBuffer),
                         "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, password);

  bool result = written > 0 && (uint32_t)written < sizeof(commandBuffer) &&
                SendCommand(commandBuffer, "WIFI GOT IP", timeoutMs);

  sessionMutex->Unlock();
  return result;
}

bool EspAtDriver::DisconnectFromWifi(uint32_t timeoutMs)
{
  sessionMutex->Lock();
  bool result = SendCommand("AT+CWQAP\r\n", "OK", timeoutMs);
  sessionMutex->Unlock();
  return result;
}

bool EspAtDriver::IsConnectedToWifi(uint32_t timeoutMs)
{
  sessionMutex->Lock();

  // A module out of a network answers "No AP" and still ends with "OK", so
  // waiting for the answer to end and then looking for the network is what
  // tells both cases apart without burning a whole timeout.
  bool result = SendCommand("AT+CWJAP?\r\n", "OK", timeoutMs) &&
                strstr(responseBuffer, "+CWJAP:") != nullptr;

  sessionMutex->Unlock();
  return result;
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

bool EspAtDriver::OpenConnection(const char *host, uint16_t port, bool ssl, uint32_t timeoutMs)
{
  if (host == nullptr)
    return false;

  sessionMutex->Lock();
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  if (ssl)
  {
    // A bigger TLS buffer is what lets a real certificate chain through.
    // Firmware that dropped this command works with its own buffer, so its
    // answer is not worth failing the connection for.
    SendCommand("AT+CIPSSLSIZE=4096\r\n", "OK", Task::GetRemainingMs(deadline));
  }

  int written = snprintf(commandBuffer, sizeof(commandBuffer),
                         "AT+CIPSTART=\"%s\",\"%s\",%u\r\n",
                         ssl ? "SSL" : "TCP", host, (unsigned int)port);

  bool result = written > 0 && (uint32_t)written < sizeof(commandBuffer) &&
                SendCommand(commandBuffer, "CONNECT", Task::GetRemainingMs(deadline));

  sessionMutex->Unlock();
  return result;
}

bool EspAtDriver::SendData(const void *data, uint32_t size, uint32_t timeoutMs)
{
  if (data == nullptr || size == 0)
    return false;

  sessionMutex->Lock();
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  int written = snprintf(commandBuffer, sizeof(commandBuffer),
                         "AT+CIPSEND=%u\r\n", (unsigned int)size);

  bool result = written > 0 && (uint32_t)written < sizeof(commandBuffer);

  if (result)
  {
    serial->FlushReceive();
    serial->Send(commandBuffer);

    // The module asks for the payload with a bare prompt instead of a line.
    result = WaitForToken(">", Task::GetRemainingMs(deadline));
  }

  if (result)
  {
    // Nothing is flushed here: the answer of the remote host may already be
    // travelling behind the acknowledgement of the module.
    serial->Send(data, size);
    result = WaitForToken("SEND OK", Task::GetRemainingMs(deadline));
  }

  sessionMutex->Unlock();
  return result;
}

uint32_t EspAtDriver::ReadIncomingData(char *buffer, uint32_t bufferSize, uint32_t timeoutMs, bool *truncated)
{
  if (buffer == nullptr || bufferSize == 0)
    return 0;

  sessionMutex->Lock();

  const uint32_t capacity = bufferSize - 1;
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);
  uint32_t written = 0;
  bool overflowed = false;
  bool finished = false;

  buffer[0] = '\0';
  ResetLine();

  // Nothing is flushed on entry: by the time this runs the module may have
  // already started forwarding the answer into the serial port.
  //
  // The deadline is checked here as well, and not only through the reads: a
  // host that never stops sending would otherwise keep this loop fed forever.
  while (!finished && Task::GetRemainingMs(deadline) > 0)
  {
    char datum;

    if (!serial->Read(&datum, 1, Task::GetRemainingMs(deadline)))
      break;

    AppendToLine(datum);

    // The payload of a frame is announced as "+IPD,<length>:" and follows the
    // colon straight away, so it is taken in bulk instead of byte by byte.
    if (datum == ':')
    {
      uint32_t length = ParseIpdLength();
      ResetLine();

      if (length > 0 && !ReadIpdPayload(buffer, capacity, written, length, deadline, overflowed))
        break;

      continue;
    }

    // A complete line carries a report of the module rather than payload.
    if (datum == '\n')
    {
      finished = strstr(lineBuffer, "CLOSED") != nullptr ||
                 strstr(lineBuffer, "ERROR") != nullptr;
      ResetLine();
    }
  }

  buffer[written] = '\0';

  // Leaving the loop without having seen the connection close means the answer
  // was cut short, which is as incomplete as one that did not fit.
  if (truncated != nullptr)
    *truncated = overflowed || !finished;

  sessionMutex->Unlock();
  return written;
}

bool EspAtDriver::CloseConnection(uint32_t timeoutMs)
{
  sessionMutex->Lock();
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  serial->FlushReceive();
  serial->Send("AT+CIPCLOSE\r\n");
  bool result = WaitForToken("OK", Task::GetRemainingMs(deadline));

  // The remote host closing first is how an exchange with "Connection: close"
  // normally ends, and the module then rejects the command. Either way no
  // connection is left open, which is what the caller asked for.
  if (!result && strstr(responseBuffer, "ERROR") != nullptr)
    result = true;

  sessionMutex->Unlock();
  return result;
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

bool EspAtDriver::SendCommand(const char *command, const char *expectedToken, uint32_t timeoutMs)
{
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  // Whatever the previous command left behind would otherwise be scanned as
  // if it were part of the answer to this one.
  serial->FlushReceive();
  serial->Send(command);

  return WaitForToken(expectedToken, Task::GetRemainingMs(deadline));
}

bool EspAtDriver::WaitForToken(const char *expectedToken, uint32_t timeoutMs)
{
  uint32_t deadline = Task::GetDeadlineMs(timeoutMs);

  responseIndex = 0;
  responseBuffer[0] = '\0';

  for (;;)
  {
    char datum;

    if (!serial->Read(&datum, 1, Task::GetRemainingMs(deadline)))
      return false;

    AppendToResponse(datum);

    if (strstr(responseBuffer, expectedToken) != nullptr)
      return true;

    if (strstr(responseBuffer, "ERROR") != nullptr ||
        strstr(responseBuffer, "FAIL") != nullptr)
      return false;
  }
}

void EspAtDriver::DiscardPendingInput() { serial->FlushReceive(); }

void EspAtDriver::AppendToResponse(char datum)
{
  if (responseIndex >= ESP_AT_RESPONSE_BUFFER_SIZE - 1)
  {
    // Only the tail can hold the beginning of a token still being matched, so
    // keeping it lets a token straddling the slide be found anyway.
    const uint32_t kept = (ESP_AT_RESPONSE_BUFFER_SIZE - 1) / 2;
    memmove(responseBuffer, responseBuffer + responseIndex - kept, kept);
    responseIndex = kept;
  }

  responseBuffer[responseIndex++] = datum;
  responseBuffer[responseIndex] = '\0';
}

void EspAtDriver::AppendToLine(char datum)
{
  if (lineIndex >= ESP_AT_LINE_BUFFER_SIZE - 1)
  {
    const uint32_t kept = (ESP_AT_LINE_BUFFER_SIZE - 1) / 2;
    memmove(lineBuffer, lineBuffer + lineIndex - kept, kept);
    lineIndex = kept;
  }

  lineBuffer[lineIndex++] = datum;
  lineBuffer[lineIndex] = '\0';
}

void EspAtDriver::ResetLine()
{
  lineIndex = 0;
  lineBuffer[0] = '\0';
}

bool EspAtDriver::ReadIpdPayload(char *buffer, uint32_t capacity, uint32_t &written,
                                 uint32_t length, uint32_t deadline, bool &overflowed)
{
  while (length > 0)
  {
    uint32_t room = capacity - written;

    if (room == 0)
    {
      // The answer no longer fits, but the bytes still have to leave the
      // module: abandoning them would misalign every frame after this one.
      overflowed = true;
      return DiscardExactly(length, deadline);
    }

    uint32_t chunk = (length < room) ? length : room;

    if (!ReadExactly(buffer + written, chunk, deadline))
      return false;

    written += chunk;
    length -= chunk;
  }

  return true;
}

bool EspAtDriver::ReadExactly(void *buffer, uint32_t size, uint32_t deadline)
{
  // The timeout of the serial port applies to each byte, which is the useful
  // meaning here: the bytes of a frame are already travelling, so what has to
  // be bounded is a stream going silent halfway through.
  if (serial->Read(buffer, size, Task::GetRemainingMs(deadline)))
    return true;

  // A partial read leaves the counter of the serial port mid-way, and the next
  // read would carry it over into a different buffer.
  serial->FlushReader();
  return false;
}

bool EspAtDriver::DiscardExactly(uint32_t size, uint32_t deadline)
{
  char discardBuffer[DiscardChunkSize];

  while (size > 0)
  {
    uint32_t chunk = (size < DiscardChunkSize) ? size : DiscardChunkSize;

    if (!ReadExactly(discardBuffer, chunk, deadline))
      return false;

    size -= chunk;
  }

  return true;
}

uint32_t EspAtDriver::ParseIpdLength() const
{
  const char *marker = strstr(lineBuffer, "+IPD,");

  if (marker == nullptr)
    return 0;

  uint32_t length = 0;
  const char *cursor = marker + IpdMarkerLength;

  while (*cursor >= '0' && *cursor <= '9')
  {
    length = length * 10 + (uint32_t)(*cursor - '0');
    cursor++;
  }

  // Anything other than the colon right after the digits means the line only
  // looked like a frame header.
  return (*cursor == ':') ? length : 0;
}
