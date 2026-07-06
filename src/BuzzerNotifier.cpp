#include "BuzzerNotifier.hpp"

// --------------------------------------------------
// ACTIVE BUZZER — uses GPIO just like LED
// No PWM, no frequency, just HIGH or LOW
// --------------------------------------------------

#ifdef UNIT_TEST
    #include "hw_stubs.hpp"
#else
    #include <zephyr/kernel.h>
    #include <zephyr/drivers/gpio.h>

    // PA6 — active buzzer signal pin
    static const struct gpio_dt_spec g_buzzer =
        GPIO_DT_SPEC_GET(DT_ALIAS(buzzer0), gpios);
#endif

// --------------------------------------------------
// Constructor
// Configure PA6 as output, buzzer off at start
// --------------------------------------------------
BuzzerNotifier::BuzzerNotifier()
{
    m_buzzerOn = false;

#ifndef UNIT_TEST
    if (device_is_ready(g_buzzer.port))
    {
        gpio_pin_configure_dt(&g_buzzer, GPIO_OUTPUT_INACTIVE);
        gpio_pin_set_dt(&g_buzzer, 0);   // off at start
    }
#endif
}

// --------------------------------------------------
// onAlarm()
// Blockage detected → buzzer ON
// PA6 → HIGH → active buzzer sounds
// --------------------------------------------------
void BuzzerNotifier::onAlarm()
{
    m_buzzerOn = true;

#ifdef UNIT_TEST
    buzzer_set(true);
#else
    gpio_pin_set_dt(&g_buzzer, 1);   // HIGH = buzzer on
#endif
}

// --------------------------------------------------
// onAlarmCleared()
// Blockage resolved → buzzer OFF
// PA6 → LOW → active buzzer stops
// --------------------------------------------------
void BuzzerNotifier::onAlarmCleared()
{
    m_buzzerOn = false;

#ifdef UNIT_TEST
    buzzer_set(false);
#else
    gpio_pin_set_dt(&g_buzzer, 0);   // LOW = buzzer off
#endif
}

bool BuzzerNotifier::isBuzzerOn() const
{
    return m_buzzerOn;
}