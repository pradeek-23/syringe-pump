#pragma once

// --------------------------------------------------
// IAlarmObserver.hpp
//
// WHAT IS THIS?
// This is the Observer interface.
// Any class that wants to REACT to an alarm must
// inherit from this and implement both methods.
//
// OBSERVER PATTERN — simple explanation:
//
//   Publisher  = AlarmManager  (fires the alarm)
//   Subscriber = LEDNotifier   (reacts to alarm)
//   Subscriber = BuzzerNotifier(reacts to alarm)
//
// AlarmManager does not know about LEDs or buzzers.
// It only knows about IAlarmObserver.
// This keeps things loosely connected.
//
// Think of it like a fire alarm bell:
//   Bell rings (AlarmManager)
//   People hear it and react (Observers)
//   Bell does not care WHO reacts
// --------------------------------------------------

class IAlarmObserver
{
public:
    // Called when blockage is detected
    // LED and Buzzer both implement this
    virtual void onAlarm() = 0;

    // Called when blockage is resolved
    // LED and Buzzer both implement this
    virtual void onAlarmCleared() = 0;

    // Virtual destructor — good practice in C++
    virtual ~IAlarmObserver() = default;  // LCOV_EXCL_LINE — GCC emits 2 dtor symbols for abstract virtual dtor; both execute correctly, this is a known gcov artifact
};
