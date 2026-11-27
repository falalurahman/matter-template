// Host unit tests for matter_logic::OnOffState — run with: pio test -e native
//
// These cover the behaviour MatterLight relies on: when the hardware listener
// fires, which attribute writes change the state, and the startup on/off
// sequence main.cpp performs.

#include <unity.h>
#include <vector>

#include "OnOffState.h"

using matter_logic::OnOffState;
using matter_logic::isOnOffAttribute;
using matter_logic::kOnOffClusterId;
using matter_logic::kOnOffAttributeId;

// Records every listener call, standing in for the GPIO write in main.cpp.
static std::vector<bool> gEvents;

static void recordEvent(bool on) { gEvents.push_back(on); }

void setUp() { gEvents.clear(); }
void tearDown() {}

// ── Construction ────────────────────────────────────────────────────────────
static void test_defaults_to_off() {
    OnOffState state;
    TEST_ASSERT_FALSE(state.isOn());
}

static void test_initial_state_is_respected() {
    OnOffState state(true);
    TEST_ASSERT_TRUE(state.isOn());
}

// ── apply() ─────────────────────────────────────────────────────────────────
static void test_apply_changes_state_and_notifies() {
    OnOffState state;
    state.onChange(recordEvent);

    TEST_ASSERT_TRUE(state.apply(true));
    TEST_ASSERT_TRUE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(1, gEvents.size());
    TEST_ASSERT_TRUE(gEvents[0]);
}

static void test_apply_same_value_does_not_notify() {
    OnOffState state(true);
    state.onChange(recordEvent);

    TEST_ASSERT_FALSE(state.apply(true));
    TEST_ASSERT_TRUE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(0, gEvents.size());
}

static void test_apply_without_listener_is_safe() {
    OnOffState state;
    TEST_ASSERT_TRUE(state.apply(true));
    TEST_ASSERT_TRUE(state.apply(false));
    TEST_ASSERT_FALSE(state.isOn());
}

static void test_replacing_listener_only_calls_new_one() {
    int oldCalls = 0;
    OnOffState state;
    state.onChange([&oldCalls](bool) { oldCalls++; });
    state.onChange(recordEvent);

    state.apply(true);
    TEST_ASSERT_EQUAL_INT(0, oldCalls);
    TEST_ASSERT_EQUAL_size_t(1, gEvents.size());
}

// ── needsUpdate() ───────────────────────────────────────────────────────────
static void test_needs_update_only_when_value_differs() {
    OnOffState state(false);
    TEST_ASSERT_TRUE(state.needsUpdate(true));
    TEST_ASSERT_FALSE(state.needsUpdate(false));

    state.apply(true);
    TEST_ASSERT_FALSE(state.needsUpdate(true));
    TEST_ASSERT_TRUE(state.needsUpdate(false));
}

// ── Attribute routing ───────────────────────────────────────────────────────
static void test_onoff_ids_match_matter_spec() {
    TEST_ASSERT_EQUAL_HEX32(0x0006, kOnOffClusterId);
    TEST_ASSERT_EQUAL_HEX32(0x0000, kOnOffAttributeId);
}

static void test_is_onoff_attribute() {
    TEST_ASSERT_TRUE(isOnOffAttribute(0x0006, 0x0000));
    TEST_ASSERT_FALSE(isOnOffAttribute(0x0006, 0x4003));  // StartUpOnOff
    TEST_ASSERT_FALSE(isOnOffAttribute(0x0003, 0x0000));  // Identify: IdentifyTime
    TEST_ASSERT_FALSE(isOnOffAttribute(0x0008, 0x0000));  // Level Control: CurrentLevel
}

static void test_controller_write_to_onoff_changes_state() {
    OnOffState state;
    state.onChange(recordEvent);

    TEST_ASSERT_TRUE(state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, true));
    TEST_ASSERT_TRUE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(1, gEvents.size());
}

static void test_write_to_other_attribute_is_accepted_but_ignored() {
    OnOffState state;
    state.onChange(recordEvent);

    // Identify (0x0003) IdentifyTime write: must not switch the light.
    TEST_ASSERT_TRUE(state.handleAttributeWrite(0x0003, 0x0000, true));
    TEST_ASSERT_FALSE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(0, gEvents.size());
}

static void test_repeated_controller_writes_notify_once() {
    OnOffState state;
    state.onChange(recordEvent);

    state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, true);
    state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, true);
    state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, true);
    TEST_ASSERT_EQUAL_size_t(1, gEvents.size());
}

// ── Startup sequence (mirrors setup() in main.cpp) ──────────────────────────
// main.cpp calls setOnOff(true) then setOnOff(false); MatterLight only pushes
// an attribute update when needsUpdate() is true, and the SDK routes the write
// back through handleAttributeWrite(). The light must end up off after exactly
// one ON and one OFF event.
static void test_startup_sequence_turns_on_then_off() {
    OnOffState state(false);
    state.onChange(recordEvent);

    for (bool target : {true, false}) {
        if (state.needsUpdate(target)) {
            state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, target);
        }
    }

    TEST_ASSERT_FALSE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(2, gEvents.size());
    TEST_ASSERT_TRUE(gEvents[0]);
    TEST_ASSERT_FALSE(gEvents[1]);
}

static void test_startup_sequence_when_already_on_still_ends_off() {
    // E.g. the light was left on before a reboot.
    OnOffState state(true);
    state.onChange(recordEvent);

    for (bool target : {true, false}) {
        if (state.needsUpdate(target)) {
            state.handleAttributeWrite(kOnOffClusterId, kOnOffAttributeId, target);
        }
    }

    TEST_ASSERT_FALSE(state.isOn());
    TEST_ASSERT_EQUAL_size_t(1, gEvents.size());
    TEST_ASSERT_FALSE(gEvents[0]);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_defaults_to_off);
    RUN_TEST(test_initial_state_is_respected);
    RUN_TEST(test_apply_changes_state_and_notifies);
    RUN_TEST(test_apply_same_value_does_not_notify);
    RUN_TEST(test_apply_without_listener_is_safe);
    RUN_TEST(test_replacing_listener_only_calls_new_one);
    RUN_TEST(test_needs_update_only_when_value_differs);
    RUN_TEST(test_onoff_ids_match_matter_spec);
    RUN_TEST(test_is_onoff_attribute);
    RUN_TEST(test_controller_write_to_onoff_changes_state);
    RUN_TEST(test_write_to_other_attribute_is_accepted_but_ignored);
    RUN_TEST(test_repeated_controller_writes_notify_once);
    RUN_TEST(test_startup_sequence_turns_on_then_off);
    RUN_TEST(test_startup_sequence_when_already_on_still_ends_off);
    return UNITY_END();
}
