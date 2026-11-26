#ifndef SERVICES_JSON_JSONREADER_H_
#define SERVICES_JSON_JSONREADER_H_

#include <stdint.h>
#include <string.h>

/**
 * Reads string fields out of a flat JSON object.
 *
 * Only what the API answers with is supported: an object whose fields are
 * strings, with no nesting and no arrays. A field that is not there, or whose
 * value does not fit in the buffer given for it, is reported as missing rather
 * than silently cut short, because half a token is worse than no token at all.
 *
 * The reader keeps a pointer to the text, so the text has to outlive it.
 *
 * Example:
 *   JsonReader reader(response.body);
 *   char token[512];
 *
 *   if (reader.TryGetString("token", token, sizeof(token))) { ... }
 */
class JsonReader
{
public:
  /**
   * @param json The object to read, null terminated.
   */
  JsonReader(const char *json) { this->json = json; }

  /**
   * Reads the value of a string field.
   *
   * @param key Name of the field to read.
   * @param value Where the value is written. Always null terminated.
   * @param valueSize Capacity of the buffer, including the null terminator.
   *
   * @returns True when the field was there and its value fitted.
   */
  bool TryGetString(const char *key, char *value, uint32_t valueSize) const
  {
    if (value == nullptr || valueSize == 0)
      return false;

    value[0] = 0;

    const char *cursor = FindValue(key);

    if (cursor == nullptr || *cursor != '"')
      return false;

    cursor++;

    uint32_t written = 0;

    while (*cursor != 0 && *cursor != '"')
    {
      char character = *cursor;

      if (character == '\\')
      {
        cursor++;

        if (!TryUnescape(*cursor, character))
        {
          value[0] = 0;
          return false;
        }
      }

      // The null terminator needs a byte of its own, so a value that fills the
      // buffer exactly is still reported as not fitting.
      if (written + 1 >= valueSize)
      {
        value[0] = 0;
        return false;
      }

      value[written++] = character;
      cursor++;
    }

    // A value whose closing quote never arrived came out of a body that was
    // cut short, and what did arrive of it is not the whole value.
    if (*cursor != '"')
    {
      value[0] = 0;
      return false;
    }

    value[written] = 0;

    return true;
  }

private:
  const char *json;

  /** Finds where the value of the given field starts, or null when there is none. */
  const char *FindValue(const char *key) const
  {
    if (json == nullptr || key == nullptr || key[0] == 0)
      return nullptr;

    uint32_t keyLength = (uint32_t)strlen(key);
    const char *cursor = json;

    while (true)
    {
      // The opening quote is part of what is searched for, so a longer field
      // ending in the same name, such as "refreshToken" against "token", is
      // not mistaken for it.
      cursor = strchr(cursor, '"');

      if (cursor == nullptr)
        return nullptr;

      const char *name = cursor + 1;

      if (strncmp(name, key, keyLength) == 0 && name[keyLength] == '"')
      {
        const char *separator = SkipWhitespace(name + keyLength + 1);

        if (*separator == ':')
          return SkipWhitespace(separator + 1);
      }

      cursor++;
    }
  }

  static const char *SkipWhitespace(const char *cursor)
  {
    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r' || *cursor == '\n')
      cursor++;

    return cursor;
  }

  /**
   * Turns the character behind a backslash into the one it stands for.
   *
   * The "\\u" form is refused: the values read here are tokens, which are
   * plain text by construction, and decoding it properly means dealing with
   * characters that do not fit in a single byte.
   */
  static bool TryUnescape(char escaped, char &character)
  {
    switch (escaped)
    {
    case '"':
    case '\\':
    case '/':
      character = escaped;
      return true;

    case 'b':
      character = '\b';
      return true;

    case 'f':
      character = '\f';
      return true;

    case 'n':
      character = '\n';
      return true;

    case 'r':
      character = '\r';
      return true;

    case 't':
      character = '\t';
      return true;

    default:
      return false;
    }
  }
};

#endif /* SERVICES_JSON_JSONREADER_H_ */
