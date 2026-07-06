// --------------------------------------------------
// test_CommandParser.cpp
//
// Tests every command the parser can receive.
// Both valid and invalid inputs are tested.
// --------------------------------------------------

#include "gtest/gtest.h"
#include "CommandParser.hpp"

// --------------------------------------------------
// Helper function
// Feeds an entire string into the parser at once
// and returns the parsed command.
// Saves writing the loop in every test.
// --------------------------------------------------
static ParsedCommand feedString(CommandParser& parser,
                                const char* input)
{
    // Feed each character one by one
    for (int i = 0; input[i] != '\0'; i++)
    {
        parser.feed(input[i]);
    }

    // Feed newline to complete the line
    parser.feed('\n');

    // Parse and return result
    ParsedCommand cmd = parser.parse();
    parser.reset();
    return cmd;
}


// ══════════════════════════════════════════════════
// TEST GROUP 1: Simple single-word commands
// ══════════════════════════════════════════════════

TEST(CommandParserTest, ParsesSTART)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "START");

    EXPECT_EQ(cmd.type, CommandType::START);
}

TEST(CommandParserTest, ParsesPAUSE)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "PAUSE");

    EXPECT_EQ(cmd.type, CommandType::PAUSE);
}

TEST(CommandParserTest, ParsesSTOP)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "STOP");

    EXPECT_EQ(cmd.type, CommandType::STOP);
}

TEST(CommandParserTest, ParsesBlockage)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "blockage");

    EXPECT_EQ(cmd.type, CommandType::BLOCKAGE);
}

TEST(CommandParserTest, ParsesResolved)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "resolved");

    EXPECT_EQ(cmd.type, CommandType::RESOLVED);
}


// ══════════════════════════════════════════════════
// TEST GROUP 2: SET_RATE command
// ══════════════════════════════════════════════════

TEST(CommandParserTest, ParsesSetRate_CorrectVolume)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE 5000 25");

    EXPECT_EQ(cmd.type,   CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume, 5000);
}

TEST(CommandParserTest, ParsesSetRate_CorrectSpeed)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE 5000 25");

    EXPECT_EQ(cmd.type,  CommandType::SET_RATE);
    EXPECT_EQ(cmd.speed, 25);
}

TEST(CommandParserTest, ParsesSetRate_SmallVolume)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE 100 10");

    EXPECT_EQ(cmd.type,   CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume, 100);
    EXPECT_EQ(cmd.speed,  10);
}

TEST(CommandParserTest, ParsesSetRate_LargeVolume)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE 99999 50");

    EXPECT_EQ(cmd.type,   CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume, 99999);
    EXPECT_EQ(cmd.speed,  50);
}


// ══════════════════════════════════════════════════
// TEST GROUP 3: Invalid / malformed input
// ══════════════════════════════════════════════════

TEST(CommandParserTest, UnknownCommand_ReturnsUnknown)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "HELLO");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, EmptyInput_ReturnsUnknown)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRate_MissingSpeed_ReturnsUnknown)
{
    CommandParser parser;
    // Missing the speed number
    ParsedCommand cmd = feedString(parser, "SET_RATE 5000");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRate_ZeroVolume_ReturnsUnknown)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE 0 25");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRate_TextInsteadOfNumber_ReturnsUnknown)
{
    CommandParser parser;
    ParsedCommand cmd = feedString(parser, "SET_RATE abc 25");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, LowercaseStart_ReturnsUnknown)
{
    CommandParser parser;
    // Commands are case sensitive
    ParsedCommand cmd = feedString(parser, "start");

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

TEST(CommandParserTest, WithCarriageReturn_ParsesCorrectly)
{
    CommandParser parser;
    // Windows sends \r\n — parser should strip \r
    ParsedCommand cmd = feedString(parser, "START\r");

    EXPECT_EQ(cmd.type, CommandType::START);
}


// ══════════════════════════════════════════════════
// TEST GROUP 4: Multiple commands in sequence
// ══════════════════════════════════════════════════

TEST(CommandParserTest, MultipleCommandsInSequence)
{
    CommandParser parser;

    // First command
    ParsedCommand cmd1 = feedString(parser, "SET_RATE 3000 20");
    EXPECT_EQ(cmd1.type,   CommandType::SET_RATE);
    EXPECT_EQ(cmd1.volume, 3000);
    EXPECT_EQ(cmd1.speed,  20);

    // Second command
    ParsedCommand cmd2 = feedString(parser, "START");
    EXPECT_EQ(cmd2.type, CommandType::START);

    // Third command
    ParsedCommand cmd3 = feedString(parser, "blockage");
    EXPECT_EQ(cmd3.type, CommandType::BLOCKAGE);

    // Fourth command
    ParsedCommand cmd4 = feedString(parser, "resolved");
    EXPECT_EQ(cmd4.type, CommandType::RESOLVED);
}
