#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "clock.h"
#include "log_format.h"
#include "reading.h"
#include "settings.h"
#include "wifi_flow.h"

using core::WifiFlow;
using core::WifiState;

void setUp() {}
void tearDown() {}

static void expectState(WifiState want, const WifiFlow& flow) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(want), static_cast<int>(flow.state()));
}

void test_average_rounds_and_resets() {
  core::Averager a;
  a.add(20.0f, 50.0f);
  a.add(21.0f, 51.0f);
  a.add(21.0f, 51.0f);
  core::Reading r = a.take(99);
  TEST_ASSERT_EQUAL_INT(207, r.tempC10);
  TEST_ASSERT_EQUAL_INT(507, r.humidity10);
  TEST_ASSERT_EQUAL_UINT32(99, r.uptime);
  TEST_ASSERT_TRUE(a.empty());
}

void test_ring_drops_oldest() {
  core::Ring<int, 3> ring;
  for (int i = 1; i <= 5; ++i) ring.push(i);
  TEST_ASSERT_TRUE(ring.full());
  TEST_ASSERT_EQUAL_INT(3, ring[0]);
  TEST_ASSERT_EQUAL_INT(5, ring[2]);
  ring.popFront();
  TEST_ASSERT_EQUAL_INT(2, ring.size());
  TEST_ASSERT_EQUAL_INT(4, ring[0]);
}

void test_temperature_range_skips_old_readings() {
  core::Ring<core::Reading, 4> ring;
  core::Range range;
  TEST_ASSERT_FALSE(core::tempRange(ring, 0, range));
  ring.push({10, 300, 500});
  ring.push({20, 180, 500});
  ring.push({30, 220, 500});
  TEST_ASSERT_TRUE(core::tempRange(ring, 20, range));
  TEST_ASSERT_EQUAL_INT(180, range.low);
  TEST_ASSERT_EQUAL_INT(220, range.high);
}

void test_whole_degrees() {
  TEST_ASSERT_EQUAL_INT(21, core::wholeDegrees(206, false));
  TEST_ASSERT_EQUAL_INT(70, core::wholeDegrees(210, true));
  TEST_ASSERT_EQUAL_INT(-1, core::wholeDegrees(-10, false));
}

void test_earlier_readings_are_dated() {
  TEST_ASSERT_EQUAL_UINT32(1797961600, core::epochAt(60, 100, 1797961640));
}

void test_csv_rows() {
  char row[64];
  core::Reading r = {120, 215, 480};
  core::csvRow(row, sizeof(row), r, 1797961640);
  TEST_ASSERT_EQUAL_STRING("2026-12-22T17:47:20Z,120,21.5,48.0", row);
  r.tempC10 = -5;
  core::csvRow(row, sizeof(row), r, 0);
  TEST_ASSERT_EQUAL_STRING(",120,-0.5,48.0", row);
}

void test_log_file_names() {
  char name[16];
  core::logFileName(name, sizeof(name), 1797961640);
  TEST_ASSERT_EQUAL_STRING("20261222.csv", name);
  TEST_ASSERT_TRUE(core::isLogFileName(name));
  TEST_ASSERT_TRUE(core::isLogFileName("undated.csv"));
  TEST_ASSERT_FALSE(core::isLogFileName("../wifi.json"));
  TEST_ASSERT_FALSE(core::isLogFileName("2026122x.csv"));
  TEST_ASSERT_FALSE(core::isLogFileName(""));
}

void test_settings_limits() {
  TEST_ASSERT_FALSE(core::validSsid(""));
  TEST_ASSERT_TRUE(core::validSsid("12345678901234567890123456789012"));
  TEST_ASSERT_FALSE(core::validSsid("123456789012345678901234567890123"));
  TEST_ASSERT_TRUE(core::validWifiPassword(""));
  TEST_ASSERT_FALSE(core::validWifiPassword("short"));
  TEST_ASSERT_TRUE(core::validWifiPassword("long enough"));
  TEST_ASSERT_FALSE(core::validLogInterval(9));
  TEST_ASSERT_TRUE(core::validLogInterval(60));
  TEST_ASSERT_FALSE(core::validTimeZone(""));
  TEST_ASSERT_FALSE(core::validDeviceName("line\nbreak"));
}

void test_host_name() {
  char host[25];
  core::hostName(host, sizeof(host), "  Living  Room! ");
  TEST_ASSERT_EQUAL_STRING("living-room", host);
  core::hostName(host, sizeof(host), "!!!");
  TEST_ASSERT_EQUAL_STRING("tempdisplay", host);
}

void test_first_setup() {
  WifiFlow flow;
  flow.begin(false, 0);
  expectState(WifiState::Setup, flow);
  TEST_ASSERT_TRUE(flow.portalOpen());
  TEST_ASSERT_FALSE(flow.update(10, false, false, true).join);

  flow.submit(1000);
  TEST_ASSERT_TRUE(flow.update(1000, false, false, true).join);
  TEST_ASSERT_FALSE(flow.update(1100, false, false, true).join);
  TEST_ASSERT_TRUE(flow.joiningNew());
  TEST_ASSERT_TRUE(flow.update(4000, true, false, true).saveNetwork);
  expectState(WifiState::Connected, flow);
  TEST_ASSERT_TRUE(flow.portalOpen());
  TEST_ASSERT_TRUE(flow.justSetUp(5000));
  flow.update(4000 + WifiFlow::kPortalLinger, true, false, true);
  TEST_ASSERT_FALSE(flow.justSetUp(4000 + WifiFlow::kPortalLinger));
  TEST_ASSERT_FALSE(flow.portalOpen());
}

void test_wrong_password_is_not_saved() {
  WifiFlow flow;
  flow.begin(false, 0);
  flow.submit(0);
  flow.update(0, false, false, true);
  WifiFlow::Actions a = flow.update(500, false, true, true);
  TEST_ASSERT_TRUE(a.restoreNetwork);
  TEST_ASSERT_FALSE(a.saveNetwork);
  expectState(WifiState::Failed, flow);
  TEST_ASSERT_TRUE(flow.portalOpen());
  TEST_ASSERT_FALSE(flow.update(500 + 2 * WifiFlow::kRetryInterval, false, false, false).join);
}

void test_old_link_is_not_taken_for_the_new_network() {
  WifiFlow flow;
  flow.begin(true, 0);
  flow.update(0, false, false, false);
  flow.update(1000, true, false, false);
  flow.submit(2000);
  WifiFlow::Actions a = flow.update(2000, true, false, false);
  TEST_ASSERT_TRUE(a.join);
  TEST_ASSERT_FALSE(a.saveNetwork);
}

void test_missing_network_opens_portal_and_retries() {
  WifiFlow flow;
  flow.begin(true, 0);
  TEST_ASSERT_FALSE(flow.portalOpen());
  TEST_ASSERT_TRUE(flow.update(0, false, false, false).join);
  flow.update(WifiFlow::kConnectTimeout, false, false, false);
  expectState(WifiState::Offline, flow);
  TEST_ASSERT_TRUE(flow.portalOpen());

  uint32_t due = WifiFlow::kConnectTimeout + WifiFlow::kRetryInterval;
  flow.update(due, false, false, true);
  expectState(WifiState::Offline, flow);
  flow.update(due, false, false, false);
  TEST_ASSERT_TRUE(flow.update(due, false, false, false).join);
}

void test_short_dropout_is_ignored() {
  WifiFlow flow;
  flow.begin(true, 0);
  flow.update(0, false, false, false);
  flow.update(1000, true, false, false);
  TEST_ASSERT_FALSE(flow.justSetUp(1000));
  flow.update(1000 + WifiFlow::kDropGrace - 1, false, false, false);
  expectState(WifiState::Connected, flow);
  flow.update(1000 + WifiFlow::kDropGrace, false, false, false);
  expectState(WifiState::Connecting, flow);
}

void test_forget_opens_portal() {
  WifiFlow flow;
  flow.begin(true, 0);
  flow.update(0, false, false, false);
  flow.update(1000, true, false, false);
  flow.forget(2000);
  expectState(WifiState::Setup, flow);
  TEST_ASSERT_TRUE(flow.portalOpen());
  TEST_ASSERT_FALSE(flow.update(2000 + WifiFlow::kRetryInterval, false, false, false).join);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_average_rounds_and_resets);
  RUN_TEST(test_ring_drops_oldest);
  RUN_TEST(test_temperature_range_skips_old_readings);
  RUN_TEST(test_whole_degrees);
  RUN_TEST(test_earlier_readings_are_dated);
  RUN_TEST(test_csv_rows);
  RUN_TEST(test_log_file_names);
  RUN_TEST(test_settings_limits);
  RUN_TEST(test_host_name);
  RUN_TEST(test_first_setup);
  RUN_TEST(test_wrong_password_is_not_saved);
  RUN_TEST(test_old_link_is_not_taken_for_the_new_network);
  RUN_TEST(test_missing_network_opens_portal_and_retries);
  RUN_TEST(test_short_dropout_is_ignored);
  RUN_TEST(test_forget_opens_portal);
  return UNITY_END();
}
