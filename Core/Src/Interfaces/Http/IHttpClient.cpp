#include "IHttpClient.h"

const char *IHttpClient::GetResultName(ResultEnum result)
{
  switch (result)
  {
  case ResultEnum::Success:
    return "Success";

  case ResultEnum::Busy:
    return "Busy";

  case ResultEnum::InvalidUrl:
    return "Invalid URL";

  case ResultEnum::RequestTooLarge:
    return "Request too big";

  case ResultEnum::ConnectionFailed:
    return "No connection";

  case ResultEnum::SendFailed:
    return "Send failed";

  case ResultEnum::ReceiveFailed:
    return "No answer";

  case ResultEnum::InvalidResponse:
    return "Bad response";
  }

  return "Unknown";
}
