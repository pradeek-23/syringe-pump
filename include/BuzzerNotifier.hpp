#pragma once

#include "IAlarmObserver.hpp"

// --------------------------------------------------
// BuzzerNotifier.hpp
//
// ACTIVE BUZZER VERSION
//
// Active buzzer has built-in oscillator.
// It only needs GPIO HIGH = sound on
//                  GPIO LOW  = sound off
//
// No PWM needed — same as LED control.
// Connected to PA6 on NUCLEO-G474RE.
// --------------------------------------------------

class BuzzerNotifier : public IAlarmObserver
{
public:
    BuzzerNotifier();

    // Called by AlarmManager when blockage detected
    // Sets PA6 HIGH → buzzer sounds
    void onAlarm() override;

    // Called by AlarmManager when blockage resolved
    // Sets PA6 LOW → buzzer stops
    void onAlarmCleared() override;

    // Check current buzzer state (useful for tests)
    bool isBuzzerOn() const;

private:
    bool m_buzzerOn;
};