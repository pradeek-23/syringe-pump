#include "VolumeTracker.hpp"

// --------------------------------------------------
// Constructor
// Set up the tracker with target volume and speed.
// Everything starts at zero / false.
// --------------------------------------------------
VolumeTracker::VolumeTracker(int32_t targetVolume, int32_t speed)
{
    m_targetUL  = targetVolume;
    m_speed     = speed;
    m_stepCount = 0;
    m_frozen    = false;
    m_complete  = false;
}

// --------------------------------------------------
// tick()
//
// Call this every time the stepper motor takes
// one microstep.
//
// WHAT HAPPENS INSIDE:
// 1. If frozen (blockage) → do nothing, return false
// 2. If already complete  → do nothing, return false
// 3. Count the step
// 4. Call onStepTaken() (Template Method hook)
// 5. Convert steps to uL and check if target reached
// 6. Return true if delivery is now complete
//
// MATH EXAMPLE:
//   target = 5000 uL
//   steps_per_uL = 18
//   target_steps = 5000 x 18 = 90000 steps
//   when m_stepCount reaches 90000 → complete!
// --------------------------------------------------
bool VolumeTracker::tick()
{
    // Do nothing if paused or already done
    if (m_frozen || m_complete)
    {
        return false;
    }

    // Count this step
    m_stepCount++;

    // Template Method hook — called after every step
    onStepTaken();

    // Check if we have reached the target volume
    // target_steps = targetUL * STEPS_PER_UL
    int32_t targetSteps = m_targetUL * STEPS_PER_UL;

    if (m_stepCount >= targetSteps)
    {
        m_complete = true;
        return true;    // signal: delivery complete!
    }

    return false;   // still going
}

// --------------------------------------------------
// freeze()
// Called when "blockage" command arrives.
// Pauses the step counter — does NOT reset it.
// The delivered volume so far is preserved.
// --------------------------------------------------
void VolumeTracker::freeze()
{
    m_frozen = true;
}

// --------------------------------------------------
// resume()
// Called when "resolved" command arrives.
// Unpauses the counter — continues from where stopped.
// No volume is lost or repeated.
// --------------------------------------------------
void VolumeTracker::resume()
{
    m_frozen = false;
}

// --------------------------------------------------
// reset()
// Called when STOP or new SET_RATE arrives.
// Wipes everything and starts fresh.
// --------------------------------------------------
void VolumeTracker::reset(int32_t newTargetVolume, int32_t newSpeed)
{
    m_targetUL  = newTargetVolume;
    m_speed     = newSpeed;
    m_stepCount = 0;
    m_frozen    = false;
    m_complete  = false;
}

// --------------------------------------------------
// getDeliveredUL()
// Converts current step count to microliters.
//
// MATH:
//   delivered = stepCount / STEPS_PER_UL
//   e.g. 900 steps / 18 = 50 uL delivered
// --------------------------------------------------
int32_t VolumeTracker::getDeliveredUL() const
{
    return m_stepCount / STEPS_PER_UL;
}

// --------------------------------------------------
// getRemainingUL()
// How many uL still left to deliver
// --------------------------------------------------
int32_t VolumeTracker::getRemainingUL() const
{
    int32_t delivered = getDeliveredUL();
    int32_t remaining = m_targetUL - delivered;

    // Never return negative (just in case of rounding)
    if (remaining < 0) return 0;
    return remaining;
}

// --------------------------------------------------
// getTargetUL()
// --------------------------------------------------
int32_t VolumeTracker::getTargetUL() const
{
    return m_targetUL;
}

// --------------------------------------------------
// getSpeed()
// --------------------------------------------------
int32_t VolumeTracker::getSpeed() const
{
    return m_speed;
}

// --------------------------------------------------
// isFrozen()
// --------------------------------------------------
bool VolumeTracker::isFrozen() const
{
    return m_frozen;
}

// --------------------------------------------------
// isComplete()
// --------------------------------------------------
bool VolumeTracker::isComplete() const
{
    return m_complete;
}

// --------------------------------------------------
// getStepsPerSecond()
//
// Tells the stepper timer how fast to pulse the motor.
//
// MATH:
//   speed = 25 mL/min = 25000 uL/min
//   uL per second = 25000 / 60 = 416 uL/sec
//   steps per second = 416 x 18 = 7500 steps/sec
//
// General formula:
//   steps/sec = (speed_mL_min x 1000 x STEPS_PER_UL) / 60
// --------------------------------------------------
int32_t VolumeTracker::getStepsPerSecond() const
{
    // speed in mL/min → convert to uL/min → convert to uL/sec
    // then multiply by steps per uL
    return (m_speed * 1000 * STEPS_PER_UL) / 60;
}

// --------------------------------------------------
// onStepTaken()  — Template Method hook
//
// This is called inside tick() after every step.
// Base class does nothing here.
// A subclass can override this to add extra behaviour
// e.g. logging, pressure monitoring, etc.
//
// This is the TEMPLATE METHOD PATTERN:
//   tick() = the fixed algorithm skeleton
//   onStepTaken() = the customisable step inside it
// --------------------------------------------------
void VolumeTracker::onStepTaken()
{
    // Base class: intentionally empty
    // Override in subclass if needed
}
