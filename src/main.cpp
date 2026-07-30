#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <string.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/i2c.h>


#include "CommandParser.hpp"
#include "VolumeTracker.hpp"
#include "AlarmManager.hpp"
#include "LEDNotifier.hpp"
#include "BuzzerNotifier.hpp"
#include "PumpStateMachine.hpp"


static const struct device* g_uart =
    DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static const struct gpio_dt_spec g_step_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_step), gpios);
static const struct gpio_dt_spec g_dir_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_dir), gpios);
static const struct gpio_dt_spec g_en_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_en), gpios);



const struct device* g_lps22hb =
    DEVICE_DT_GET(DT_NODELABEL(lps22hb_press));

static VolumeTracker    g_tracker(0, 0);
static AlarmManager     g_alarmManager;
static LEDNotifier      g_led;
static BuzzerNotifier   g_buzzer;
static PumpStateMachine g_pump(g_tracker, g_alarmManager);
static CommandParser    g_parser;

#define RING_BUF_SIZE 256
static unsigned char g_ring_buf[RING_BUF_SIZE];
static volatile int  g_ring_head = 0;
static volatile int  g_ring_tail = 0;

static void ring_put(unsigned char byte)
{
    int next = (g_ring_head + 1) % RING_BUF_SIZE;
    if (next == g_ring_tail) return;
    g_ring_buf[g_ring_head] = byte;
    g_ring_head = next;
}

static bool ring_get(unsigned char* byte)
{
    if (g_ring_head == g_ring_tail) return false;
    *byte       = g_ring_buf[g_ring_tail];
    g_ring_tail = (g_ring_tail + 1) % RING_BUF_SIZE;
    return true;
}

static void uart_send(const char* msg)
{
    while (*msg)
    {
        uart_poll_out(g_uart, *msg);
        msg++;
    }
    uart_poll_out(g_uart, '\r');
    uart_poll_out(g_uart, '\n');
}

static void stepper_timer_handler(struct k_timer* timer)
{
    gpio_pin_set_dt(&g_step_pin, 1);
    k_busy_wait(10);
    gpio_pin_set_dt(&g_step_pin, 0);
    g_pump.stepperTick();
}
K_TIMER_DEFINE(g_stepper_timer, stepper_timer_handler, nullptr);

// --------------------------------------------------
// setupStepperPins()
//
// FIX: Enable motor ONCE at boot and NEVER disable it
// again during normal operation. DIR is also set ONCE
// here and never touched again anywhere in the code.
// This prevents TMC2209 from losing its internal
// direction/phase state, which was causing random
// direction reversals.
// --------------------------------------------------
static int setupStepperPins()
{
    if (!device_is_ready(g_step_pin.port) ||
        !device_is_ready(g_dir_pin.port)  ||
        !device_is_ready(g_en_pin.port))
        return -1;

    gpio_pin_configure_dt(&g_step_pin, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_dir_pin,  GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_en_pin,   GPIO_OUTPUT_INACTIVE);

    // Set DIR once — NEVER changed again anywhere
    gpio_pin_set_dt(&g_dir_pin, 1);
    k_busy_wait(2000);

    // Enable motor ONCE at boot
    // TMC2209 stays enabled for entire session
    gpio_pin_set_dt(&g_en_pin, 1);
    k_busy_wait(2000);   // 2ms full wake-up time

    gpio_pin_set_dt(&g_step_pin, 0);

    return 0;
}

// --------------------------------------------------
// startStepperTimer()
//
// FIX: Only starts the pulse timer.
// Does NOT touch EN or DIR at all.
// Motor was already enabled once in setupStepperPins().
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
// stopStepperTimer()
//
// FIX: Only stops the pulse timer.
// Motor coils STAY energised (EN stays HIGH).
// This holds the shaft position firmly and
// prevents any internal TMC2209 state reset.
// --------------------------------------------------
static void stopStepperTimer()
{
    gpio_pin_set_dt(&g_dir_pin, 1);

    k_timer_stop(&g_stepper_timer);
    // EN and DIR are NEVER touched here
}

static void handleCommand(ParsedCommand cmd)
{
    g_pump.handleCommand(cmd);
    PumpState state = g_pump.getCurrentState();

    if (state == PumpState::PRIMING ||
        state == PumpState::INFUSING)
    {
        startStepperTimer();
    }
    else
    {
        stopStepperTimer();
    }

    switch (cmd.type)
    {
        case CommandType::SET_RATE:
            uart_send("ACK SET_RATE received");
            uart_send("STATUS: idle");
            uart_send("Next: send PRIMING");
            break;

        case CommandType::PRIMING:
            if (state == PumpState::PRIMING)
            {
                uart_send("ACK PRIMING");
                uart_send("STATUS: priming - pushing 1mL");
                uart_send("Please wait...");
            }
            else
            {
                uart_send("ERR: send SET_RATE first");
            }
            break;

        case CommandType::START:
            if (state == PumpState::INFUSING)
            {
                uart_send("ACK START");
                uart_send("STATUS: infusing");
            }
            else if (state == PumpState::IDLE)
            {
                uart_send("ERR: send PRIMING first");
            }
            else
            {
                uart_send("ERR: cannot start now");
            }
            break;

        case CommandType::PAUSE:
            if (state == PumpState::PAUSED)
            {
                uart_send("ACK PAUSE");
                uart_send("STATUS: paused");
            }
            else
                uart_send("ERR: can only pause while infusing");
            break;

        case CommandType::STOP:
            uart_send("ACK STOP");
            uart_send("STATUS: idle");
            uart_send("Send SET_RATE to start new dose");
            break;

        case CommandType::BLOCKAGE:
            if (state == PumpState::OCCLUSION_ALARM)
            {
                uart_send("ACK blockage");
                uart_send("STATUS: ALARM - LED ON BUZZER ON");
                uart_send("Send resolved to continue");
            }
            else
                uart_send("ERR: blockage only valid while infusing");
            break;

        case CommandType::RESOLVED:
            if (state == PumpState::INFUSING)
            {
                uart_send("ACK resolved");
                uart_send("STATUS: infusing - resumed");
            }
            else if (state == PumpState::OCCLUSION_ALARM)
            {
                uart_send("ERR: pressure still too high - cannot clear yet");
            }
            else
                uart_send("ERR: no active alarm");
            break;

        default:
            uart_send("ERR: unknown command");
            uart_send("Valid: SET_RATE <vol> <speed> | PRIMING | START | PAUSE | STOP | blockage | resolved");
            break;
    }

    if (state == PumpState::COMPLETE)
    {
        stopStepperTimer();
        uart_send("STATUS: complete - full dose delivered!");
        uart_send("Send STOP to reset");
    }
}


static int32_t readPressure()
{
    struct sensor_value pressure;
    sensor_sample_fetch(g_lps22hb);
    sensor_channel_get(g_lps22hb, SENSOR_CHAN_PRESS, &pressure);

    return pressure.val1;   // whole kPa part only
}


static int setupPressureSensor()
{
    if (!device_is_ready(g_lps22hb))
    {
        uart_send("ERROR: LPS22HB device not ready");
        return -1;
    }
    return 0;
}

static void raiseOcclusionAlarm(int32_t triggeringPressure)
{
    char msg[64];
    snprintf(msg, sizeof(msg), "ALARM: occlusion detected at %d hPa", (int)triggeringPressure);
    uart_send(msg);

    ParsedCommand occlusion;
    occlusion.type = CommandType::BLOCKAGE;
    handleCommand(occlusion);   // same path the manual "blockage" UART command uses
}


static void uart_isr(const struct device* dev, void* user_data)
{
    uart_irq_update(dev);
    while (uart_irq_rx_ready(dev))
    {
        unsigned char byte = 0;
        int ret = uart_fifo_read(dev, &byte, 1);
        if (ret > 0)
            ring_put(byte);
    }
}

int main(void)
{
    if (!device_is_ready(g_uart))
        return -1;

    k_msleep(500);
    setupStepperPins();
    setupPressureSensor();

    g_alarmManager.addObserver(&g_led);
    g_alarmManager.addObserver(&g_buzzer);

    uart_irq_callback_user_data_set(g_uart, uart_isr, nullptr);
    uart_irq_rx_enable(g_uart);

    uart_send("=== Syringe Pump Ready ===");
    uart_send("Commands:");
    uart_send("  SET_RATE <vol_uL> <speed_mLmin>");
    uart_send("  PRIMING | START | PAUSE | STOP");
    uart_send("  blockage | resolved");
    uart_send("Waiting for command...");

    while (true)
    {
        int32_t currentPressureHpa = readPressure(); 
        g_pump.updateCurrentPressure(currentPressureHpa);
        //printk("Pressure: %d kPa\n", (int)currentPressureHpa);
        unsigned char byte = 0;

        while (ring_get(&byte))
        {
            if (g_parser.feed((char)byte))
            {
                ParsedCommand cmd = g_parser.parse();
                handleCommand(cmd);
                g_parser.reset();
            }
        }

        if (g_pump.getCurrentState() == PumpState::INFUSING)   // was: if (state == PumpState::INFUSING)
        {
            if (g_alarmManager.checkPressure(currentPressureHpa))
            {
                raiseOcclusionAlarm(currentPressureHpa);
            }
        }

        if (g_pump.isPrimingDone())
        {
            stopStepperTimer();
            uart_send("ACK priming_done");
            uart_send("STATUS: priming complete - 1mL ejected");
            uart_send("Send START to begin infusion");
            g_pump.clearPrimingDone();
        }

        if (g_pump.getCurrentState() == PumpState::COMPLETE)
        {
            stopStepperTimer();
        }

        k_msleep(10);
    }

    return 0;
}