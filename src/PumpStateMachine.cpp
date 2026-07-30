#include "PumpStateMachine.hpp"

#ifdef UNIT_TEST
    #define printk(...)
#else
    #include <zephyr/kernel.h>
#endif

// --------------------------------------------------
// Constructor
// --------------------------------------------------
PumpStateMachine::PumpStateMachine(VolumeTracker& tracker,
                                   AlarmManager&  alarmManager)
    : m_tracker(tracker),
      m_alarmMgr(alarmManager)
{
    m_state              = PumpState::IDLE;
    m_targetVolume       = 0;
    m_targetSpeed        = 0;
    m_rateSet            = false;
    m_primingDone        = false;
    m_primingStarted     = false;
    m_primingSteps       = 0;
    m_primingTargetSteps = PRIMING_VOLUME_UL *
                           VolumeTracker::STEPS_PER_UL;
     m_currentPressure    = 0; 
}

// --------------------------------------------------
// handleCommand()
// --------------------------------------------------
void PumpStateMachine::handleCommand(ParsedCommand cmd)
{
    switch (cmd.type)
    {
        case CommandType::SET_RATE:
            doSetRate(cmd.volume, cmd.speed);
            break;
        case CommandType::PRIMING:
            doPriming();
            break;
        case CommandType::START:
            doStart();
            break;
        case CommandType::PAUSE:
            doPause();
            break;
        case CommandType::STOP:
            doStop();
            break;
        case CommandType::BLOCKAGE:
            doBlockage();
            break;
        case CommandType::RESOLVED:
            doResolved();
            break;
        default:
            break;
    }
}

void PumpStateMachine::updateCurrentPressure(int32_t pressure)
{
    m_currentPressure = pressure;
}

// --------------------------------------------------
// stepperTick()
// Called from timer ISR every stepper pulse
//
// PRIMING mode:
//   counts up to 18000 steps (1mL)
//   then sets m_primingDone = true
//   goes back to IDLE silently
//   main() sees flag and sends ACK
//
// INFUSING mode:
//   counts steps via VolumeTracker
//   when target reached goes to COMPLETE
// --------------------------------------------------
void PumpStateMachine::stepperTick()
{
    if (m_state == PumpState::PRIMING)
    {
        m_primingSteps++;

        if (m_primingSteps >= m_primingTargetSteps)
        {
            m_primingDone    = true;
            m_primingStarted = true;

            // Go to IDLE — wait for START
            m_state = PumpState::IDLE;
            printk("STATE → IDLE (priming complete)\n");
        }
        return;
    }

    if (m_state == PumpState::INFUSING)
    {
        bool done = m_tracker.tick();
        if (done)
        {
            transitionTo(PumpState::COMPLETE);
        }
        
        return;
    }
}

bool PumpStateMachine::isPrimingDone() const
{
    return m_primingDone;
}

void PumpStateMachine::clearPrimingDone()
{
    m_primingDone = false;
}

// ══════════════════════════════════════════════════
// COMMAND HANDLERS
// ══════════════════════════════════════════════════

// --------------------------------------------------
// doSetRate()
// Resets everything for new dose
// After this only PRIMING command works
// --------------------------------------------------
void PumpStateMachine::doSetRate(int32_t volume, int32_t speed)
{
    m_targetVolume   = volume;
    m_targetSpeed    = speed;
    m_rateSet        = true;
    m_primingDone    = false;
    m_primingStarted = false;
    m_primingSteps   = 0;

    m_tracker.reset(volume, speed);
    transitionTo(PumpState::IDLE);

    printk("SET_RATE: vol=%d uL speed=%d mL/min\n",
           (int)volume, (int)speed);
}

// --------------------------------------------------
// doPriming()
// Valid: IDLE + SET_RATE done
// Starts motor for 18000 steps = 1mL ejected
// --------------------------------------------------
void PumpStateMachine::doPriming()
{
    if (m_state != PumpState::IDLE)
    {
        printk("PRIMING ignored: not in IDLE\n");
        return;
    }

    if (!m_rateSet)
    {
        printk("PRIMING ignored: SET_RATE not received\n");
        return;
    }

    m_primingSteps   = 0;
    m_primingDone    = false;
    m_primingStarted = false;

    transitionTo(PumpState::PRIMING);
}

// --------------------------------------------------
// doStart()
// Valid:
//   IDLE — only after priming done
//   PAUSED — resume from saved position
// --------------------------------------------------
void PumpStateMachine::doStart()
{
    if (m_state == PumpState::IDLE)
    {
        if (!m_rateSet)
        {
            printk("START ignored: SET_RATE not received\n");
            return;
        }

        if (!m_primingStarted)
        {
            printk("START ignored: PRIMING not done\n");
            return;
        }

        // Priming done and rate set — start infusion
        transitionTo(PumpState::INFUSING);
        return;
    }

    if (m_state == PumpState::PAUSED)
    {
        transitionTo(PumpState::INFUSING);
        return;
    }

    printk("START ignored in state: %s\n", getStateName());
}

// --------------------------------------------------
// doPause()
// --------------------------------------------------
void PumpStateMachine::doPause()
{
    if (m_state != PumpState::INFUSING)
    {
        printk("PAUSE ignored in state: %s\n", getStateName());
        return;
    }

    transitionTo(PumpState::PAUSED);
}

// --------------------------------------------------
// doStop()
// Full reset from any state
// --------------------------------------------------
void PumpStateMachine::doStop()
{
    m_alarmMgr.clearAlarm();
    m_tracker.reset(0, 0);

    m_rateSet        = false;
    m_primingDone    = false;
    m_primingStarted = false;
    m_primingSteps   = 0;
    m_targetVolume   = 0;
    m_targetSpeed    = 0;

    transitionTo(PumpState::IDLE);
}

// --------------------------------------------------
// doBlockage()
// --------------------------------------------------
void PumpStateMachine::doBlockage()
{
    if (m_state != PumpState::INFUSING)
    {
        printk("BLOCKAGE ignored in state: %s\n", getStateName());
        return;
    }

    transitionTo(PumpState::OCCLUSION_ALARM);
}

// --------------------------------------------------
// doResolved()
// --------------------------------------------------
void PumpStateMachine::doResolved()
{
    if (m_state != PumpState::OCCLUSION_ALARM)
    {
        printk("RESOLVED ignored in state: %s\n", getStateName());
        return;
    }

    // Hysteresis gate: don't allow "resolved" to clear the alarm
    // unless pressure has actually dropped back to a safe level.
    // Prevents clearing via UART while the line is still occluded.
    if (!m_alarmMgr.canClear(m_currentPressure))
    {
        printk("RESOLVED rejected - pressure still too high (%d)\n",
               (int)m_currentPressure);
        return;   // stay latched in OCCLUSION_ALARM
    }

    m_alarmMgr.clearAlarm();
    transitionTo(PumpState::INFUSING);
}
// ══════════════════════════════════════════════════
// STATE TRANSITIONS
// ══════════════════════════════════════════════════

void PumpStateMachine::transitionTo(PumpState newState)
{
    m_state = newState;

    switch (newState)
    {
        case PumpState::IDLE:            onEnterIdle();           break;
        case PumpState::PRIMING:         onEnterPriming();        break;
        case PumpState::INFUSING:        onEnterInfusing();       break;
        case PumpState::PAUSED:          onEnterPaused();         break;
        case PumpState::OCCLUSION_ALARM: onEnterOcclusionAlarm(); break;
        case PumpState::COMPLETE:        onEnterComplete();       break;
        default: break;
    }
}

void PumpStateMachine::onEnterIdle()
{
    printk("STATE → IDLE\n");
}

void PumpStateMachine::onEnterPriming()
{
    printk("STATE → PRIMING\n");
    printk("  pushing 1mL = %d steps\n",
           (int)m_primingTargetSteps);
}

void PumpStateMachine::onEnterInfusing()
{
    printk("STATE → INFUSING\n");
    printk("  target=%d uL  speed=%d mL/min\n",
           (int)m_tracker.getTargetUL(),
           (int)m_tracker.getSpeed());
    m_tracker.resume();
}

void PumpStateMachine::onEnterPaused()
{
    printk("STATE → PAUSED\n");
    printk("  delivered so far = %d uL\n",
           (int)m_tracker.getDeliveredUL());
    m_tracker.freeze();
}

void PumpStateMachine::onEnterOcclusionAlarm()
{
    printk("STATE → OCCLUSION_ALARM\n");
    printk("  blocked at %d uL  remaining=%d uL\n",
           (int)m_tracker.getDeliveredUL(),
           (int)m_tracker.getRemainingUL());
    m_tracker.freeze();
    m_alarmMgr.triggerAlarm();
}

void PumpStateMachine::onEnterComplete()
{
    printk("STATE → COMPLETE\n");
    printk("  delivered = %d uL\n",
           (int)m_tracker.getDeliveredUL());
}

// ══════════════════════════════════════════════════
// GETTERS
// ══════════════════════════════════════════════════

PumpState   PumpStateMachine::getCurrentState() const { return m_state; }
int32_t     PumpStateMachine::getTargetVolume() const { return m_targetVolume; }
int32_t     PumpStateMachine::getTargetSpeed()  const { return m_targetSpeed; }
bool        PumpStateMachine::isRateSet()       const { return m_rateSet; }

const char* PumpStateMachine::getStateName() const
{
    switch (m_state)
    {
        case PumpState::IDLE:            return "IDLE";
        case PumpState::PRIMING:         return "PRIMING";
        case PumpState::INFUSING:        return "INFUSING";
        case PumpState::PAUSED:          return "PAUSED";
        case PumpState::OCCLUSION_ALARM: return "OCCLUSION_ALARM";
        case PumpState::COMPLETE:        return "COMPLETE";
        default:                         return "UNKNOWN";
    }
}