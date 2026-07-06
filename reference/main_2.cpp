// --------------------------------------------------
// main.cpp — Reliable UART version for NUCLEO-G474RE
// Uses ring buffer + interrupt for reliable RX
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
// Stepper GPIO pins
// --------------------------------------------------
static const struct gpio_dt_spec g_step_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_step), gpios);

static const struct gpio_dt_spec g_dir_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_dir), gpios);

static const struct gpio_dt_spec g_en_pin =
    GPIO_DT_SPEC_GET(DT_NODELABEL(stepper_en), gpios);

// --------------------------------------------------
// Global objects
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
// Ring buffer
// Stores bytes received from UART interrupt
// Main loop reads from here safely
//
// WHY RING BUFFER?
// UART interrupt puts bytes in here instantly.
// Main loop reads from here at its own pace.
// No bytes lost. No race conditions.
// --------------------------------------------------
#define RING_BUF_SIZE 256

static unsigned char g_ring_buf[RING_BUF_SIZE];
static volatile int  g_ring_head = 0;  // interrupt writes here
static volatile int  g_ring_tail = 0;  // main loop reads here

// Put one byte into ring buffer
static void ring_put(unsigned char byte)
{
    int next = (g_ring_head + 1) % RING_BUF_SIZE;

    // If full drop the byte — prevents overflow
    if (next == g_ring_tail) return;

    g_ring_buf[g_ring_head] = byte;
    g_ring_head = next;
}

// Get one byte from ring buffer
// Returns true if a byte was available
static bool ring_get(unsigned char* byte)
{
    if (g_ring_head == g_ring_tail) return false;

    *byte    = g_ring_buf[g_ring_tail];
    g_ring_tail = (g_ring_tail + 1) % RING_BUF_SIZE;
    return true;
}

// --------------------------------------------------
// uart_send() — send string to terminal
// --------------------------------------------------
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

// --------------------------------------------------
// Stepper timer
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
// startStepperTimer()
// --------------------------------------------------
static void startStepperTimer()
{
    int32_t stepsPerSec = g_tracker.getStepsPerSecond();
    if (stepsPerSec <= 0) return;

    int32_t periodUs = 1000000 / stepsPerSec;

    gpio_pin_set_dt(&g_en_pin,  1);
    gpio_pin_set_dt(&g_dir_pin, 1);

    k_timer_start(&g_stepper_timer,
                  K_USEC(periodUs),
                  K_USEC(periodUs));
}

// --------------------------------------------------
// stopStepperTimer()
// --------------------------------------------------
static void stopStepperTimer()
{
    k_timer_stop(&g_stepper_timer);
    gpio_pin_set_dt(&g_en_pin, 0);
}

// --------------------------------------------------
// handleCommand()
// --------------------------------------------------
static void handleCommand(ParsedCommand cmd)
{
    g_pump.handleCommand(cmd);
    PumpState state = g_pump.getCurrentState();

    if (state == PumpState::INFUSING)
        startStepperTimer();
    else
        stopStepperTimer();

    switch (cmd.type)
    {
        case CommandType::SET_RATE:
            uart_send("ACK SET_RATE received");
            uart_send("STATUS: idle - send START to begin");
            break;

        case CommandType::START:
            if (state == PumpState::INFUSING)
            {
                uart_send("ACK START");
                uart_send("STATUS: infusing");
            }
            else
            {
                uart_send("ERR: send SET_RATE first");
            }
            break;

        case CommandType::PAUSE:
            if (state == PumpState::PAUSED)
            {
                uart_send("ACK PAUSE");
                uart_send("STATUS: paused");
            }
            else
            {
                uart_send("ERR: can only pause while infusing");
            }
            break;

        case CommandType::STOP:
            uart_send("ACK STOP");
            uart_send("STATUS: idle");
            break;

        case CommandType::BLOCKAGE:
            if (state == PumpState::OCCLUSION_ALARM)
            {
                uart_send("ACK blockage");
                uart_send("STATUS: ALARM - LED ON BUZZER ON");
                uart_send("Send resolved to continue");
            }
            else
            {
                uart_send("ERR: blockage only valid while infusing");
            }
            break;

        case CommandType::RESOLVED:
            if (state == PumpState::INFUSING)
            {
                uart_send("ACK resolved");
                uart_send("STATUS: infusing - resumed");
            }
            else
            {
                uart_send("ERR: no active alarm");
            }
            break;

        default:
            uart_send("ERR: unknown command");
            uart_send("Try: SET_RATE <vol> <speed> | START | PAUSE | STOP | blockage | resolved");
            break;
    }

    if (state == PumpState::COMPLETE)
    {
        stopStepperTimer();
        uart_send("STATUS: complete - full dose delivered!");
        uart_send("Send STOP to reset");
    }
}
// --------------------------------------------------
// setupStepperPins()
// --------------------------------------------------
static int setupStepperPins()
{
    if (!device_is_ready(g_step_pin.port) ||
        !device_is_ready(g_dir_pin.port)  ||
        !device_is_ready(g_uart))
    {
        return -1;
    }

    gpio_pin_configure_dt(&g_step_pin, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_dir_pin,  GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_en_pin,   GPIO_OUTPUT_INACTIVE);

    gpio_pin_set_dt(&g_en_pin, 0);

    return 0;
}

// --------------------------------------------------
// UART interrupt callback
// Just puts bytes into ring buffer — nothing else
// Keeps ISR as short as possible
// --------------------------------------------------
static void uart_isr(const struct device* dev, void* user_data)
{
    uart_irq_update(dev);

    while (uart_irq_rx_ready(dev))
    {
        unsigned char byte = 0;
        int ret = uart_fifo_read(dev, &byte, 1);

        if (ret > 0)
        {
            // Echo back so user sees typed characters
            //:w
	    //uart_poll_out(dev, byte);

            // Store in ring buffer
            ring_put(byte);
        }
    }
}

// --------------------------------------------------
// main()
// --------------------------------------------------
int main(void)
{
    // Wait for UART to be fully ready
    if (!device_is_ready(g_uart))
    {
        return -1;
    }

    // Small delay — lets UART hardware settle after boot
    k_msleep(500);

    // Setup stepper pins
    setupStepperPins();

    // Register observers
    g_alarmManager.addObserver(&g_led);
    g_alarmManager.addObserver(&g_buzzer);

    // Setup UART interrupt
    uart_irq_callback_user_data_set(g_uart, uart_isr, nullptr);
    uart_irq_rx_enable(g_uart);

    // Send welcome — user must see this
    // If user does NOT see this → UART wiring problem
    uart_send("=== Syringe Pump Ready ===");
    uart_send("Commands: SET_RATE <vol> <speed> | START | PAUSE | STOP | blockage | resolved");

    // --------------------------------------------------
    // Main loop
    // Reads bytes from ring buffer one at a time.
    // Feeds them to parser.
    // When full line ready → parse → handle.
    // --------------------------------------------------
    while (true)
    {
        unsigned char byte = 0;

        // Read all available bytes from ring buffer
        while (ring_get(&byte))
        {
            if (g_parser.feed((char)byte))
            {
                ParsedCommand cmd = g_parser.parse();
                handleCommand(cmd);
                g_parser.reset();
            }
        }

        // Check completion
        if (g_pump.getCurrentState() == PumpState::COMPLETE)
        {
            stopStepperTimer();
        }

        k_msleep(10);
    }

    return 0;
}














#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <string.h>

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

static VolumeTracker    g_tracker(0, 0);
static AlarmManager     g_alarmManager;
static LEDNotifier      g_led;
static BuzzerNotifier   g_buzzer;
static PumpStateMachine g_pump(g_tracker, g_alarmManager);
static CommandParser    g_parser;

// Ring buffer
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

// --------------------------------------------------
// Send one byte as hex for debugging
// Example: byte 0x0D shows as "RX:0D"
// This tells us EXACTLY what bytes are arriving
// --------------------------------------------------
static void uart_send_hex(unsigned char byte)
{
    char buf[16];
    const char* hex = "0123456789ABCDEF";
    buf[0] = 'R';
    buf[1] = 'X';
    buf[2] = ':';
    buf[3] = hex[(byte >> 4) & 0x0F];
    buf[4] = hex[byte & 0x0F];
    buf[5] = '\r';
    buf[6] = '\n';
    buf[7] = '\0';

    for (int i = 0; buf[i]; i++)
        uart_poll_out(g_uart, buf[i]);
}

static void startStepperTimer()
{
    int32_t stepsPerSec = g_tracker.getStepsPerSecond();
    if (stepsPerSec <= 0) return;
    int32_t periodUs = 1000000 / stepsPerSec;
    gpio_pin_set_dt(&g_en_pin,  1);
    gpio_pin_set_dt(&g_dir_pin, 1);
    static void (*handler)(struct k_timer*) =
        [](struct k_timer* t) {
            gpio_pin_set_dt(&g_step_pin, 1);
            k_busy_wait(2);
            gpio_pin_set_dt(&g_step_pin, 0);
            g_pump.stepperTick();
        };
}

static void stopStepperTimer() {}

static void handleCommand(ParsedCommand cmd)
{
    g_pump.handleCommand(cmd);
    PumpState state = g_pump.getCurrentState();

    switch (cmd.type)
    {
        case CommandType::SET_RATE:
            uart_send("ACK SET_RATE received");
            uart_send("STATUS: idle - send START to begin");
            break;
        case CommandType::START:
            if (state == PumpState::INFUSING)
            {
                uart_send("ACK START");
                uart_send("STATUS: infusing");
            }
            else
                uart_send("ERR: send SET_RATE first");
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
            else
                uart_send("ERR: no active alarm");
            break;
        default:
            uart_send("ERR: unknown command");
            uart_send("Try: SET_RATE <vol> <speed> | START | PAUSE | STOP | blockage | resolved");
            break;
    }

    if (state == PumpState::COMPLETE)
    {
        uart_send("STATUS: complete - full dose delivered!");
        uart_send("Send STOP to reset");
    }
}

static void uart_isr(const struct device* dev, void* user_data)
{
    uart_irq_update(dev);
    while (uart_irq_rx_ready(dev))
    {
        unsigned char byte = 0;
        int ret = uart_fifo_read(dev, &byte, 1);
        if (ret > 0)
        {
            // ------------------------------------------
            // DEBUG: show every byte as hex
            // This tells us what Enter key actually sends
            // 0D = \r    0A = \n
            // ------------------------------------------
            uart_send_hex(byte);

            ring_put(byte);
        }
    }
}

static int setupStepperPins()
{
    if (!device_is_ready(g_step_pin.port) ||
        !device_is_ready(g_dir_pin.port)  ||
        !device_is_ready(g_en_pin.port))
        return -1;
    gpio_pin_configure_dt(&g_step_pin, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_dir_pin,  GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&g_en_pin,   GPIO_OUTPUT_INACTIVE);
    gpio_pin_set_dt(&g_en_pin,   0);
    gpio_pin_set_dt(&g_dir_pin,  0);
    gpio_pin_set_dt(&g_step_pin, 0);
    return 0;
}

int main(void)
{
    if (!device_is_ready(g_uart))
        return -1;

    k_msleep(500);
    setupStepperPins();

    g_alarmManager.addObserver(&g_led);
    g_alarmManager.addObserver(&g_buzzer);

    uart_irq_callback_user_data_set(g_uart, uart_isr, nullptr);
    uart_irq_rx_enable(g_uart);

    uart_send("=== DEBUG MODE ===");
    uart_send("Every byte shown as hex");
    uart_send("0D=CR  0A=LF");
    uart_send("Type anything and press Enter");

    while (true)
    {
        unsigned char byte = 0;
        while (ring_get(&byte))
        {
            if (g_parser.feed((char)byte))
            {
                ParsedCommand cmd = g_parser.parse();
                uart_send("--- LINE RECEIVED ---");
                handleCommand(cmd);
                g_parser.reset();
            }
        }
        k_msleep(10);
    }

    return 0;
}
