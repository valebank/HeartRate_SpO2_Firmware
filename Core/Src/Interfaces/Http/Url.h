#ifndef URL_H_
#define URL_H_

#include <stdint.h>
#include <string.h>

#ifndef URL_HOST_MAX_SIZE
#define URL_HOST_MAX_SIZE 64
#endif

#ifndef URL_PATH_MAX_SIZE
#define URL_PATH_MAX_SIZE 128
#endif

/**
 * Parses an HTTP/HTTPS URL into its components.
 *
 * Supports:
 *   http://hostname/path
 *   https://hostname/path
 *   http://hostname:port/path
 *   https://hostname:port/path
 *
 * Default ports: http → 80, https → 443.
 * If no path is present the path is set to "/".
 *
 * Example:
 *   Url url("https://api.example.com/v1/data");
 *   if (url.IsValid())
 *   {
 *       // url.GetHost()  → "api.example.com"
 *       // url.GetPort()  → 443
 *       // url.GetPath()  → "/v1/data"
 *       // url.IsSsl()    → true
 *   }
 */
class Url
{
private:
    char host[URL_HOST_MAX_SIZE];
    char path[URL_PATH_MAX_SIZE];
    uint16_t port;
    bool ssl;
    bool valid;

public:
    Url(const char *url)
    {
        this->port = 0;
        this->ssl = false;
        this->valid = false;

        memset(host, 0, sizeof(host));
        memset(path, 0, sizeof(path));
        Parse(url);
    }

    bool IsValid() const { return valid; }
    bool IsSsl() const { return ssl; }
    uint16_t GetPort() const { return port; }
    const char *GetHost() const { return host; }
    const char *GetPath() const { return path; }

private:
    void Parse(const char *url)
    {
        if (url == nullptr)
            return;

        // Determine scheme
        const char *cursor = url;
        if (strncmp(cursor, "https://", 8) == 0)
        {
            ssl = true;
            port = 443;
            cursor += 8;
        }
        else if (strncmp(cursor, "http://", 7) == 0)
        {
            ssl = false;
            port = 80;
            cursor += 7;
        }
        else
        {
            return; // unsupported or missing scheme
        }

        // Find the end of the authority (host[:port]) — ends at '/' or '\0'
        const char *authorityStart = cursor;
        const char *slash = strchr(cursor, '/');

        uint32_t authorityLen = (slash != nullptr)
                                    ? (uint32_t)(slash - authorityStart)
                                    : (uint32_t)strlen(authorityStart);

        // Check for explicit port in the authority (colon)
        const char *colon = nullptr;
        for (uint32_t i = 0; i < authorityLen; i++)
        {
            if (authorityStart[i] == ':')
            {
                colon = authorityStart + i;
                break;
            }
        }

        if (colon != nullptr)
        {
            // Host is everything before the colon
            uint32_t hostLen = (uint32_t)(colon - authorityStart);
            if (hostLen >= sizeof(host))
                return;
            memcpy(host, authorityStart, hostLen);
            host[hostLen] = '\0';

            // Port is everything between colon and end of authority
            uint32_t portStrLen = authorityLen - hostLen - 1;
            if (portStrLen == 0 || portStrLen > 5)
                return;
            char portStr[6] = {0};
            memcpy(portStr, colon + 1, portStrLen);
            port = 0;
            for (uint32_t i = 0; i < portStrLen; i++)
            {
                if (portStr[i] < '0' || portStr[i] > '9')
                    return;
                port = port * 10 + (uint16_t)(portStr[i] - '0');
            }
        }
        else
        {
            // No explicit port — use scheme default
            if (authorityLen >= sizeof(host))
                return;
            memcpy(host, authorityStart, authorityLen);
            host[authorityLen] = '\0';
        }

        // Path: everything from the first slash onward
        if (slash != nullptr)
        {
            uint32_t pathLen = (uint32_t)strlen(slash);
            if (pathLen >= sizeof(path))
                pathLen = sizeof(path) - 1;
            memcpy(path, slash, pathLen);
            path[pathLen] = '\0';
        }
        else
        {
            path[0] = '/';
            path[1] = '\0';
        }

        valid = (host[0] != '\0' && port != 0);
    }
};

#endif /* URL_H_ */
