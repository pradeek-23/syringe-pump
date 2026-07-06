// --------------------------------------------------
// test_PumpStateMachine.cpp
//
// Tests all valid and invalid state transitions.
// Uses VolumeTracker and AlarmManager as real objects
// (no fakes needed — they are already tested above).
// --------------------------------------------------

#include "gtest/gtest.h"
#include "PumpStateMachine.hpp"
#include "VolumeTracker.hpp"
#include "AlarmManager.hpp"
#include "LEDNotifier.hpp"
#include "BuzzerNotifier.hpp"
#include "hw_stubs.hpp"

// --------------------------------------------------
// Test fixture
// Shared setup for all PumpStateMachine tests.
// Creates objects fresh before every test.
// --------------------------------------------------
class PumpTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        reset_all_stubs();

        // Create tracker and alarm manager
        tracker = new VolumeTracker(5000, 25);
        alarm   = new AlarmManager();
        led     = new LEDNotifier();
        buzzer  = new BuzzerNotifier();

        alarm->addObserver(led);
        alarm->addObserver(buzzer);

        // Create state machine
        pump = new PumpStateMachine(*tracker, *alarm);
    }

    void TearDown() override
    {
        delete pump;
        delete buzzer;
        delete led;
        delete alarm;
        delete tracker;
    }

    // Helper: send SET_RATE command
    void sendSetRate(int32_t vol, int32_t speed)
    {
        ParsedCommand cmd;
        cmd.type   = CommandType::SET_RATE;
        cmd.volume = vol;
        cmd.speed  = speed;
        pump->handleCommand(cmd);
    }

    // Helper: send simple command
    void sendCommand(CommandType type)
    {
        ParsedCommand cmd;
        cmd.type = type;
        pump->handleCommand(cmd);
    }

    VolumeTracker*    tracker;
    AlarmManager*     alarm;
    LEDNotifier*      led;
    BuzzerNotifier*   buzzer;
    PumpStateMachine* pump;
};


// ══════════════════════════════════════════════════
// TEST GROUP 1: Boot state
// ══════════════════════════════════════════════════

TEST_F(PumpTest, BootsIntoIDLE)
{
    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, RateNotSet_AtBoot)
{
    EXPECT_FALSE(pump->isRateSet());
}


// ══════════════════════════════════════════════════
// TEST GROUP 2: SET_RATE command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, SetRate_StoresVolume)
{
    sendSetRate(5000, 25);

    EXPECT_EQ(pump->getTargetVolume(), 5000);
}

TEST_F(PumpTest, SetRate_StoresSpeed)
{
    sendSetRate(5000, 25);

    EXPECT_EQ(pump->getTargetSpeed(), 25);
}

TEST_F(PumpTest, SetRate_SetsRateFlag)
{
    sendSetRate(5000, 25);

    EXPECT_TRUE(pump->isRateSet());
}

TEST_F(PumpTest, SetRate_StaysInIDLE)
{
    sendSetRate(5000, 25);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 3: START command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Start_WithoutSetRate_StaysIDLE)
{
    // START without SET_RATE must be ignored
    sendCommand(CommandType::START);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Start_AfterSetRate_GoesToINFUSING)
{
    // SET_RATE then START → PRIMING → INFUSING
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);

    // PRIMING auto-transitions to INFUSING
    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}


// ══════════════════════════════════════════════════
// TEST GROUP 4: PAUSE command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Pause_WhileInfusing_GoesPAUSED)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::PAUSED);
}

TEST_F(PumpTest, Pause_WhileIDLE_Ignored)
{
    sendCommand(CommandType::PAUSE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Start_WhilePaused_ResumesINFUSING)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);
    sendCommand(CommandType::START);   // resume

    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}

TEST_F(PumpTest, Pause_FreezesVolumeTracker)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);

    EXPECT_TRUE(tracker->isFrozen());
}


// ══════════════════════════════════════════════════
// TEST GROUP 5: STOP command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Stop_FromInfusing_GoesIDLE)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::STOP);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Stop_FromPaused_GoesIDLE)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);
    sendCommand(CommandType::STOP);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Stop_ClearsRateFlag)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::STOP);

    EXPECT_FALSE(pump->isRateSet());
}


// ══════════════════════════════════════════════════
// TEST GROUP 6: BLOCKAGE command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Blockage_WhileInfusing_GoesAlarm)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::OCCLUSION_ALARM);
}

TEST_F(PumpTest, Blockage_TurnsLedOn)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_TRUE(led->isLedOn());
}

TEST_F(PumpTest, Blockage_TurnsBuzzerOn)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_TRUE(buzzer->isBuzzerOn());
}

TEST_F(PumpTest, Blockage_FreezesVolumeTracker)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_TRUE(tracker->isFrozen());
}

TEST_F(PumpTest, Blockage_WhileIDLE_Ignored)
{
    // blockage only valid during INFUSING
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 7: RESOLVED command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Resolved_FromAlarm_GoesINFUSING)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);

    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}

TEST_F(PumpTest, Resolved_TurnsLedOff)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);

    EXPECT_FALSE(led->isLedOn());
}

TEST_F(PumpTest, Resolved_TurnsBuzzerOff)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);

    EXPECT_FALSE(buzzer->isBuzzerOn());
}

TEST_F(PumpTest, Resolved_ResumesVolumeTracker)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);

    EXPECT_FALSE(tracker->isFrozen());
}

TEST_F(PumpTest, Resolved_WhileIDLE_Ignored)
{
    sendCommand(CommandType::RESOLVED);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 8: COMPLETE state
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StepperTick_ReachesComplete)
{
    // Use small target so test runs fast
    tracker->reset(10, 25);
    sendSetRate(10, 25);
    sendCommand(CommandType::START);

    // Tick exactly enough steps to finish
    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;

    for (int i = 0; i < totalSteps; i++)
    {
        pump->stepperTick();
    }

    EXPECT_EQ(pump->getCurrentState(), PumpState::COMPLETE);
}

TEST_F(PumpTest, Stop_FromComplete_GoesIDLE)
{
    tracker->reset(10, 25);
    sendSetRate(10, 25);
    sendCommand(CommandType::START);

    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;
    for (int i = 0; i < totalSteps; i++)
    {
        pump->stepperTick();
    }

    sendCommand(CommandType::STOP);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 9: State name helper
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StateName_IDLE)
{
    EXPECT_STREQ(pump->getStateName(), "IDLE");
}

TEST_F(PumpTest, StateName_INFUSING)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);

    EXPECT_STREQ(pump->getStateName(), "INFUSING");
}

TEST_F(PumpTest, StateName_OCCLUSION_ALARM)
{
    sendSetRate(5000, 25);
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    EXPECT_STREQ(pump->getStateName(), "OCCLUSION_ALARM");
}
