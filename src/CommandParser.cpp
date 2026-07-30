#include "CommandParser.hpp"
#include <string.h>   // strcmp, strncmp, strlen
#include <ctype.h>    // isdigit, isspace

// --------------------------------------------------
// Constructor
// Set buffer to empty when object is created
// --------------------------------------------------
CommandParser::CommandParser()
{
    m_length = 0;

    // fill buffer with zeros
    for (int i = 0; i < BUFFER_SIZE; i++)
    {
        m_buffer[i] = '\0';
    }
}

// --------------------------------------------------
// feed()
//
// Call this for every byte arriving from UART.
// Stores the byte in our buffer.
// When '\n' (Enter key) arrives → line is complete.
// Returns true  → line ready, go call parse()
// Returns false → still waiting for more bytes
//
// Example:
//   feed('S') → false
//   feed('T') → false
//   feed('O') → false
//   feed('P') → false
//   feed('\n')→ TRUE  → now call parse()
// --------------------------------------------------
bool CommandParser::feed(char byte)
{
    // Ignore an empty CR/LF
    if ((byte == '\r' || byte == '\n') && m_length == 0)
    {
        return false;
    }

    // End of command
    if (byte == '\r' || byte == '\n')
    {
        m_buffer[m_length] = '\0';
        return true;
    }

    // Prevent overflow
    if (m_length >= BUFFER_SIZE - 1)
    {
        reset();
        return false;
    }

    // Store character
    m_buffer[m_length++] = byte;

    return false;
}

// --------------------------------------------------
// parse()
//
// Reads what is in the buffer and returns a command.
// Never crashes — unknown input returns UNKNOWN.
//
// The buffer at this point looks like:
//   "START"            → type = START
//   "PAUSE"            → type = PAUSE
//   "STOP"             → type = STOP
//   "blockage"         → type = BLOCKAGE
//   "resolved"         → type = RESOLVED
//   "SET_RATE 5000 25" → type = SET_RATE, vol=5000, spd=25
//   "xyz garbage"      → type = UNKNOWN
// --------------------------------------------------
ParsedCommand CommandParser::parse()
{
    ParsedCommand result;   // starts as UNKNOWN, vol=0, speed=0

    if (equals("START"))
    {
        result.type = CommandType::START;
        return result;
    }

    if (equals("PAUSE"))
    {
        result.type = CommandType::PAUSE;
        return result;
    }

    if (equals("STOP"))
    {
        result.type = CommandType::STOP;
        return result;
    }
    
    if (equals("PRIMING"))  
    { 
        result.type = CommandType::PRIMING;  
        return result; 
    }

    if (equals("blockage"))
    {
        result.type = CommandType::BLOCKAGE;
        return result;
    }

    if (equals("resolved"))
    {
        result.type = CommandType::RESOLVED;
        return result;
    }

    // --------------------------------------------------
    // SET_RATE 5000 25
    //
    // "SET_RATE " = 9 characters (positions 0 to 8)
    // volume starts at position 9
    // speed comes after volume and a space
    // --------------------------------------------------
    if (startsWith("SET_RATE "))
    {
        // read volume starting at position 9
        int32_t vol = readNumber(9);

        if (vol <= 0)
        {
            return result;   // bad input, return UNKNOWN
        }

        // find where speed starts
        // skip past the volume digits
        int pos = 9;
        while (pos < m_length && isdigit(m_buffer[pos])) pos++;

        // skip the space between volume and speed
        while (pos < m_length && isspace(m_buffer[pos])) pos++;

        // read speed
        int32_t spd = readNumber(pos);

        if (spd <= 0)
        {
            return result;   // missing speed, return UNKNOWN
        }

        result.type   = CommandType::SET_RATE;
        result.volume = vol;
        result.speed  = spd;
        return result;
    }

    // nothing matched — return UNKNOWN
    return result;
}

// --------------------------------------------------
// reset()
// Wipe the buffer clean for the next command
// --------------------------------------------------
void CommandParser::reset()
{
    m_length = 0;

    for (int i = 0; i < BUFFER_SIZE; i++)
    {
        m_buffer[i] = '\0';
    }
}

// --------------------------------------------------
// equals()
// Returns true if buffer exactly matches the text
//
// Example:
//   buffer = "START"
//   equals("START") → true
//   equals("start") → false  (case sensitive)
// --------------------------------------------------
bool CommandParser::equals(const char* text)
{
    return strcmp(m_buffer, text) == 0;
}

// --------------------------------------------------
// startsWith()
// Returns true if buffer begins with the prefix
//
// Example:
//   buffer = "SET_RATE 5000 25"
//   startsWith("SET_RATE ") → true
//   startsWith("START")     → false
// --------------------------------------------------
bool CommandParser::startsWith(const char* prefix)
{
    int len = strlen(prefix);
    return strncmp(m_buffer, prefix, len) == 0;
}

// --------------------------------------------------
// readNumber()
// Reads an integer from the buffer at startPos
//
// Example:
//   buffer   = "SET_RATE 5000 25"
//   startPos = 9
//   reads '5','0','0','0' → returns 5000
//
// How it works:
//   value starts at 0
//   for each digit character:
//     value = value * 10 + digit
//   '5'       → value = 0*10 + 5  = 5
//   '5','0'   → value = 5*10 + 0  = 50
//   '5','0','0' → value = 500
//   '5','0','0','0' → value = 5000
// --------------------------------------------------
int32_t CommandParser::readNumber(int startPos)
{
    if (startPos >= m_length)
    {
        return 0;
    }

    int32_t value    = 0;
    bool    hasDigit = false;

    for (int i = startPos; i < m_length; i++)
    {
        if (isdigit(m_buffer[i]))
        {
            value    = value * 10 + (m_buffer[i] - '0');
            hasDigit = true;
        }
        else
        {
            break;  // stop at space or end of string
        }
    }

    return hasDigit ? value : 0;
}

// --------------------------------------------------
// removeCarriageReturn()
// Removes '\r' from end of buffer
//
// Why?
// Windows sends "\r\n" when Enter is pressed.
// We detect '\n' in feed() but '\r' is left behind.
// This removes it so "START\r" becomes "START".
// --------------------------------------------------
// void CommandParser::removeCarriageReturn()
// {
//     if (m_length > 0 && m_buffer[m_length - 1] == '\r')
//     {
//         m_buffer[m_length - 1] = '\0';
//         m_length--;
//     }
// }
