#include "LEDNotifier.hpp"

#ifdef UNIT_TEST
    #include "hw_stubs.hpp"
#else
    #include <zephyr/kernel.h>
    #include <zephyr/drivers/gpio.h>

    /* PA5 — onboard LED LD2 on NUCLEO-G474RE */
    static const struct gpio_dt_spec g_led =
        GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
#endif

LEDNotifier::LEDNotifier()
{
    m_ledOn = false;

#ifndef UNIT_TEST
    if (device_is_ready(g_led.port))
    {
        gpio_pin_configure_dt(&g_led, GPIO_OUTPUT_INACTIVE);
    }
#endif
}

void LEDNotifier::onAlarm()
{
    m_ledOn = true;

#ifdef UNIT_TEST
    led_set(true);
#else
    gpio_pin_set_dt(&g_led, 1);
#endif
}

void LEDNotifier::onAlarmCleared()
{
    m_ledOn = false;

#ifdef UNIT_TEST
    led_set(false);
#else
    gpio_pin_set_dt(&g_led, 0);
#endif
}

bool LEDNotifier::isLedOn() const
{
    return m_ledOn;
}
