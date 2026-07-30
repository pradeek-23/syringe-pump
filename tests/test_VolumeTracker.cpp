// --------------------------------------------------
// test_VolumeTracker.cpp
//
// Tests volume calculation, freeze/resume,
// completion detection, and steps per second.
// --------------------------------------------------

#include "gtest/gtest.h"
#include "VolumeTracker.hpp"


// ══════════════════════════════════════════════════
// TEST GROUP 1: Basic tick and volume calculation
// ══════════════════════════════════════════════════

TEST(VolumeTrackerTest, StartsAtZeroDelivered)
{
    VolumeTracker tracker(5000, 25);

    EXPECT_EQ(tracker.getDeliveredUL(), 0);
}

TEST(VolumeTrackerTest, StartsNotComplete)
{
    VolumeTracker tracker(5000, 25);

    EXPECT_FALSE(tracker.isComplete());
}

TEST(VolumeTrackerTest, StartsNotFrozen)
{
    VolumeTracker tracker(5000, 25);

    EXPECT_FALSE(tracker.isFrozen());
}

TEST(VolumeTrackerTest, TargetVolumeCorrect)
{
    VolumeTracker tracker(5000, 25);

    EXPECT_EQ(tracker.getTargetUL(), 5000);
}

TEST(VolumeTrackerTest, SpeedStoredCorrectly)
{
    VolumeTracker tracker(5000, 25);

    EXPECT_EQ(tracker.getSpeed(), 25);
}

TEST(VolumeTrackerTest, OneUL_AfterEnoughSteps)
{
    // STEPS_PER_UL = 18
    // Tick 18 times → should deliver 1 uL
    VolumeTracker tracker(5000, 25);

    for (int i = 0; i < VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    EXPECT_EQ(tracker.getDeliveredUL(), 1);
}

TEST(VolumeTrackerTest, RemainingDecreases_AfterTicks)
{
    VolumeTracker tracker(5000, 25);

    // Tick 18 steps = 1 uL delivered
    for (int i = 0; i < VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    // Remaining should be 5000 - 1 = 4999
    EXPECT_EQ(tracker.getRemainingUL(), 4999);
}


// ══════════════════════════════════════════════════
// TEST GROUP 2: Completion detection
// ══════════════════════════════════════════════════

TEST(VolumeTrackerTest, CompletesWhenTargetReached)
{
    // Small target so test runs fast
    VolumeTracker tracker(10, 25);

    // Total steps needed = 10 uL * 18 steps/uL = 180
    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;

    bool done = false;

    for (int i = 0; i < totalSteps; i++)
    {
        done = tracker.tick();
    }

    EXPECT_TRUE(done);
    EXPECT_TRUE(tracker.isComplete());
}

TEST(VolumeTrackerTest, NotComplete_BeforeTarget)
{
    VolumeTracker tracker(10, 25);

    // Tick one less than needed
    int totalSteps = (10 * VolumeTracker::STEPS_PER_UL) - 1;

    for (int i = 0; i < totalSteps; i++)
    {
        tracker.tick();
    }

    EXPECT_FALSE(tracker.isComplete());
}

TEST(VolumeTrackerTest, TickReturnsFalse_BeforeComplete)
{
    VolumeTracker tracker(10, 25);

    // First tick should not complete
    bool done = tracker.tick();

    EXPECT_FALSE(done);
}

TEST(VolumeTrackerTest, NoMoreTicks_AfterComplete)
{
    VolumeTracker tracker(10, 25);
    int totalSteps = 10 * VolumeTracker::STEPS_PER_UL;

    // Complete the delivery
    for (int i = 0; i < totalSteps; i++)
    {
        tracker.tick();
    }

    // Extra ticks after complete should return false
    bool extraTick = tracker.tick();

    EXPECT_FALSE(extraTick);
}


// ══════════════════════════════════════════════════
// TEST GROUP 3: Freeze and Resume (blockage)
// ══════════════════════════════════════════════════

TEST(VolumeTrackerTest, Freeze_StopsCount)
{
    VolumeTracker tracker(5000, 25);

    // Deliver 5 uL first
    for (int i = 0; i < 5 * VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    int deliveredBefore = tracker.getDeliveredUL();

    // Freeze — blockage
    tracker.freeze();
    EXPECT_TRUE(tracker.isFrozen());

    // Try ticking 18 more steps — should not count
    for (int i = 0; i < VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    // Delivered should not have changed
    EXPECT_EQ(tracker.getDeliveredUL(), deliveredBefore);
}

TEST(VolumeTrackerTest, Resume_ContinuesFromSamePoint)
{
    VolumeTracker tracker(5000, 25);

    // Deliver 5 uL
    for (int i = 0; i < 5 * VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    // Freeze and verify
    tracker.freeze();
    EXPECT_EQ(tracker.getDeliveredUL(), 5);

    // Resume
    tracker.resume();
    EXPECT_FALSE(tracker.isFrozen());

    // Deliver 1 more uL
    for (int i = 0; i < VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    // Should now be at 6 uL — not reset to 0
    EXPECT_EQ(tracker.getDeliveredUL(), 6);
}

TEST(VolumeTrackerTest, FreezeDoesNotResetVolume)
{
    VolumeTracker tracker(5000, 25);

    // Deliver 10 uL
    for (int i = 0; i < 10 * VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    tracker.freeze();

    // Volume must still be 10 after freeze
    EXPECT_EQ(tracker.getDeliveredUL(), 10);
}


// ══════════════════════════════════════════════════
// TEST GROUP 4: Reset
// ══════════════════════════════════════════════════

TEST(VolumeTrackerTest, Reset_ClearsDelivered)
{
    VolumeTracker tracker(5000, 25);

    // Deliver some volume
    for (int i = 0; i < 50; i++)
    {
        tracker.tick();
    }

    // Reset with new values
    tracker.reset(3000, 20);

    EXPECT_EQ(tracker.getDeliveredUL(), 0);
}

TEST(VolumeTrackerTest, Reset_UpdatesTarget)
{
    VolumeTracker tracker(5000, 25);
    tracker.reset(3000, 20);

    EXPECT_EQ(tracker.getTargetUL(), 3000);
}

TEST(VolumeTrackerTest, Reset_UpdatesSpeed)
{
    VolumeTracker tracker(5000, 25);
    tracker.reset(3000, 20);

    EXPECT_EQ(tracker.getSpeed(), 20);
}

TEST(VolumeTrackerTest, Reset_ClearsComplete)
{
    VolumeTracker tracker(10, 25);

    // Complete delivery
    for (int i = 0; i < 10 * VolumeTracker::STEPS_PER_UL; i++)
    {
        tracker.tick();
    }

    EXPECT_TRUE(tracker.isComplete());

    // Reset
    tracker.reset(5000, 25);

    EXPECT_FALSE(tracker.isComplete());
}


// ══════════════════════════════════════════════════
// TEST GROUP 5: Steps per second calculation
// ══════════════════════════════════════════════════

TEST(VolumeTrackerTest, StepsPerSecond_At25mLmin)
{
    // speed = 25 mL/min = 25000 uL/min
    // uL/sec = 25000 / 60 = 416
    // steps/sec = 416 * 18 = 7500
    VolumeTracker tracker(5000, 25);

    EXPECT_EQ(tracker.getStepsPerSecond(), 3750);
}

TEST(VolumeTrackerTest, StepsPerSecond_At10mLmin)
{
    // speed = 10 mL/min = 10000 uL/min
    // uL/sec = 10000 / 60 = 166
    // steps/sec = 166 * 18 = 3000
    VolumeTracker tracker(5000, 10);

    EXPECT_EQ(tracker.getStepsPerSecond(), 1500);
}

TEST(VolumeTrackerTest, ResetClearsFrozenFlag)
{
    VolumeTracker tracker(5000, 25);

    tracker.freeze();
    EXPECT_TRUE(tracker.isFrozen());

    tracker.reset(5000, 25);

    EXPECT_FALSE(tracker.isFrozen());
}

TEST(VolumeTrackerTest, ResumeWhenNotFrozen)
{
    VolumeTracker tracker(5000,25);

    tracker.resume();

    EXPECT_FALSE(tracker.isFrozen());
}

TEST(VolumeTrackerTest, TickWhileFrozenReturnsFalse)
{
    VolumeTracker tracker(5000,25);

    tracker.freeze();

    EXPECT_FALSE(tracker.tick());
}

TEST(VolumeTrackerTest, RemainingVolumeNeverNegative)
{
    VolumeTracker tracker(1,25);

    for(int i=0;i<VolumeTracker::STEPS_PER_UL;i++)
    {
        tracker.tick();
    }

    EXPECT_EQ(tracker.getRemainingUL(),0);
}

TEST(VolumeTrackerTest, RemainingULClampsToZero_WhenTargetIsNegative)
{
    // No ticks yet, so delivered = 0.
    // remaining = targetUL - delivered = -5 - 0 = -5
    // getRemainingUL() must clamp this to 0, not return -5.
    VolumeTracker tracker(-5, 25);

    EXPECT_EQ(tracker.getRemainingUL(), 0);
}

TEST(VolumeTrackerTest, ResetAfterCompleteRestartsTracker)
{
    VolumeTracker tracker(1,25);

    for(int i=0;i<VolumeTracker::STEPS_PER_UL;i++)
    {
        tracker.tick();
    }

    EXPECT_TRUE(tracker.isComplete());

    tracker.reset(2,10);

    EXPECT_FALSE(tracker.isComplete());
    EXPECT_EQ(tracker.getDeliveredUL(),0);
    EXPECT_EQ(tracker.getTargetUL(),2);
    EXPECT_EQ(tracker.getSpeed(),10);
}
