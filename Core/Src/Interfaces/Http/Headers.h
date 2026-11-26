#ifndef HEADERS_H_
#define HEADERS_H_

#include <stdint.h>

#ifndef HEADERS_MAX_COUNT
#define HEADERS_MAX_COUNT 8
#endif

/**
 * Fixed-capacity collection of HTTP header key-value pairs.
 *
 * Stores pointers only — the caller is responsible for keeping the key and
 * value strings alive for the duration of the HTTP request.
 *
 * Example:
 *   Headers headers;
 *   headers.Add("Authorization", "Bearer mytoken123");
 *   headers.Add("X-Custom-Header", "value");
 *   http->Get("https://api.example.com/data", response, &headers);
 */
class Headers
{
private:
  struct Entry
  {
    const char *key;
    const char *value;
  };

  Entry entries[HEADERS_MAX_COUNT];
  uint8_t count;

public:
  Headers()
  {
    this->count = 0;

    for (uint8_t i = 0; i < HEADERS_MAX_COUNT; i++)
    {
      entries[i].key = nullptr;
      entries[i].value = nullptr;
    }
  }

  /**
   * Adds a header entry. Silently ignored when the capacity is reached.
   *
   * @param key Header name (e.g. "Authorization").
   * @param value Header value (e.g. "Bearer token").
   */
  void Add(const char *key, const char *value)
  {
    if (count >= HEADERS_MAX_COUNT)
      return;

    entries[count].key = key;
    entries[count].value = value;
    count++;
  }

  /** Removes every entry, so the collection can be reused. */
  void Clear() { count = 0; }

  uint8_t GetCount() const { return count; }

  const char *GetKey(uint8_t index) const
  {
    if (index >= count)
      return nullptr;

    return entries[index].key;
  }

  const char *GetValue(uint8_t index) const
  {
    if (index >= count)
      return nullptr;

    return entries[index].value;
  }
};

#endif /* HEADERS_H_ */
