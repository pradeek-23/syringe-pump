#pragma once

#include "IAlarmObserver.hpp"

// --------------------------------------------------
// LEDNotifier.hpp
//
// WHAT IT IS:
// A concrete Observer that controls the LED.
// When alarm fires   → LED turns ON
// When alarm clears  → LED turns OFF
//
// HOW GPIO WORKS (Zephyr):
// On real board: gpio_pin_set(dev, pin, 1) = ON
//               gpio_pin_set(dev, pin, 0) = OFF
//
// For host tests (PC):
// We use a stub function led_set() from hw_stubs.hpp
// instead of real GPIO calls.
// --------------------------------------------------

class LEDNotifier : public IAlarmObserver
{
public:
    LEDNotifier();

    // Called by AlarmManager when blockage detected
    // Turns LED ON
    void onAlarm() override;

    // Called by AlarmManager when blockage resolved
    // Turns LED OFF
    void onAlarmCleared() override;

    // Check current LED state (useful for tests)
    bool isLedOn() const;

private:
    bool m_ledOn;   // tracks current LED state
};
