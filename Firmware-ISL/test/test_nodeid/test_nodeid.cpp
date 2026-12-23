#include <unity.h>
#include "nodeid.h"

void setUp(void) {}
void tearDown(void) {}

void test_encode_decode_roundtrip(void) {
    uint8_t blob[3];
    nodeIdEncode(0x0C, blob);        // node C
    TEST_ASSERT_EQUAL_UINT8(0x0C, nodeIdDecode(blob));
}

void test_decode_rejects_bad_magic(void) {
    uint8_t blob[3] = {0x00, 0x0C, 0x00};
    TEST_ASSERT_EQUAL_UINT8(0x00, nodeIdDecode(blob)); // unassigned
}

void test_decode_rejects_bad_checksum(void) {
    uint8_t blob[3];
    nodeIdEncode(0x0C, blob);
    blob[2] ^= 0xFF;                 // corrupt checksum
    TEST_ASSERT_EQUAL_UINT8(0x00, nodeIdDecode(blob));
}

void test_decode_rejects_invalid_id(void) {
    uint8_t blob[3];
    nodeIdEncode(0xFF, blob);        // broadcast is not a valid node id
    TEST_ASSERT_EQUAL_UINT8(0x00, nodeIdDecode(blob));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_decode_roundtrip);
    RUN_TEST(test_decode_rejects_bad_magic);
    RUN_TEST(test_decode_rejects_bad_checksum);
    RUN_TEST(test_decode_rejects_invalid_id);
    return UNITY_END();
}
