#pragma once

#include <cstdint>  // for int32_t, uint8_t

// --------------------------------------------------
// All the commands our pump understands
// --------------------------------------------------
enum class CommandType : uint8_t
{
    SET_RATE,  // example: "SET_RATE 5000 25"
    PRIMING, 
    START,      // example: "START"
    PAUSE,      // example: "PAUSE"
    STOP,       // example: "STOP"
    BLOCKAGE,   // example: "blockage"
    RESOLVED,   // example: "resolved"
    UNKNOWN     // anything else — will be ignored
};

// --------------------------------------------------
// After parsing, we fill this struct and return it
// --------------------------------------------------
struct ParsedCommand
{
    CommandType type   = CommandType::UNKNOWN;
    int32_t     volume = 0;   // only used by SET_RATE (in µL)
    int32_t     speed  = 0;   // only used by SET_RATE (in mL/min)
};

// --------------------------------------------------
// CommandParser class
// --------------------------------------------------
class CommandParser
{
public:
    CommandParser();

    // Feed one UART byte at a time
    // Returns true when a full line is received
    bool feed(char byte);

    // Call parse() only after feed() returns true
    ParsedCommand parse();

    // Clear buffer after every parse()
    void reset();

private:
    static const int BUFFER_SIZE = 64;
    char    m_buffer[BUFFER_SIZE];  // stores incoming characters
    int     m_length;               // how many chars stored so far

    // Helper functions used inside parse()
    bool    equals(const char* text);
    bool    startsWith(const char* prefix);
    int32_t readNumber(int startPos);
    void    removeCarriageReturn();
};
