#pragma once

// --------------------------------------------------
// hw_stubs.hpp
//
// Fake hardware functions for host-side GTest builds.
// On real board these are real GPIO/PWM calls.
// On PC these just store the state in variables
// so tests can check what happened.
// --------------------------------------------------

#include <cstdint>

// Global variables — tests read these to check results
inline bool g_led_state    = false;
inline bool g_buzzer_state = false;

// Fake LED GPIO call
inline void led_set(bool on)
{
    g_led_state = on;
}

// Fake buzzer PWM call
inline void buzzer_set(bool on)
{
    g_buzzer_state = on;
}

// Call this in every test SetUp() to start clean
inline void reset_all_stubs()
{
    g_led_state    = false;
    g_buzzer_state = false;
}
