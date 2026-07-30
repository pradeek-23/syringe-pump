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

TEST(AlarmManagerTest, AddNullObserver)
{
    AlarmManager manager;

    EXPECT_TRUE(manager.addObserver(nullptr));
    EXPECT_EQ(manager.getObserverCount(), 1);
}
TEST(AlarmManagerTest, TriggerAlarmWithNullObserver)
{
    AlarmManager manager;

    manager.addObserver(nullptr);

    manager.triggerAlarm();

    EXPECT_TRUE(manager.isAlarmActive());
}
TEST(AlarmManagerTest, ClearAlarmWithNullObserver)
{
    AlarmManager manager;

    manager.addObserver(nullptr);

    manager.triggerAlarm();
    manager.clearAlarm();

    EXPECT_FALSE(manager.isAlarmActive());
}

// --------------------------------------------------
// checkPressure() — LPS22HB occlusion detection
// --------------------------------------------------

TEST(AlarmManagerTest, CheckPressure_AbovePressureThreshold_ReturnsTrue)
{
    AlarmManager manager;

    // PRESSURE_THRESHOLD = 101, so 102 should trip it
    EXPECT_TRUE(manager.checkPressure(102));
}

TEST(AlarmManagerTest, CheckPressure_AtPressureThreshold_ReturnsFalse)
{
    AlarmManager manager;

    // Comparison is strictly ">", so exactly at threshold should NOT trip
    EXPECT_FALSE(manager.checkPressure(101));
}

TEST(AlarmManagerTest, CheckPressure_BelowPressureThreshold_ReturnsFalse)
{
    AlarmManager manager;

    EXPECT_FALSE(manager.checkPressure(50));
}

TEST(AlarmManagerTest, CheckPressure_AboveThreshold_ButAlarmAlreadyActive_ReturnsFalse)
{
    AlarmManager manager;

    manager.triggerAlarm();   // m_alarmActive = true

    // Even though pressure is above threshold, the alarm is
    // already latched active, so checkPressure() should not
    // re-trigger — it should return false.
    EXPECT_FALSE(manager.checkPressure(150));
}

TEST(IAlarmObserverTest, PolymorphicDeleteExercisesVirtualDestructor) {
    IAlarmObserver* obs = new LEDNotifier(); // or BuzzerNotifier, or a test mock
    delete obs; // deletion through base pointer triggers the deleting destructor path
}