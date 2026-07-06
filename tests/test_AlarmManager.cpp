#include "gtest/gtest.h"
#include "AlarmManager.hpp"
#include "LEDNotifier.hpp"
#include "BuzzerNotifier.hpp"
#include "hw_stubs.hpp"

// ══════════════════════════════════════════════════
// TEST GROUP 1: Observer registration
// ══════════════════════════════════════════════════

TEST(AlarmManagerTest, StartsWithZeroObservers)
{
    AlarmManager manager;
    EXPECT_EQ(manager.getObserverCount(), 0);
}

TEST(AlarmManagerTest, AddOneObserver)
{
    AlarmManager manager;
    LEDNotifier  led;

    manager.addObserver(&led);

    EXPECT_EQ(manager.getObserverCount(), 1);
}

TEST(AlarmManagerTest, AddTwoObservers)
{
    AlarmManager   manager;
    LEDNotifier    led;
    BuzzerNotifier buzzer;

    manager.addObserver(&led);
    manager.addObserver(&buzzer);

    EXPECT_EQ(manager.getObserverCount(), 2);
}

TEST(AlarmManagerTest, CannotExceedMaxObservers)
{
    AlarmManager manager;
    LEDNotifier  led;

    // --------------------------------------------------
    // FIX: use number 4 directly instead of MAX_OBSERVERS
    // Avoids the linker error with static const members
    // --------------------------------------------------
    manager.addObserver(&led);
    manager.addObserver(&led);
    manager.addObserver(&led);
    manager.addObserver(&led);   // 4th — fills the list

    // 5th one should be rejected
    bool result = manager.addObserver(&led);

    EXPECT_FALSE(result);
    EXPECT_EQ(manager.getObserverCount(), 4);
}

// ══════════════════════════════════════════════════
// TEST GROUP 2: Alarm trigger
// ══════════════════════════════════════════════════

TEST(AlarmManagerTest, AlarmInactive_AtStart)
{
    AlarmManager manager;
    EXPECT_FALSE(manager.isAlarmActive());
}

TEST(AlarmManagerTest, TriggerAlarm_SetsActive)
{
    AlarmManager manager;
    manager.triggerAlarm();
    EXPECT_TRUE(manager.isAlarmActive());
}

TEST(AlarmManagerTest, TriggerAlarm_TurnsLedOn)
{
    reset_all_stubs();

    AlarmManager manager;
    LEDNotifier  led;

    manager.addObserver(&led);
    manager.triggerAlarm();

    EXPECT_TRUE(led.isLedOn());
    EXPECT_TRUE(g_led_state);
}

TEST(AlarmManagerTest, TriggerAlarm_TurnsBuzzerOn)
{
    reset_all_stubs();

    AlarmManager   manager;
    BuzzerNotifier buzzer;

    manager.addObserver(&buzzer);
    manager.triggerAlarm();

    EXPECT_TRUE(buzzer.isBuzzerOn());
    EXPECT_TRUE(g_buzzer_state);
}

TEST(AlarmManagerTest, TriggerAlarm_NotifiesBothObservers)
{
    reset_all_stubs();

    AlarmManager   manager;
    LEDNotifier    led;
    BuzzerNotifier buzzer;

    manager.addObserver(&led);
    manager.addObserver(&buzzer);
    manager.triggerAlarm();

    EXPECT_TRUE(led.isLedOn());
    EXPECT_TRUE(buzzer.isBuzzerOn());
}

// ══════════════════════════════════════════════════
// TEST GROUP 3: Alarm clear
// ══════════════════════════════════════════════════

TEST(AlarmManagerTest, ClearAlarm_SetsInactive)
{
    AlarmManager manager;
    manager.triggerAlarm();
    manager.clearAlarm();
    EXPECT_FALSE(manager.isAlarmActive());
}

TEST(AlarmManagerTest, ClearAlarm_TurnsLedOff)
{
    reset_all_stubs();

    AlarmManager manager;
    LEDNotifier  led;

    manager.addObserver(&led);
    manager.triggerAlarm();
    manager.clearAlarm();

    EXPECT_FALSE(led.isLedOn());
    EXPECT_FALSE(g_led_state);
}

TEST(AlarmManagerTest, ClearAlarm_TurnsBuzzerOff)
{
    reset_all_stubs();

    AlarmManager   manager;
    BuzzerNotifier buzzer;

    manager.addObserver(&buzzer);
    manager.triggerAlarm();
    manager.clearAlarm();

    EXPECT_FALSE(buzzer.isBuzzerOn());
    EXPECT_FALSE(g_buzzer_state);
}

TEST(AlarmManagerTest, TriggerAndClear_MultipleTimes)
{
    reset_all_stubs();

    AlarmManager   manager;
    LEDNotifier    led;
    BuzzerNotifier buzzer;

    manager.addObserver(&led);
    manager.addObserver(&buzzer);

    // Cycle 1
    manager.triggerAlarm();
    EXPECT_TRUE(manager.isAlarmActive());
    EXPECT_TRUE(led.isLedOn());
    EXPECT_TRUE(buzzer.isBuzzerOn());

    manager.clearAlarm();
    EXPECT_FALSE(manager.isAlarmActive());
    EXPECT_FALSE(led.isLedOn());
    EXPECT_FALSE(buzzer.isBuzzerOn());

    // Cycle 2 — must work again
    manager.triggerAlarm();
    EXPECT_TRUE(manager.isAlarmActive());

    manager.clearAlarm();
    EXPECT_FALSE(manager.isAlarmActive());
}
