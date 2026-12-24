#include <unity.h>

#include "alarm_controller.h"

using cavet::AlarmController;
using cavet::AlarmStatus;
using cavet::SensorInput;

void setUp() {}
void tearDown() {}

void test_zone_debounce_and_nc_no_polarity() {
    AlarmController ctrl;
    ctrl.configure_zone(1, "Front Door", true, 50, false, true);   // NC
    ctrl.configure_zone(2, "Panic Button", false, 50, false, true); // NO

    SensorInput in;
    // Resting: Z1 (NC) loop closed, Z2 (NO) loop open
    in.loop_closed[0] = true;
    in.loop_closed[1] = false;
    ctrl.tick(0, in);
    TEST_ASSERT_FALSE(ctrl.state().zones[0].triggered);
    TEST_ASSERT_FALSE(ctrl.state().zones[1].triggered);

    // Brief 30 ms glitch on Z1 (< 50 ms debounce) must be ignored
    in.loop_closed[0] = false;
    ctrl.tick(10, in);
    ctrl.tick(40, in);
    TEST_ASSERT_FALSE(ctrl.state().zones[0].triggered);
    in.loop_closed[0] = true;
    ctrl.tick(50, in);
    TEST_ASSERT_FALSE(ctrl.state().zones[0].triggered);
    TEST_ASSERT_EQUAL_UINT32(0, ctrl.state().zones[0].trip_count);

    // Sustained open on Z1 (NC) and sustained close on Z2 (NO) for >= 50 ms
    in.loop_closed[0] = false;
    in.loop_closed[1] = true;
    ctrl.tick(100, in);
    ctrl.tick(149, in);
    TEST_ASSERT_FALSE(ctrl.state().zones[0].triggered);
    TEST_ASSERT_FALSE(ctrl.state().zones[1].triggered);

    ctrl.tick(150, in);
    TEST_ASSERT_TRUE(ctrl.state().zones[0].triggered);
    TEST_ASSERT_TRUE(ctrl.state().zones[1].triggered);
    TEST_ASSERT_EQUAL_UINT32(1, ctrl.state().zones[0].trip_count);
    TEST_ASSERT_EQUAL_UINT32(1, ctrl.state().zones[1].trip_count);
}

void test_bypassed_zone_is_ignored_when_armed() {
    AlarmController ctrl;
    ctrl.set_delays(0, 0, 180);
    ctrl.configure_zone(3, "Living PIR", true, 20, true, false);  // bypassed

    SensorInput in;
    ctrl.tick(0, in);
    ctrl.command_arm_away(100);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::ArmedAway), static_cast<int>(ctrl.state().status));

    // Trip bypassed zone 3
    in.loop_closed[2] = false;
    ctrl.tick(200, in);
    ctrl.tick(250, in);
    TEST_ASSERT_TRUE(ctrl.state().zones[2].triggered);
    // Panel must remain ArmedAway and siren must stay off
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::ArmedAway), static_cast<int>(ctrl.state().status));
    TEST_ASSERT_FALSE(ctrl.state().siren_active);
}

void test_full_arming_entry_delay_trigger_siren_cutoff_and_disarm() {
    AlarmController ctrl;
    ctrl.set_delays(10, 5, 180);  // 10s exit, 5s entry, 180s max siren
    ctrl.configure_zone(1, "Front Door", true, 50, false, true);

    SensorInput in;
    ctrl.tick(0, in);

    // Start arming away -> enters Arming during exit delay
    ctrl.command_arm_away(1000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Arming), static_cast<int>(ctrl.state().status));

    // After 9s still Arming
    ctrl.tick(10000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Arming), static_cast<int>(ctrl.state().status));

    // At 10s exit delay elapsed -> ArmedAway
    ctrl.tick(11000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::ArmedAway), static_cast<int>(ctrl.state().status));

    // Open Front Door (Z1) -> debounces after 50 ms -> enters Pending
    in.loop_closed[0] = false;
    ctrl.tick(20000, in);
    ctrl.tick(20050, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Pending), static_cast<int>(ctrl.state().status));
    TEST_ASSERT_FALSE(ctrl.state().siren_active);

    // 4.9s later still Pending
    ctrl.tick(24950, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Pending), static_cast<int>(ctrl.state().status));
    TEST_ASSERT_FALSE(ctrl.state().siren_active);

    // At 5s entry delay elapsed -> Triggered + siren active
    ctrl.tick(25050, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Triggered), static_cast<int>(ctrl.state().status));
    TEST_ASSERT_TRUE(ctrl.state().siren_active);

    // Just before 180s siren cutoff -> siren still active
    ctrl.tick(25050 + 179000, in);
    TEST_ASSERT_TRUE(ctrl.state().siren_active);

    // At 180s siren cutoff -> siren automatically turns off, status stays Triggered
    ctrl.tick(25050 + 180000, in);
    TEST_ASSERT_FALSE(ctrl.state().siren_active);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Triggered), static_cast<int>(ctrl.state().status));

    // Trigger again and verify disarm immediately clears siren and resets state
    ctrl.command_trigger(300000);
    TEST_ASSERT_TRUE(ctrl.state().siren_active);
    ctrl.command_disarm(301000);
    TEST_ASSERT_FALSE(ctrl.state().siren_active);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Disarmed), static_cast<int>(ctrl.state().status));
}

void test_armed_home_ignores_interior_zones_but_triggers_on_perimeter() {
    AlarmController ctrl;
    ctrl.set_delays(0, 0, 180);
    ctrl.configure_zone(1, "Window", true, 10, false, true);    // perimeter
    ctrl.configure_zone(2, "Hall PIR", true, 10, false, false); // interior

    SensorInput in;
    ctrl.tick(0, in);
    ctrl.command_arm_home(100);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::ArmedHome), static_cast<int>(ctrl.state().status));

    // Interior PIR trips -> ignored in armed_home
    in.loop_closed[1] = false;
    ctrl.tick(200, in);
    ctrl.tick(220, in);
    TEST_ASSERT_TRUE(ctrl.state().zones[1].triggered);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::ArmedHome), static_cast<int>(ctrl.state().status));

    // Perimeter window opens -> triggers immediately (entry_delay_s = 0)
    in.loop_closed[0] = false;
    ctrl.tick(300, in);
    ctrl.tick(320, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AlarmStatus::Triggered), static_cast<int>(ctrl.state().status));
    TEST_ASSERT_TRUE(ctrl.state().siren_active);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_zone_debounce_and_nc_no_polarity);
    RUN_TEST(test_bypassed_zone_is_ignored_when_armed);
    RUN_TEST(test_full_arming_entry_delay_trigger_siren_cutoff_and_disarm);
    RUN_TEST(test_armed_home_ignores_interior_zones_but_triggers_on_perimeter);
    return UNITY_END();
}
