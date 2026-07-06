// --------------------------------------------------
// main.cpp  
//
//   1. Added uart_callback() function
//   2. Added uart_irq setup in main()
//   3. while loop simplified
//
//   All global objects       — same
//   setupStepperPins()       — same
//   stepper_timer_handler()  — same
//   startStepperTimer()      — same
//   stopStepperTimer()       — same
//   handleCommand()          — same
// --------------------------------------------------

#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>

#include "CommandParser.hpp"
#include "VolumeTracker.hpp"
#include "AlarmManager.hpp"
#include "LEDNotifier.hpp"
#include "BuzzerNotifier.hpp"
#include "PumpStateMachine.hpp"

// --------------------------------------------------
// Stepper GPIO pins — SAME AS BEFORE
// --------------------------------------------------
static const struct gpio_dt_spec g_step_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_step), gpios);

static const struct gpio_dt_spec g_dir_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_dir), gpios);

static const struct gpio_dt_spec g_en_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_en), gpios);

// --------------------------------------------------
// Global objects — SAME AS BEFORE
// --------------------------------------------------
static VolumeTracker    g_tracker(0, 0);
static AlarmManager     g_alarmManager;
static LEDNotifier      g_led;
static BuzzerNotifier   g_buzzer;
static PumpStateMachine g_pump(g_tracker, g_alarmManager);
static CommandParser    g_parser;

static const struct device* g_uart =
    DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

// --------------------------------------------------
// stepper_timer_handler() — SAME AS BEFORE
// Fires every 133us, pulses STEP pin once
// --------------------------------------------------
static void stepper_timer_handler(struct k_timer* timer)
{
    gpio_pin_set_dt(&g_step_pin, 1);
    k_busy_wait(2);
    gpio_pin_set_dt(&g_step_pin, 0);
    g_pump.stepperTick();
}

K_TIMER_DEFINE(g_stepper_timer, stepper_timer_handler, nullptr);

// --------------------------------------------------
// uart_println() — SAME AS BEFORE
// Send string over UART
// --------------------------------------------------
static void uart_println(const char* msg)
{
    while (*msg)
    {
        uart_poll_out(g_uart, *msg);
        msg++;
    }
    uart_poll_out(g_uart, '\r');
    uart_poll_out(g_uart, '\n');
}

// --------------------------------------------------
// startStepperTimer() — SAME AS BEFORE
// --------------------------------------------------
static void startStepperTimer()
{
    int32_t stepsPerSec = g_tracker.getStepsPerSecond();
    if (stepsPerSec <= 0) return;

    int32_t periodUs = 1000000 / stepsPerSec;

    k_timer_start(&g_stepper_timer,
                  K_USEC(periodUs),
                  K_USEC(periodUs));
}

// --------------------------------------------------
// stopStepperTimer() — SAME AS BEFORE
// --------------------------------------------------
static void stopStepperTimer()
{
    k_timer_stop(&g_stepper_timer);
    gpio_pin_set_dt(&g_en_pin, 0);
}

// --------------------------------------------------
// handleCommand() — SAME AS BEFORE
// --------------------------------------------------
static void handleCommand(ParsedCommand cmd)
{
	uart_println("ACK");
    g_pump.handleCommand(cmd);

    PumpState state = g_pump.getCurrentState();

    if (state == PumpState::INFUSING)
    {
        gpio_pin_set_dt(&g_en_pin,  1);
        gpio_pin_set_dt(&g_dir_pin, 1);
        startStepperTimer();
        uart_println("STATUS: infusing");
    }
    else
    {
        stopStepperTimer();

        if (state == PumpState::IDLE)
            uart_println("STATUS: idle");

        else if (state == PumpState::PAUSED)
            uart_println("STATUS: paused");

        else if (state == PumpState::OCCLUSION_ALARM)
            uart_println("STATUS: ALARM blockage!");

        else if (state == PumpState::COMPLETE)
            uart_println("STATUS: complete - full dose delivered!");
    }
}

// --------------------------------------------------
// setupStepperPins() — SAME AS BEFORE
// --------------------------------------------------
static int setupStepperPins()
{
    if (!device_is_ready(g_step_pin.port) ||
        !device_is_ready(g_dir_pin.port)  ||
        !device_is_ready(g_en_pin.port))
    {
        printk("ERROR: stepper GPIO not ready\n");
        return -1;
    }

    gpio_pin_configure_dt(&g_step_pin, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_dir_pin,  GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_en_pin,   GPIO_OUTPUT_INACTIVE);

    gpio_pin_set_dt(&g_en_pin, 0);

    return 0;
}

// --------------------------------------------------
// parser.feed() → parse() → handleCommand()
// Exact same logic as before, just triggered
// by interrupt instead of polling loop.
// --------------------------------------------------
static void uart_callback(const struct device* dev,
                          void* user_data)
{
    uart_irq_update(dev);

    while (uart_irq_rx_ready(dev))
    {
        unsigned char byte = 0;

        int ret = uart_fifo_read(dev, &byte, 1);
        if (ret <= 0) break;

        // Echo byte back so user sees what they typed
        //uart_poll_out(dev, byte);

        // Same logic as before
        if (g_parser.feed((char)byte))
        {
            ParsedCommand cmd = g_parser.parse();
            handleCommand(cmd);
            g_parser.reset();
        }
    }
}

// --------------------------------------------------
// main()
//
//   Added uart_irq_callback_user_data_set()
//   Added uart_irq_rx_enable()
//   while loop simplified — no more uart_poll_in()
//
//   device_is_ready check
//   setupStepperPins()
//   addObserver()
//   welcome message
// --------------------------------------------------
int main(void)
{
    if (!device_is_ready(g_uart))
    {
        printk("UART not ready\n");
        return -1;
    }

    if (setupStepperPins() != 0)
    {
        return -1;
    }

    g_alarmManager.addObserver(&g_led);
    g_alarmManager.addObserver(&g_buzzer);
    uart_println("Initial State: IDLE");

    // From now on uart_callback() fires on every byte
    uart_irq_callback_user_data_set(g_uart,
                                    uart_callback,
                                    nullptr);
    uart_irq_rx_enable(g_uart);

    printk("Syringe Pump ready on NUCLEO-G474RE\n");
    uart_println("=== Syringe Pump Ready ===");
    uart_println("SET_RATE <vol_uL> <speed_mLmin> | START | PAUSE | STOP | blockage | resolved");

    // UART is handled by uart_callback() automatically
    // Stepper is handled by stepper_timer_handler() automatically
    while (true)
    {
        // Check if dose just completed
        if (g_pump.getCurrentState() == PumpState::COMPLETE)
        {
            stopStepperTimer();
        }

        k_msleep(100);
    }

    return 0;
}
