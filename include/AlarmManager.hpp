#pragma once

#include "IAlarmObserver.hpp"
#include <cstdint>

// --------------------------------------------------
// AlarmManager.hpp
//
// WHAT IT DOES:
// Keeps a list of observers (LED, Buzzer).
// When alarm fires   → tells all observers: onAlarm()
// When alarm clears  → tells all observers: onAlarmCleared()
//
// OBSERVER PATTERN — AlarmManager is the Publisher.
//
// NO HEAP:
// Observer list is a fixed array — not a vector.
// Max 4 observers. Right now we use 2 (LED + Buzzer).
// --------------------------------------------------
extern const struct device *g_lps22hb;
class AlarmManager
{
public:
    // Maximum observers we can hold
    static constexpr int MAX_OBSERVERS = 4;

    // Constructor — no alarm, no observers at start
    AlarmManager();

    // Register an observer (LED, Buzzer, etc.)
    // Call this once at startup for each observer
    // Returns true if added, false if list is full
    bool addObserver(IAlarmObserver* observer);

    // Call when "blockage" command arrives
    // Notifies all observers → LED on, Buzzer on
    void triggerAlarm();

    // Call when "resolved" command arrives
    // Notifies all observers → LED off, Buzzer off
    void clearAlarm();

    // Is alarm currently active?
    bool isAlarmActive() const;

    // How many observers are registered? (useful for tests)
    int getObserverCount() const;


    // Call this often (e.g. every main loop tick) with
    // the CURRENT pressure reading from the LPS22HB.
    // Returns true the moment an occlusion is detected.
    bool checkPressure(int32_t pressureReading);
    bool canClear(int32_t pressureReading) const;
private:
    // Fixed array of observer pointers — no heap needed
    IAlarmObserver* m_observers[MAX_OBSERVERS];

    // How many observers added so far
    int  m_count;

    // Is alarm currently on?
    bool m_alarmActive;

    static const int32_t PRESSURE_THRESHOLD = 101;
    static const int32_t PRESSURE_CLEAR_THRESHOLD = 100;  // hysteresis gap, tune on bench
};
