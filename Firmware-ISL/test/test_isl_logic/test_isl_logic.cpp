#include <unity.h>
#include "isl_logic.h"

void setUp(void) {}
void tearDown(void) {}

void test_slot_offset_spreads_nodes_across_interval(void) {
    // 2 nodes, 5000 ms interval -> node 0 at 0 ms, node 1 at 2500 ms.
    TEST_ASSERT_EQUAL_UINT32(0,    islBeaconSlotOffset(0, 2, 5000));
    TEST_ASSERT_EQUAL_UINT32(2500, islBeaconSlotOffset(1, 2, 5000));
    // 3 nodes -> 0, ~1666, ~3333 ms.
    TEST_ASSERT_EQUAL_UINT32(0,    islBeaconSlotOffset(0, 3, 5000));
    TEST_ASSERT_EQUAL_UINT32(1666, islBeaconSlotOffset(1, 3, 5000));
    TEST_ASSERT_EQUAL_UINT32(3332, islBeaconSlotOffset(2, 3, 5000));
}

void test_slot_offset_zero_nodes_is_safe(void) {
    TEST_ASSERT_EQUAL_UINT32(0, islBeaconSlotOffset(0, 0, 5000));
}

void test_node_id_validity(void) {
    TEST_ASSERT_TRUE(islNodeIdValid(0x0A));   // A
    TEST_ASSERT_TRUE(islNodeIdValid(0x0C));   // C
    TEST_ASSERT_TRUE(islNodeIdValid(0x23));   // Z
    TEST_ASSERT_FALSE(islNodeIdValid(0x00));  // unassigned
    TEST_ASSERT_FALSE(islNodeIdValid(0xFF));  // broadcast
    TEST_ASSERT_FALSE(islNodeIdValid(0x09));  // below A
}

void test_node_id_letter_roundtrip(void) {
    TEST_ASSERT_EQUAL_UINT8(0x0A, islNodeIdFromLetter('A'));
    TEST_ASSERT_EQUAL_UINT8(0x0B, islNodeIdFromLetter('b'));   // lowercase ok
    TEST_ASSERT_EQUAL_UINT8(0x00, islNodeIdFromLetter('1'));   // invalid
    TEST_ASSERT_EQUAL_CHAR('A', islNodeIdToLetter(0x0A));
    TEST_ASSERT_EQUAL_CHAR('C', islNodeIdToLetter(0x0C));
    TEST_ASSERT_EQUAL_CHAR('?', islNodeIdToLetter(0xFF));
}

void test_should_relay(void) {
    const uint8_t SELF = 0x0A, OTHER = 0x0B, BCAST = 0xFF;
    TEST_ASSERT_TRUE (islShouldRelay(OTHER, SELF, false)); // for someone else
    TEST_ASSERT_FALSE(islShouldRelay(SELF,  SELF, false)); // for me
    TEST_ASSERT_FALSE(islShouldRelay(BCAST, SELF, false)); // broadcast
    TEST_ASSERT_FALSE(islShouldRelay(OTHER, SELF, true));  // beacon, never relay
}

void test_duplicate_id_guard(void) {
    // Same logical id, different chip -> duplicate (impersonation/collision).
    TEST_ASSERT_TRUE(islIsDuplicateId(0x0A, 0x1111, 0x0A, 0x2222));
    // Same id, same chip -> that's just our own beacon echoed, not a dup.
    TEST_ASSERT_FALSE(islIsDuplicateId(0x0A, 0x2222, 0x0A, 0x2222));
    // Different id -> not our problem.
    TEST_ASSERT_FALSE(islIsDuplicateId(0x0B, 0x1111, 0x0A, 0x2222));
}

/* Watchdog parameters used by the firmware (mirrored here for the tests). */
#define WD_STALL_MS      20000u
#define WD_TX_FAIL_LIMIT 3u
#define WD_COOLDOWN_MS   10000u

static bool wedged(uint32_t rx_age_ms, uint16_t tx_fail_streak,
                   uint32_t ms_since_last_reinit) {
    return islRadioLooksWedged(rx_age_ms, tx_fail_streak, ms_since_last_reinit,
                               WD_STALL_MS, WD_TX_FAIL_LIMIT, WD_COOLDOWN_MS);
}

void test_watchdog_healthy_link_is_not_wedged(void) {
    // Fresh rx (2 s ago), no tx failures, well past cooldown -> healthy.
    TEST_ASSERT_FALSE(wedged(2000, 0, 60000));
}

void test_watchdog_tx_fail_streak_flags_wedge(void) {
    // Beacons failing in a row (CHIP_NOT_FOUND) is the primary wedge signal.
    TEST_ASSERT_FALSE(wedged(2000, WD_TX_FAIL_LIMIT - 1, 60000)); // not yet
    TEST_ASSERT_TRUE (wedged(2000, WD_TX_FAIL_LIMIT,     60000)); // wedged
}

void test_watchdog_rx_stall_flags_wedge(void) {
    // Link was up then went silent past the stall window.
    TEST_ASSERT_FALSE(wedged(WD_STALL_MS - 1, 0, 60000)); // still within window
    TEST_ASSERT_TRUE (wedged(WD_STALL_MS,     0, 60000)); // stalled
}

void test_watchdog_never_received_is_not_a_stall(void) {
    // Alone on the link: nothing to hear is not a wedge. Only tx failures flag it.
    TEST_ASSERT_FALSE(wedged(UINT32_MAX, 0, 60000));
    TEST_ASSERT_TRUE (wedged(UINT32_MAX, WD_TX_FAIL_LIMIT, 60000));
}

void test_watchdog_cooldown_throttles_reinit(void) {
    // Just re-initialized: even a clear wedge waits out the cooldown.
    TEST_ASSERT_FALSE(wedged(UINT32_MAX, WD_TX_FAIL_LIMIT, WD_COOLDOWN_MS - 1));
    TEST_ASSERT_TRUE (wedged(UINT32_MAX, WD_TX_FAIL_LIMIT, WD_COOLDOWN_MS));
}

void test_watchdog_limits_of_zero_disable_each_path(void) {
    // tx_fail_limit = 0 disables the tx path; stall_ms = 0 disables the rx path.
    TEST_ASSERT_FALSE(islRadioLooksWedged(99999, 99, 60000, 0,     0, 10000));
    // stall path alone still fires when enabled.
    TEST_ASSERT_TRUE (islRadioLooksWedged(99999, 0,  60000, 20000, 0, 10000));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_slot_offset_spreads_nodes_across_interval);
    RUN_TEST(test_slot_offset_zero_nodes_is_safe);
    RUN_TEST(test_node_id_validity);
    RUN_TEST(test_node_id_letter_roundtrip);
    RUN_TEST(test_should_relay);
    RUN_TEST(test_duplicate_id_guard);
    RUN_TEST(test_watchdog_healthy_link_is_not_wedged);
    RUN_TEST(test_watchdog_tx_fail_streak_flags_wedge);
    RUN_TEST(test_watchdog_rx_stall_flags_wedge);
    RUN_TEST(test_watchdog_never_received_is_not_a_stall);
    RUN_TEST(test_watchdog_cooldown_throttles_reinit);
    RUN_TEST(test_watchdog_limits_of_zero_disable_each_path);
    return UNITY_END();
}
