#include "gtest/gtest.h"
#include "PumpStateMachine.hpp"
#include "VolumeTracker.hpp"
#include "AlarmManager.hpp"
#include "LEDNotifier.hpp"
#include "BuzzerNotifier.hpp"
#include "hw_stubs.hpp"

class PumpTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        reset_all_stubs();

        tracker = new VolumeTracker(5000, 25);
        alarm   = new AlarmManager();
        led     = new LEDNotifier();
        buzzer  = new BuzzerNotifier();

        alarm->addObserver(led);
        alarm->addObserver(buzzer);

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

    // Send SET_RATE command
    void sendSetRate(int32_t vol, int32_t speed)
    {
        ParsedCommand cmd;
        cmd.type   = CommandType::SET_RATE;
        cmd.volume = vol;
        cmd.speed  = speed;
        pump->handleCommand(cmd);
    }

    // Send simple command
    void sendCommand(CommandType type)
    {
        ParsedCommand cmd;
        cmd.type = type;
        pump->handleCommand(cmd);
    }

    // --------------------------------------------------
    // Helper: do full priming sequence
    // Sets rate, sends PRIMING, simulates all priming
    // steps so m_primingStarted becomes true,
    // then pump is in IDLE ready for START
    // --------------------------------------------------
    void doFullPriming(int32_t vol = 5000, int32_t speed = 25)
    {
        sendSetRate(vol, speed);
        sendCommand(CommandType::PRIMING);

        // Simulate all priming steps
        int primingSteps = PumpStateMachine::PRIMING_VOLUME_UL *
                           VolumeTracker::STEPS_PER_UL;

        for (int i = 0; i < primingSteps; i++)
        {
            pump->stepperTick();
        }
        // After primingSteps ticks pump is back in IDLE
        // with m_primingStarted = true
        // Clear the done flag manually since main() is not here
        pump->clearPrimingDone();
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
// TEST GROUP 2: SET_RATE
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
    sendCommand(CommandType::START);
    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Start_AfterSetRate_GoesToINFUSING)
{
    // Must do full priming before START is accepted
    doFullPriming();
    sendCommand(CommandType::START);
    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}


// ══════════════════════════════════════════════════
// TEST GROUP 4: PAUSE command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Pause_WhileInfusing_GoesPAUSED)
{
    doFullPriming();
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
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);
    sendCommand(CommandType::START);
    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}

TEST_F(PumpTest, Pause_FreezesVolumeTracker)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);
    EXPECT_TRUE(tracker->isFrozen());
}


// ══════════════════════════════════════════════════
// TEST GROUP 5: STOP command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Stop_FromInfusing_GoesIDLE)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::STOP);
    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, Stop_FromPaused_GoesIDLE)
{
    doFullPriming();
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
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_EQ(pump->getCurrentState(), PumpState::OCCLUSION_ALARM);
}

TEST_F(PumpTest, Blockage_TurnsLedOn)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_TRUE(led->isLedOn());
}

TEST_F(PumpTest, Blockage_TurnsBuzzerOn)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_TRUE(buzzer->isBuzzerOn());
}

TEST_F(PumpTest, Blockage_FreezesVolumeTracker)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_TRUE(tracker->isFrozen());
}

TEST_F(PumpTest, Blockage_WhileIDLE_Ignored)
{
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 7: RESOLVED command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, Resolved_FromAlarm_GoesINFUSING)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);
    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}

TEST_F(PumpTest, Resolved_TurnsLedOff)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);
    EXPECT_FALSE(led->isLedOn());
}

TEST_F(PumpTest, Resolved_TurnsBuzzerOff)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    sendCommand(CommandType::RESOLVED);
    EXPECT_FALSE(buzzer->isBuzzerOn());
}

TEST_F(PumpTest, Resolved_ResumesVolumeTracker)
{
    doFullPriming();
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

    doFullPriming(10, 25);
    sendCommand(CommandType::START);

    // Tick exactly enough infusion steps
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

    doFullPriming(10, 25);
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
    doFullPriming();
    sendCommand(CommandType::START);
    EXPECT_STREQ(pump->getStateName(), "INFUSING");
}

TEST_F(PumpTest, StateName_OCCLUSION_ALARM)
{
    doFullPriming();
    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);
    EXPECT_STREQ(pump->getStateName(), "OCCLUSION_ALARM");
}

// ══════════════════════════════════════════════════
// TEST GROUP 10: Missing START branches
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StartAfterSetRateBeforePrimingIgnored)
{
    sendSetRate(5000, 25);

    sendCommand(CommandType::START);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, StartWhileCompleteIgnored)
{
    tracker->reset(10, 25);

    doFullPriming(10, 25);

    sendCommand(CommandType::START);

    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;

    for (int i = 0; i < totalSteps; i++)
    {
        pump->stepperTick();
    }

    EXPECT_EQ(pump->getCurrentState(), PumpState::COMPLETE);

    sendCommand(CommandType::START);

    EXPECT_EQ(pump->getCurrentState(), PumpState::COMPLETE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 11: Missing PRIMING branches
// ══════════════════════════════════════════════════

TEST_F(PumpTest, PrimingWithoutSetRateIgnored)
{
    sendCommand(CommandType::PRIMING);

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, PrimingWhileInfusingIgnored)
{
    doFullPriming();

    sendCommand(CommandType::START);

    sendCommand(CommandType::PRIMING);

    EXPECT_EQ(pump->getCurrentState(), PumpState::INFUSING);
}


// ══════════════════════════════════════════════════
// TEST GROUP 12: Missing PAUSE branches
// ══════════════════════════════════════════════════

TEST_F(PumpTest, PauseWhilePausedIgnored)
{
    doFullPriming();

    sendCommand(CommandType::START);

    sendCommand(CommandType::PAUSE);

    sendCommand(CommandType::PAUSE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::PAUSED);
}


// ══════════════════════════════════════════════════
// TEST GROUP 13: Missing BLOCKAGE branches
// ══════════════════════════════════════════════════

TEST_F(PumpTest, BlockageWhilePausedIgnored)
{
    doFullPriming();

    sendCommand(CommandType::START);

    sendCommand(CommandType::PAUSE);

    sendCommand(CommandType::BLOCKAGE);

    EXPECT_EQ(pump->getCurrentState(), PumpState::PAUSED);
}


// ══════════════════════════════════════════════════
// TEST GROUP 14: Missing RESOLVED branches
// ══════════════════════════════════════════════════

TEST_F(PumpTest, ResolvedWhilePausedIgnored)
{
    doFullPriming();

    sendCommand(CommandType::START);

    sendCommand(CommandType::PAUSE);

    sendCommand(CommandType::RESOLVED);

    EXPECT_EQ(pump->getCurrentState(), PumpState::PAUSED);
}

// ══════════════════════════════════════════════════
// TEST GROUP 15: stepperTick()
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StepperTickWhileIdleDoesNothing)
{
    pump->stepperTick();

    EXPECT_EQ(pump->getCurrentState(), PumpState::IDLE);
}

TEST_F(PumpTest, StepperTickWhilePausedDoesNothing)
{
    doFullPriming();

    sendCommand(CommandType::START);
    sendCommand(CommandType::PAUSE);

    pump->stepperTick();

    EXPECT_EQ(pump->getCurrentState(), PumpState::PAUSED);
}

TEST_F(PumpTest, StepperTickWhileAlarmDoesNothing)
{
    doFullPriming();

    sendCommand(CommandType::START);
    sendCommand(CommandType::BLOCKAGE);

    pump->stepperTick();

    EXPECT_EQ(pump->getCurrentState(),
              PumpState::OCCLUSION_ALARM);
}

TEST_F(PumpTest, StepperTickWhileCompleteDoesNothing)
{
    tracker->reset(10,25);

    doFullPriming(10,25);

    sendCommand(CommandType::START);

    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;

    for(int i=0;i<totalSteps;i++)
    {
        pump->stepperTick();
    }

    EXPECT_EQ(pump->getCurrentState(),
              PumpState::COMPLETE);

    pump->stepperTick();

    EXPECT_EQ(pump->getCurrentState(),
              PumpState::COMPLETE);
}

TEST_F(PumpTest, StepperTickInfusingNotComplete)
{
    doFullPriming();

    sendCommand(CommandType::START);

    pump->stepperTick();

    EXPECT_EQ(pump->getCurrentState(),
              PumpState::INFUSING);
}


// ══════════════════════════════════════════════════
// TEST GROUP 16: Priming flag
// ══════════════════════════════════════════════════

TEST_F(PumpTest, PrimingDoneFlagSetAfterPriming)
{
    sendSetRate(5000,25);

    sendCommand(CommandType::PRIMING);

    int steps =
        PumpStateMachine::PRIMING_VOLUME_UL *
        VolumeTracker::STEPS_PER_UL;

    for(int i=0;i<steps;i++)
    {
        pump->stepperTick();
    }

    EXPECT_TRUE(pump->isPrimingDone());
}

TEST_F(PumpTest, ClearPrimingDoneFlag)
{
    sendSetRate(5000,25);

    sendCommand(CommandType::PRIMING);

    int steps =
        PumpStateMachine::PRIMING_VOLUME_UL *
        VolumeTracker::STEPS_PER_UL;

    for(int i=0;i<steps;i++)
    {
        pump->stepperTick();
    }

    EXPECT_TRUE(pump->isPrimingDone());

    pump->clearPrimingDone();

    EXPECT_FALSE(pump->isPrimingDone());
}


// ══════════════════════════════════════════════════
// TEST GROUP 17: STOP reset
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StopClearsTargetVolume)
{
    sendSetRate(5000,25);

    sendCommand(CommandType::STOP);

    EXPECT_EQ(pump->getTargetVolume(),0);
}

TEST_F(PumpTest, StopClearsTargetSpeed)
{
    sendSetRate(5000,25);

    sendCommand(CommandType::STOP);

    EXPECT_EQ(pump->getTargetSpeed(),0);
}


// ══════════════════════════════════════════════════
// TEST GROUP 18: Invalid command
// ══════════════════════════════════════════════════

TEST_F(PumpTest, InvalidCommandIgnored)
{
    ParsedCommand cmd;

    cmd.type = static_cast<CommandType>(255);

    pump->handleCommand(cmd);

    EXPECT_EQ(pump->getCurrentState(),
              PumpState::IDLE);
}


// ══════════════════════════════════════════════════
// TEST GROUP 19: State names
// ══════════════════════════════════════════════════

TEST_F(PumpTest, StateNamePriming)
{
    sendSetRate(5000,25);

    sendCommand(CommandType::PRIMING);

    EXPECT_STREQ(pump->getStateName(),
                 "PRIMING");
}

TEST_F(PumpTest, StateNamePaused)
{
    doFullPriming();

    sendCommand(CommandType::START);

    sendCommand(CommandType::PAUSE);

    EXPECT_STREQ(pump->getStateName(),
                 "PAUSED");
}

TEST_F(PumpTest, StateNameComplete)
{
    tracker->reset(10,25);

    doFullPriming(10,25);

    sendCommand(CommandType::START);

    int totalSteps =
        10 * VolumeTracker::STEPS_PER_UL;

    for(int i=0;i<totalSteps;i++)
    {
        pump->stepperTick();
    }

    EXPECT_STREQ(pump->getStateName(),
                 "COMPLETE");
}
TEST_F(PumpTest, UnknownStateReturnsUnknownName)
{
    pump->setStateForTest(static_cast<PumpState>(255));

    EXPECT_STREQ(pump->getStateName(), "UNKNOWN");
}


TEST_F(PumpTest, TransitionDefaultBranch)
{
    pump->transitionToForTest(static_cast<PumpState>(255));

    EXPECT_EQ(pump->getCurrentState(),
              static_cast<PumpState>(255));
}

TEST_F(PumpTest, UnknownStateName)
{
    pump->setStateForTest(static_cast<PumpState>(255));

    EXPECT_STREQ(pump->getStateName(), "UNKNOWN");
}

TEST_F(PumpTest, ResolvedRejectedWhenPressureStillHigh)
{
    doFullPriming();
    sendCommand(CommandType::START);
    ASSERT_EQ(pump->getCurrentState(), PumpState::INFUSING);

    sendCommand(CommandType::BLOCKAGE);
    ASSERT_EQ(pump->getCurrentState(), PumpState::OCCLUSION_ALARM);

    // Pressure above PRESSURE_CLEAR_THRESHOLD (100) — canClear() must return false
    pump->updateCurrentPressure(500);

    sendCommand(CommandType::RESOLVED);

    // Should stay latched — RESOLVED must be rejected
    EXPECT_EQ(pump->getCurrentState(), PumpState::OCCLUSION_ALARM);
}