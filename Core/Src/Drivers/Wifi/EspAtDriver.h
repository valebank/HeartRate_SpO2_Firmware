#ifndef ESPATDRIVER_H_
#define ESPATDRIVER_H_

#include "../../Interfaces/Communication/ISerialCommunication.h"
#include <stdint.h>

#ifndef ESP_AT_COMMAND_BUFFER_SIZE
#define ESP_AT_COMMAND_BUFFER_SIZE 128
#endif

#ifndef ESP_AT_RESPONSE_BUFFER_SIZE
#define ESP_AT_RESPONSE_BUFFER_SIZE 128
#endif

#ifndef ESP_AT_LINE_BUFFER_SIZE
#define ESP_AT_LINE_BUFFER_SIZE 64
#endif

class IMutex;

/**
 * Driver for ESP8266 and ESP32 modules controlled with AT commands over UART.
 *
 * Every method blocks the calling task until the module answers or the
 * timeout expires, waiting on the serial port instead of polling it, so the
 * CPU stays available to the rest of the system while the module works.
 *
 * Thread-safe: each method is serialised on the module. A sequence that must
 * not be interleaved with another task, such as a whole HTTP exchange, has to
 * be wrapped between BeginSession() and EndSession().
 *
 * Typical usage:
 *   esp.Initialize();
 *   esp.ConnectToWifi("MyNetwork", "MyPassword");
 *
 *   esp.BeginSession();
 *   esp.OpenConnection("api.example.com", 443, true);
 *   esp.SendData(request, requestLength);
 *   esp.ReadIncomingData(buffer, sizeof(buffer), 15000);
 *   esp.CloseConnection();
 *   esp.EndSession();
 */
class EspAtDriver
{
public:
  /** Default time a plain AT command is allowed to take. */
  static const uint32_t DefaultTimeoutMs = 5000;

  /** Joining a network involves a DHCP lease, so it needs a longer wait. */
  static const uint32_t JoinNetworkTimeoutMs = 20000;

  /** Opening an SSL connection includes the whole TLS handshake. */
  static const uint32_t OpenConnectionTimeoutMs = 20000;

  EspAtDriver(ISerialCommunication *serial);
  virtual ~EspAtDriver();

  // -------------------------------------------------------------------------
  // Session
  // -------------------------------------------------------------------------

  /**
   * Reserves the module for the calling task, so a sequence of operations is
   * not interleaved with another task. Reentrant for the owning task, which
   * must call EndSession() once per successful call.
   *
   * @param timeoutMs Maximum time to wait for the module to be free.
   *
   * @returns True when the module was reserved. False on timeout.
   */
  bool BeginSession(uint32_t timeoutMs = DefaultTimeoutMs);

  /** Releases the module reserved by BeginSession(). */
  void EndSession();

  // -------------------------------------------------------------------------
  // Module and network
  // -------------------------------------------------------------------------

  /**
   * Resets the module and leaves it ready to work: echo off, station mode and
   * a single connection at a time.
   *
   * Turning the echo off matters beyond saving bandwidth: the module would
   * otherwise send every command back, and those bytes look exactly like the
   * answers this driver scans for.
   *
   * @param timeoutMs Maximum time to wait for each step.
   *
   * @returns True when the module is ready.
   */
  bool Initialize(uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Joins the given WiFi network and waits until an IP address is granted.
   *
   * @param ssid Name of the network.
   * @param password Password of the network.
   * @param timeoutMs Maximum time to wait for the lease.
   *
   * @returns True when the module joined the network.
   */
  bool ConnectToWifi(const char *ssid, const char *password, uint32_t timeoutMs = JoinNetworkTimeoutMs);

  /**
   * Leaves the current WiFi network.
   *
   * @param timeoutMs Maximum time to wait for the module.
   *
   * @returns True when the module left the network.
   */
  bool DisconnectFromWifi(uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Asks the module whether it is still joined to a network.
   *
   * @param timeoutMs Maximum time to wait for the answer.
   *
   * @returns True when the module is joined to a network.
   */
  bool IsConnectedToWifi(uint32_t timeoutMs = DefaultTimeoutMs);

  // -------------------------------------------------------------------------
  // Transport
  // -------------------------------------------------------------------------

  /**
   * Opens a TCP or SSL connection against the given host.
   *
   * @param host Host name or IP address.
   * @param port Port to connect to.
   * @param ssl True to negotiate TLS, false for a plain TCP connection.
   * @param timeoutMs Maximum time to wait for the connection.
   *
   * @returns True when the connection is established.
   */
  bool OpenConnection(const char *host, uint16_t port, bool ssl, uint32_t timeoutMs = OpenConnectionTimeoutMs);

  /**
   * Sends the given data through the open connection.
   *
   * @param data The data to send.
   * @param size The size of the data to send.
   * @param timeoutMs Maximum time to wait for the module to accept it.
   *
   * @returns True when the module reported the data as sent.
   */
  bool SendData(const void *data, uint32_t size, uint32_t timeoutMs = DefaultTimeoutMs);

  /**
   * Collects the data the remote host sends back, until the connection is
   * closed or the timeout expires.
   *
   * Data beyond the capacity of the buffer is read and discarded rather than
   * left behind, so the module and this driver stay in step.
   *
   * @param buffer Destination buffer, always null terminated on return.
   * @param bufferSize Capacity of the buffer, including the null terminator.
   * @param timeoutMs Maximum time to wait for the whole answer.
   * @param truncated Set to true when the answer is incomplete, either because
   *                  it did not fit or because it was cut short. May be null.
   *
   * @returns The number of bytes written to the buffer.
   */
  uint32_t ReadIncomingData(char *buffer, uint32_t bufferSize, uint32_t timeoutMs, bool *truncated = nullptr);

  /**
   * Closes the open connection. Succeeds as well when the remote host had
   * already closed it, because there is nothing left to do in that case.
   *
   * @param timeoutMs Maximum time to wait for the module.
   *
   * @returns True when no connection is left open.
   */
  bool CloseConnection(uint32_t timeoutMs = DefaultTimeoutMs);

private:
  ISerialCommunication *serial;
  IMutex *sessionMutex;
  char commandBuffer[ESP_AT_COMMAND_BUFFER_SIZE];
  char responseBuffer[ESP_AT_RESPONSE_BUFFER_SIZE];
  uint32_t responseIndex;
  char lineBuffer[ESP_AT_LINE_BUFFER_SIZE];
  uint32_t lineIndex;

  /** Sends a command and waits until the expected answer shows up. */
  bool SendCommand(const char *command, const char *expectedToken, uint32_t timeoutMs);

  /** Reads the serial port until the expected answer shows up. */
  bool WaitForToken(const char *expectedToken, uint32_t timeoutMs);

  /** Discards whatever the module left in the serial port. */
  void DiscardPendingInput();

  /** Appends a byte to the answer being scanned, sliding it when it fills. */
  void AppendToResponse(char datum);

  /** Appends a byte to the line being scanned, sliding it when it fills. */
  void AppendToLine(char datum);

  /** Drops the line being scanned, so the next one starts clean. */
  void ResetLine();

  /** Takes the payload of one frame into the buffer, dropping what overflows. */
  bool ReadIpdPayload(char *buffer, uint32_t capacity, uint32_t &written,
                      uint32_t length, uint32_t deadline, bool &overflowed);

  /** Reads exactly the given amount of bytes, or fails on timeout. */
  bool ReadExactly(void *buffer, uint32_t size, uint32_t deadline);

  /** Reads and discards exactly the given amount of bytes. */
  bool DiscardExactly(uint32_t size, uint32_t deadline);

  /** Reads the length announced by an "+IPD," frame, or zero when malformed. */
  uint32_t ParseIpdLength() const;
};

#endif /* ESPATDRIVER_H_ */
