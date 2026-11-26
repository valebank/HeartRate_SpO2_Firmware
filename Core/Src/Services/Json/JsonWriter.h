#ifndef SERVICES_JSON_JSONWRITER_H_
#define SERVICES_JSON_JSONWRITER_H_

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/**
 * Lays a flat JSON object out into a buffer the caller owns.
 *
 * The writer never grows the buffer: the first piece that does not fit turns
 * the whole writer invalid, and it stays invalid, so a request either travels
 * complete or is refused instead of going out cut in half. IsValid() is what
 * says which of the two happened.
 *
 * Only what this project exchanges with the API is supported: an object with
 * string and number fields, no nesting and no arrays.
 *
 * Example:
 *   char buffer[64];
 *   JsonWriter writer(buffer, sizeof(buffer));
 *
 *   writer.BeginObject();
 *   writer.WriteNumber("heartRate", 72.0);
 *   writer.EndObject();
 *
 *   if (writer.IsValid()) { ... }   // buffer holds {"heartRate":72.00}
 */
class JsonWriter
{
public:
  /**
   * @param buffer Where the object is laid out. Cleared on construction, and
   *        always null terminated afterwards.
   * @param bufferSize Capacity of the buffer, including the null terminator.
   */
  JsonWriter(char *buffer, uint32_t bufferSize)
  {
    this->buffer = buffer;
    this->capacity = bufferSize;
    this->position = 0;
    this->valid = (buffer != nullptr && bufferSize > 0);
    this->needsSeparator = false;

    // The whole buffer is cleared, and not only its first byte: an object laid
    // out over a longer one would otherwise leave the tail of that one behind,
    // and anything reading past the terminator would carry it along.
    if (this->valid)
      memset(buffer, 0, bufferSize);
  }

  /** Opens the object. Must be called before writing any field. */
  bool BeginObject()
  {
    needsSeparator = false;
    return Append('{');
  }

  /** Closes the object. */
  bool EndObject()
  {
    needsSeparator = false;
    return Append('}');
  }

  /**
   * Writes a string field, escaping whatever the value carries.
   *
   * @param key Name of the field.
   * @param value Text of the field. Null is written as an empty string.
   *
   * @returns True when the field fitted.
   */
  bool WriteString(const char *key, const char *value)
  {
    if (!WriteKey(key))
      return false;

    return AppendQuoted(value != nullptr ? value : "");
  }

  /**
   * Writes a number field, with the two decimals the API reads doubles at.
   *
   * The digits are laid out by hand rather than with the "%f" of the standard
   * library: this firmware links against the reduced newlib, where that
   * conversion is left out, and asking for it would write nothing at all.
   *
   * @param key Name of the field.
   * @param value Value of the field. Rounded to two decimals.
   *
   * @returns True when the field fitted and the value could be written.
   */
  bool WriteNumber(const char *key, double value)
  {
    if (!WriteKey(key))
      return false;

    bool negative = value < 0.0;
    double magnitude = negative ? -value : value;

    // Anything outside this range, a NaN included, cannot be laid out as a
    // plain decimal, and refusing it is better than writing a wrong number.
    if (!(magnitude < (double)MaximumMagnitude))
      return Invalidate();

    uint32_t scaled = (uint32_t)(magnitude * (double)DecimalScale + 0.5);
    char text[24];

    snprintf(text, sizeof(text), "%s%u.%02u",
             negative ? "-" : "",
             (unsigned int)(scaled / DecimalScale),
             (unsigned int)(scaled % DecimalScale));

    return Append(text);
  }

  /** True while everything asked for fitted in the buffer. */
  bool IsValid() const { return valid; }

  /** Length of the object written so far, not counting the null terminator. */
  uint32_t GetLength() const { return position; }

private:
  /** Largest value that still fits in the scaled integer the digits come from. */
  static const uint32_t MaximumMagnitude = 1000000;

  /** Scale the decimals are taken at: two of them. */
  static const uint32_t DecimalScale = 100;

  char *buffer;
  uint32_t capacity;
  uint32_t position;
  bool valid;
  bool needsSeparator;

  /** Writes the name of a field, with the comma that separates it from the previous one. */
  bool WriteKey(const char *key)
  {
    if (key == nullptr)
      return Invalidate();

    if (needsSeparator && !Append(','))
      return false;

    needsSeparator = true;

    return AppendQuoted(key) && Append(':');
  }

  bool Append(char character)
  {
    if (!valid)
      return false;

    // One byte is always kept for the null terminator.
    if (position + 1 >= capacity)
      return Invalidate();

    buffer[position++] = character;
    buffer[position] = 0;

    return true;
  }

  bool Append(const char *text)
  {
    for (uint32_t index = 0; text[index] != 0; index++)
    {
      if (!Append(text[index]))
        return false;
    }

    return true;
  }

  /** Writes a quoted string, escaping what JSON does not allow raw. */
  bool AppendQuoted(const char *text)
  {
    if (!Append('"'))
      return false;

    for (uint32_t index = 0; text[index] != 0; index++)
    {
      if (!AppendEscaped(text[index]))
        return false;
    }

    return Append('"');
  }

  bool AppendEscaped(char character)
  {
    switch (character)
    {
    case '"':
      return Append("\\\"");

    case '\\':
      return Append("\\\\");

    case '\b':
      return Append("\\b");

    case '\f':
      return Append("\\f");

    case '\n':
      return Append("\\n");

    case '\r':
      return Append("\\r");

    case '\t':
      return Append("\\t");

    default:
      break;
    }

    // Every other control character has to travel as an escape sequence, or
    // the object would not be readable JSON any more.
    if ((unsigned char)character < 0x20)
    {
      char escape[8];
      snprintf(escape, sizeof(escape), "\\u%04x", (unsigned int)(unsigned char)character);

      return Append(escape);
    }

    return Append(character);
  }

  /** Marks the object as unusable, and keeps it that way. */
  bool Invalidate()
  {
    valid = false;
    return false;
  }
};

#endif /* SERVICES_JSON_JSONWRITER_H_ */
