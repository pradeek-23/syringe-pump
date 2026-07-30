#include "AlarmManager.hpp"

// --------------------------------------------------
// Constructor
// Start with empty observer list, alarm off
// --------------------------------------------------
AlarmManager::AlarmManager()
{
    m_count       = 0;
    m_alarmActive = false;

    // Clear all observer slots
    for (int i = 0; i < MAX_OBSERVERS; i++)
    {
        m_observers[i] = nullptr;
    }
}

// --------------------------------------------------
// addObserver()
//
// Register one observer into our list.
// Called once at startup for LED and Buzzer.
//
// Example:
//   manager.addObserver(&g_led);
//   manager.addObserver(&g_buzzer);
// --------------------------------------------------
bool AlarmManager::addObserver(IAlarmObserver* observer)
{
    // List full? Cannot add more
    if (m_count >= MAX_OBSERVERS)
    {
        return false;
    }

    // Add to next empty slot
    m_observers[m_count] = observer;
    m_count++;
    return true;
}

// --------------------------------------------------
// triggerAlarm()
//
// Called when "blockage" command arrives.
// Loops through all registered observers and
// calls onAlarm() on each one.
//
// Result:
//   LEDNotifier::onAlarm()     → LED turns ON
//   BuzzerNotifier::onAlarm()  → Buzzer turns ON
// --------------------------------------------------
void AlarmManager::triggerAlarm()
{
    m_alarmActive = true;

    for (int i = 0; i < m_count; i++)
    {
        if (m_observers[i] != nullptr)
        {
            m_observers[i]->onAlarm();
        }
    }
}

// --------------------------------------------------
// clearAlarm()
//
// Called when "resolved" command arrives.
// Loops through all observers and calls
// onAlarmCleared() on each one.
//
// Result:
//   LEDNotifier::onAlarmCleared()    → LED turns OFF
//   BuzzerNotifier::onAlarmCleared() → Buzzer turns OFF
// --------------------------------------------------
void AlarmManager::clearAlarm()
{
    m_alarmActive = false;

    for (int i = 0; i < m_count; i++)
    {
        if (m_observers[i] != nullptr)
        {
            m_observers[i]->onAlarmCleared();
        }
    }
}

// --------------------------------------------------
// isAlarmActive()
// --------------------------------------------------
bool AlarmManager::isAlarmActive() const
{
    return m_alarmActive;
}

// --------------------------------------------------
// getObserverCount()
// --------------------------------------------------
int AlarmManager::getObserverCount() const
{
    return m_count;
}



bool AlarmManager::checkPressure(int32_t pressureReading)
{
    return (pressureReading > PRESSURE_THRESHOLD) && !m_alarmActive;
}

bool AlarmManager::canClear(int32_t pressureReading) const
{
    return pressureReading <= PRESSURE_CLEAR_THRESHOLD;
}