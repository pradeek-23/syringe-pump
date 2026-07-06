#pragma once

#include <cstdint>  // int32_t

// --------------------------------------------------
// VolumeTracker
//
// WHAT IT DOES:
// Counts stepper motor steps and converts them to
// microliters (uL) of fluid delivered.
//
// DESIGN PATTERN: Template Method
// tick() is the template method — it calls
// checkComplete() internally. Subclasses can
// override checkComplete() for custom behaviour.
//
// HOW STEPS BECOME VOLUME:
//
//   Stepper motor = 200 steps per revolution
//   TMC2209 driver = 16 microsteps per step
//   So = 200 x 16 = 3200 microsteps per revolution
//
//   Syringe lead screw = 1 mm per revolution
//   10mL syringe barrel area = 176 mm2
//
//   1 revolution = 1mm x 176mm2 = 176 uL
//   1 microstep  = 176 / 3200   = 0.055 uL
//
//   To avoid decimals (no float on embedded):
//   We use fixed point math:
//   steps_per_uL = 3200 / 176 = 18 steps per uL
//
// BLOCKAGE BEHAVIOUR:
//   blockage  → freeze()  → counter stops
//   resolved  → resume()  → counter continues
//   The counter never resets during blockage!
//   So volume accuracy is maintained.
// --------------------------------------------------

class VolumeTracker
{
public:
    // Motor and syringe constants
    static const int32_t STEPS_PER_REV  = 3200;  // 200 x 16 microsteps
    static const int32_t UL_PER_REV     = 176;   // uL per revolution
    static const int32_t STEPS_PER_UL   = STEPS_PER_REV / UL_PER_REV; // = 18

    // Constructor
    // targetVolume = how many uL to deliver  (e.g. 5000)
    // speed        = how fast in mL/min      (e.g. 25)
    VolumeTracker(int32_t targetVolume, int32_t speed);

    // Call this every time the stepper takes one step
    // Returns true when target volume is reached
    bool tick();

    // Stop counting (called on blockage)
    void freeze();

    // Resume counting from where we stopped (called on resolved)
    void resume();

    // Reset everything (called on STOP or new SET_RATE)
    void reset(int32_t newTargetVolume, int32_t newSpeed);

    // --- Getters ---
    int32_t getDeliveredUL()  const;  // how much delivered so far
    int32_t getRemainingUL()  const;  // how much left
    int32_t getTargetUL()     const;  // total target
    int32_t getSpeed()        const;  // speed in mL/min
    bool    isFrozen()        const;  // is counting paused?
    bool    isComplete()      const;  // is delivery done?

    // How fast should the motor run?
    // Returns steps per second for the stepper timer
    int32_t getStepsPerSecond() const;

protected:
    // Template Method pattern:
    // tick() calls this internally after each step.
    // Can be overridden in subclass for custom logic.
    virtual void onStepTaken();

private:
    int32_t m_targetUL;     // target volume in uL
    int32_t m_speed;        // speed in mL/min
    int32_t m_stepCount;    // total steps taken so far
    bool    m_frozen;       // true = blockage, counting paused
    bool    m_complete;     // true = target reached
};
