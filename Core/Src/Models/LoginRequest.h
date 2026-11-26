#ifndef MODELS_LOGINREQUEST_H_
#define MODELS_LOGINREQUEST_H_

#include "../Services/Json/JsonWriter.h"
#include <stdint.h>

/**
 * Credentials posted to /account/token to open a session.
 *
 * Stores pointers only, the way Headers does: the caller is responsible for
 * keeping the email and the password alive while the request is laid out.
 * That costs nothing here, because both come from constants of the program.
 *
 * Example:
 *   LoginRequest request("mail@example.com", "Pass");
 *   char body[LoginRequest::JsonMaxSize];
 *
 *   if (request.ToJson(body, sizeof(body))) { ... }
 */
class LoginRequest
{
public:
  /** Buffer size that holds any pair of credentials worth sending. */
  static const uint32_t JsonMaxSize = 192;

  /**
   * @param email Email of the account.
   * @param password Password of the account.
   */
  LoginRequest(const char *email, const char *password)
  {
    this->email = email;
    this->password = password;
  }

  const char *GetEmail() const { return email; }
  const char *GetPassword() const { return password; }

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
    writer.WriteString("email", email);
    writer.WriteString("password", password);
    writer.EndObject();

    return writer.IsValid();
  }

private:
  const char *email;
  const char *password;
};

#endif /* MODELS_LOGINREQUEST_H_ */
