#include "gtest/gtest.h"
#include "CommandParser.hpp"

static ParsedCommand feedString(CommandParser& parser,
                                const char* input)
{
    for (int i = 0; input[i] != '\0'; i++)
    {
        parser.feed(input[i]);
    }

    parser.feed('\n');

    ParsedCommand cmd = parser.parse();
    parser.reset();

    return cmd;
}

//=========================================================
// VALID COMMANDS
//=========================================================

TEST(CommandParserTest, ParsesSTART)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"START");

    EXPECT_EQ(cmd.type,CommandType::START);
}

TEST(CommandParserTest, ParsesSTOP)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"STOP");

    EXPECT_EQ(cmd.type,CommandType::STOP);
}

TEST(CommandParserTest, ParsesPAUSE)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"PAUSE");

    EXPECT_EQ(cmd.type,CommandType::PAUSE);
}

TEST(CommandParserTest, ParsesPRIMING)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"PRIMING");

    EXPECT_EQ(cmd.type,CommandType::PRIMING);
}

TEST(CommandParserTest, ParsesBLOCKAGE)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"blockage");

    EXPECT_EQ(cmd.type,CommandType::BLOCKAGE);
}

TEST(CommandParserTest, ParsesRESOLVED)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"resolved");

    EXPECT_EQ(cmd.type,CommandType::RESOLVED);
}

//=========================================================
// SET_RATE
//=========================================================

TEST(CommandParserTest, ParsesSetRate)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"SET_RATE 5000 25");

    EXPECT_EQ(cmd.type,CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume,5000);
    EXPECT_EQ(cmd.speed,25);
}

TEST(CommandParserTest, ParsesSmallValues)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"SET_RATE 1 1");

    EXPECT_EQ(cmd.type,CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume,1);
    EXPECT_EQ(cmd.speed,1);
}

TEST(CommandParserTest, ParsesLargeValues)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"SET_RATE 99999 999");

    EXPECT_EQ(cmd.type,CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume,99999);
    EXPECT_EQ(cmd.speed,999);
}

TEST(CommandParserTest, ParsesMultipleSpaces)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 5000     25");

    EXPECT_EQ(cmd.type,CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume,5000);
    EXPECT_EQ(cmd.speed,25);
}

//=========================================================
// INVALID COMMANDS
//=========================================================

TEST(CommandParserTest, UnknownCommand)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"HELLO");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, EmptyCommand)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, LowercaseStart)
{
    CommandParser parser;

    ParsedCommand cmd = feedString(parser,"start");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, MissingSpeed)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 5000");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, MissingVolume)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, ZeroVolume)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 0 25");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, ZeroSpeed)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 100 0");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, NegativeVolume)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE -10 20");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, NegativeSpeed)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 100 -20");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

//=========================================================
// feed() tests
//=========================================================

TEST(CommandParserTest, FeedOnlyNewlineReturnsFalse)
{
    CommandParser parser;

    EXPECT_FALSE(parser.feed('\n'));
}

TEST(CommandParserTest, FeedOnlyCarriageReturnReturnsFalse)
{
    CommandParser parser;

    EXPECT_FALSE(parser.feed('\r'));
}

TEST(CommandParserTest, FeedReturnsFalseUntilNewline)
{
    CommandParser parser;

    EXPECT_FALSE(parser.feed('S'));
    EXPECT_FALSE(parser.feed('T'));
    EXPECT_FALSE(parser.feed('A'));
    EXPECT_FALSE(parser.feed('R'));
    EXPECT_FALSE(parser.feed('T'));

    EXPECT_TRUE(parser.feed('\n'));
}

TEST(CommandParserTest, FeedReturnsTrueOnCarriageReturn)
{
    CommandParser parser;

    parser.feed('S');
    parser.feed('T');
    parser.feed('O');
    parser.feed('P');

    EXPECT_TRUE(parser.feed('\r'));
}

//=========================================================
// Buffer overflow
//=========================================================

TEST(CommandParserTest, BufferOverflowResetsParser)
{
    CommandParser parser;

    for(int i=0;i<70;i++)
    {
        EXPECT_FALSE(parser.feed('A'));
    }

    ParsedCommand cmd = parser.parse();

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

//=========================================================
// reset()
//=========================================================

TEST(CommandParserTest, ResetClearsBuffer)
{
    CommandParser parser;

    feedString(parser,"START");

    parser.reset();

    ParsedCommand cmd = parser.parse();

    EXPECT_EQ(cmd.type, CommandType::UNKNOWN);
}

//=========================================================
// Multiple commands
//=========================================================

TEST(CommandParserTest, MultipleCommandsSequence)
{
    CommandParser parser;

    ParsedCommand cmd;

    cmd = feedString(parser,"SET_RATE 5000 25");
    EXPECT_EQ(cmd.type,CommandType::SET_RATE);

    cmd = feedString(parser,"START");
    EXPECT_EQ(cmd.type,CommandType::START);

    cmd = feedString(parser,"PAUSE");
    EXPECT_EQ(cmd.type,CommandType::PAUSE);

    cmd = feedString(parser,"STOP");
    EXPECT_EQ(cmd.type,CommandType::STOP);

    cmd = feedString(parser,"blockage");
    EXPECT_EQ(cmd.type,CommandType::BLOCKAGE);

    cmd = feedString(parser,"resolved");
    EXPECT_EQ(cmd.type,CommandType::RESOLVED);
}

//=========================================================
// Invalid SET_RATE formats
//=========================================================

TEST(CommandParserTest, SetRateTextVolume)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE abc 25");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRateTextSpeed)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 100 abc");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRateOnlyKeyword)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE ");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, SetRateExtraCharacters)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATE 100 20XYZ");

    EXPECT_EQ(cmd.type,CommandType::SET_RATE);
    EXPECT_EQ(cmd.volume,100);
    EXPECT_EQ(cmd.speed,20);
}

TEST(CommandParserTest, UnknownStartsWithSetRate)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"SET_RATEX 100 20");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, CommandWithLeadingSpaces)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"   START");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, CommandWithTrailingSpaces)
{
    CommandParser parser;

    ParsedCommand cmd =
        feedString(parser,"START   ");

    EXPECT_EQ(cmd.type,CommandType::UNKNOWN);
}

TEST(CommandParserTest, FeedCharacterByCharacter)
{
    CommandParser parser;

    EXPECT_FALSE(parser.feed('S'));
    EXPECT_FALSE(parser.feed('T'));
    EXPECT_FALSE(parser.feed('A'));
    EXPECT_FALSE(parser.feed('R'));
    EXPECT_FALSE(parser.feed('T'));

    EXPECT_TRUE(parser.feed('\n'));

    ParsedCommand cmd = parser.parse();

    EXPECT_EQ(cmd.type,CommandType::START);
}