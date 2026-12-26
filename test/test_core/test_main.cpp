#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "clock.h"
#include "button.h"
#include "log_format.h"
#include "saved_history.h"
#include "reading.h"
#include "qr.h"
#include "settings.h"
#include "update_code.h"
#include "wifi_flow.h"

using Action = core::WifiFlow::Action;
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
  TEST_ASSERT_FALSE(core::tempRange(ring, 40, 20, range));
  ring.push({10, 300, 500});
  ring.push({20, 180, 500});
  ring.push({30, 220, 500});
  TEST_ASSERT_TRUE(core::tempRange(ring, 40, 20, range));
  TEST_ASSERT_EQUAL_INT(180, range.low);
  TEST_ASSERT_EQUAL_INT(220, range.high);
}

void test_chart_survives_a_power_cut() {
  // Five readings, then two hours without power.
  const uint32_t start = 1798214400;
  core::Ring<core::Reading, 6> before;
  std::vector<core::SavedPoint> flash;
  for (int i = 0; i < 5; ++i) before.push({1000u + i * 300, static_cast<int16_t>(200 + i), 500});
  for (int i = 0; i < 5; ++i) flash.push_back(core::savePoint(before[i], 2200, start + 1200));

  // Back on for 40 s, with one new reading at 5 s, when the time becomes known.
  core::Ring<core::Reading, 6> after;
  after.push({5, 300, 500});
  uint32_t now = start + 1200 + 7200;
  for (int i = 5; i-- > 0;) TEST_ASSERT_TRUE(core::restorePoint(after, flash[i], 40, now, 86400));
  TEST_ASSERT_EQUAL_UINT16(6, after.size());
  for (int i = 0; i < 5; ++i) {
    TEST_ASSERT_EQUAL_INT(200 + i, after[i].tempC10);
    TEST_ASSERT_EQUAL_UINT32(start + i * 300, core::epochAt(after[i].uptime, 40, now));
    TEST_ASSERT_EQUAL_UINT32(7200 + (4 - i) * 300, 40 - after[i].uptime);
  }
  core::Range range;
  TEST_ASSERT_TRUE(core::tempRange(after, 40, 86400, range));
  TEST_ASSERT_EQUAL_INT(200, range.low);

  TEST_ASSERT_FALSE(core::restorePoint(after, flash[0], 40, now, 86400));  // full
  core::Ring<core::Reading, 6> other;
  TEST_ASSERT_FALSE(core::restorePoint(other, flash[0], 40, start + 90000, 86400));  // too old
  TEST_ASSERT_FALSE(core::restorePoint(other, flash[0], 40, start - 10, 86400));     // not yet
  other.push({5, 300, 500});
  TEST_ASSERT_FALSE(core::restorePoint(other, {now - 35, 200, 500}, 40, now, 86400));
}

void test_csv_rows_read_back() {
  for (uint32_t epoch : {1709164799u, 1709251200u, 1735689599u, 1798214435u, 4102444799u}) {
    char row[64];
    core::csvRow(row, sizeof(row), {7, -35, 471}, epoch);
    uint32_t e;
    int16_t temp, humidity;
    TEST_ASSERT_TRUE(core::parseCsvRow(row, e, temp, humidity));
    TEST_ASSERT_EQUAL_UINT32(epoch, e);
    TEST_ASSERT_EQUAL_INT(-35, temp);
    TEST_ASSERT_EQUAL_INT(471, humidity);
    row[strlen(row) - 1] = 0;  // the power went while it was written
    TEST_ASSERT_FALSE(core::parseCsvRow(row, e, temp, humidity));
  }
  uint32_t e;
  int16_t temp, humidity;
  for (const char* bad : {"", core::kCsvHeader, ",60,21.0,47.0", "2026-12-25T10:00:00Z,60,21.0"}) {
    TEST_ASSERT_FALSE(core::parseCsvRow(bad, e, temp, humidity));
  }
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
  TEST_ASSERT_FALSE(core::validDeviceName(""));
  TEST_ASSERT_TRUE(core::validDeviceName("Caf\xc3\xa9"));
}

void test_host_name() {
  char host[25];
  core::hostName(host, sizeof(host), "  Living  Room! ");
  TEST_ASSERT_EQUAL_STRING("living-room", host);
  core::hostName(host, sizeof(host), "Caf\xc3\xa9 2");
  TEST_ASSERT_EQUAL_STRING("caf-2", host);
  core::hostName(host, sizeof(host), "The greenhouse at the back");
  TEST_ASSERT_EQUAL_STRING("the-greenhouse-at-the-ba", host);
  core::hostName(host, sizeof(host), "!!!");
  TEST_ASSERT_EQUAL_STRING("temperature", host);
}

// Feeds the flow one set of inputs at a time.
struct Radio {
  WifiFlow flow;
  WifiFlow::Inputs in = {false, false, false, false, 0};

  void expect(uint32_t now, WifiFlow::Action want) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(want), static_cast<int>(flow.update(now, in)));
  }
  // Starts with saved networks and joins the first one, at time 2000.
  void joinSaved() {
    flow.begin(true, 0);
    expect(0, Action::Scan);
    in.scanDone = true;
    in.candidates = 2;
    expect(500, Action::JoinSaved);
    in.linkUp = true;
    expect(2000, Action::None);
    expectState(WifiState::Connected, flow);
  }
};

void test_first_setup() {
  Radio radio;
  radio.flow.begin(false, 0);
  expectState(WifiState::Setup, radio.flow);
  TEST_ASSERT_TRUE(radio.flow.portalOpen());
  radio.expect(10, Action::None);

  radio.in.portalInUse = true;
  radio.flow.submit(1000);
  radio.expect(1000, Action::JoinNew);
  TEST_ASSERT_TRUE(radio.flow.joiningNew());
  radio.in.linkUp = true;
  radio.expect(4000, Action::Save);
  expectState(WifiState::Connected, radio.flow);
  TEST_ASSERT_TRUE(radio.flow.portalOpen());
  TEST_ASSERT_TRUE(radio.flow.justSetUp(5000));
  radio.expect(4000 + WifiFlow::kPortalLinger, Action::None);
  TEST_ASSERT_FALSE(radio.flow.portalOpen());
  TEST_ASSERT_FALSE(radio.flow.justSetUp(4000 + WifiFlow::kPortalLinger));
}

void test_wrong_password_is_not_saved() {
  Radio radio;
  radio.flow.begin(false, 0);
  radio.flow.submit(0);
  radio.expect(0, Action::JoinNew);
  radio.in.rejected = true;
  radio.expect(2000, Action::None);
  expectState(WifiState::Failed, radio.flow);
  TEST_ASSERT_TRUE(radio.flow.portalOpen());
  radio.expect(2000 + WifiFlow::kRetryInterval, Action::None);
  expectState(WifiState::Failed, radio.flow);
}

void test_old_link_is_not_taken_for_the_new_network() {
  Radio radio;
  radio.joinSaved();
  radio.flow.submit(3000);
  radio.expect(3000, Action::JoinNew);
  radio.expect(3000 + WifiFlow::kSettle - 1, Action::None);
  expectState(WifiState::Connecting, radio.flow);
}

void test_failed_switch_returns_to_a_saved_network() {
  Radio radio;
  radio.joinSaved();
  radio.flow.submit(3000);
  radio.expect(3000, Action::JoinNew);
  radio.in.linkUp = false;
  radio.expect(3000 + WifiFlow::kConnectTimeout, Action::None);
  expectState(WifiState::Failed, radio.flow);
  uint32_t due = 3000 + WifiFlow::kConnectTimeout + WifiFlow::kFailedHold;
  radio.expect(due, Action::None);
  radio.expect(due, Action::Scan);
}

void test_tries_each_saved_network() {
  Radio radio;
  radio.flow.begin(true, 0);
  TEST_ASSERT_FALSE(radio.flow.portalOpen());
  radio.expect(0, Action::Scan);
  radio.expect(100, Action::None);
  radio.in.scanDone = true;
  radio.in.candidates = 2;
  radio.expect(3000, Action::JoinSaved);
  TEST_ASSERT_EQUAL_INT(0, radio.flow.candidate());
  radio.in.rejected = true;
  radio.expect(5000, Action::JoinSaved);
  TEST_ASSERT_EQUAL_INT(1, radio.flow.candidate());
  TEST_ASSERT_FALSE(radio.flow.portalOpen());
  radio.expect(7000, Action::None);
  expectState(WifiState::Offline, radio.flow);
  TEST_ASSERT_TRUE(radio.flow.portalOpen());
}

void test_offline_scans_again_unless_someone_is_setting_up() {
  Radio radio;
  radio.flow.begin(true, 0);
  radio.expect(0, Action::Scan);
  radio.expect(WifiFlow::kScanTimeout, Action::None);
  expectState(WifiState::Offline, radio.flow);

  uint32_t due = WifiFlow::kScanTimeout + WifiFlow::kRetryInterval;
  radio.in.portalInUse = true;
  radio.expect(due, Action::None);
  expectState(WifiState::Offline, radio.flow);
  radio.in.portalInUse = false;
  radio.expect(due, Action::None);
  radio.expect(due, Action::Scan);
}

void test_short_dropout_is_ignored() {
  Radio radio;
  radio.joinSaved();
  TEST_ASSERT_FALSE(radio.flow.justSetUp(2000));
  radio.in.linkUp = false;
  radio.expect(2000 + WifiFlow::kDropGrace - 1, Action::None);
  expectState(WifiState::Connected, radio.flow);
  radio.expect(2000 + WifiFlow::kDropGrace, Action::None);
  radio.expect(2000 + WifiFlow::kDropGrace, Action::Scan);
}

void test_forgetting_the_last_network_opens_portal() {
  Radio radio;
  radio.joinSaved();
  radio.flow.begin(false, 3000);
  expectState(WifiState::Setup, radio.flow);
  TEST_ASSERT_TRUE(radio.flow.portalOpen());
  radio.expect(3000 + WifiFlow::kRetryInterval, Action::None);
}

void test_join_order() {
  const int8_t rssi[] = {-80, 0, -50, 0, -65};
  const bool hidden[] = {false, false, false, true, false};
  uint8_t order[5];
  TEST_ASSERT_EQUAL_INT(4, core::joinOrder(rssi, hidden, 5, order));
  const uint8_t want[] = {2, 4, 0, 3};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(want, order, 4);
}

void test_qr_code() {
  // Made with the Python package segno: version 1, level L, mask 0.
  const uint32_t want[] = {0x1fcb7f, 0x104e41, 0x175b5d, 0x174a5d, 0x17455d, 0x104141, 0x1fd57f,
                           0x001b00, 0x1dfec4, 0x07127f, 0x1ad960, 0x158210, 0x1fd531, 0x001901,
                           0x1fdd4d, 0x105b04, 0x175fd8, 0x174dee, 0x175f8d, 0x1055e7, 0x1fd9a9};
  uint32_t rows[core::kQrSize];
  TEST_ASSERT_TRUE(core::makeQr("HTTP://192.168.4.1", rows));
  TEST_ASSERT_EQUAL_HEX32_ARRAY(want, rows, core::kQrSize);
  TEST_ASSERT_TRUE(core::makeQr("HTTP://192.168.100.142", rows));
  TEST_ASSERT_FALSE(core::makeQr("http://192.168.4.1", rows));
  TEST_ASSERT_FALSE(core::makeQr("HTTP://A-NAME-THAT-IS-TOO-LONG", rows));
}

void test_update_code() {
  core::UpdateCode code;
  TEST_ASSERT_FALSE(code.active(0));
  TEST_ASSERT_FALSE(code.check("", 0));
  code.start(42, 1000);
  TEST_ASSERT_EQUAL_STRING("000042", code.text());
  TEST_ASSERT_FALSE(code.check("42", 1000));
  TEST_ASSERT_TRUE(code.check("000042", 1000));
  TEST_ASSERT_TRUE(code.active(1000 + core::UpdateCode::kLifetime - 1));
  TEST_ASSERT_FALSE(code.check("000042", 1000 + core::UpdateCode::kLifetime));
}

void test_update_code_stops_guessing() {
  core::UpdateCode code;
  code.start(123456, 0);
  for (int i = 0; i < core::UpdateCode::kTries; ++i) TEST_ASSERT_FALSE(code.check("000000", 1));
  TEST_ASSERT_FALSE(code.active(1));
  TEST_ASSERT_FALSE(code.check("123456", 1));
  TEST_ASSERT_FALSE(code.start(123456, 2));
  TEST_ASSERT_TRUE(code.start(123456, 1 + core::UpdateCode::kLockout));
}

void test_new_codes_do_not_give_more_guesses() {
  core::UpdateCode code;
  for (int i = 0; i < core::UpdateCode::kTries; ++i) {
    TEST_ASSERT_TRUE(code.start(123456, i * 1000));
    TEST_ASSERT_FALSE(code.check("000000", i * 1000));
  }
  TEST_ASSERT_FALSE(code.start(123456, 10000));
}

// Holds the button for a time, called every 10 ms as the main loop would.
bool hold(core::HoldTimer& timer, uint32_t& now, uint32_t ms) {
  bool complete = false;
  for (uint32_t end = now + ms; now < end; now += 10) complete = timer.update(true, now) || complete;
  return complete;
}

void test_button_tap() {
  core::TapDetector tap;
  tap.edge(true, 1000);
  tap.edge(false, 1003);  // contact bounce
  tap.edge(true, 1005);
  TEST_ASSERT_FALSE(tap.take());
  tap.edge(false, 1150);
  tap.edge(true, 1152);
  tap.edge(false, 1155);
  TEST_ASSERT_TRUE(tap.take());
  TEST_ASSERT_FALSE(tap.take());

  tap.edge(true, 2000);  // a hold is not a tap
  tap.edge(false, 2000 + core::kTapMax);
  TEST_ASSERT_FALSE(tap.take());
}

void test_button_hold_can_be_cancelled() {
  core::HoldTimer timer;
  uint32_t now = 1000;
  timer.update(false, now);
  TEST_ASSERT_FALSE(hold(timer, now, 900));
  TEST_ASSERT_EQUAL_UINT32(0, timer.holding());
  TEST_ASSERT_FALSE(hold(timer, now, 4000));
  TEST_ASSERT_TRUE(timer.holding() > 4000);
  TEST_ASSERT_FALSE(timer.update(false, now));
  TEST_ASSERT_EQUAL_UINT32(0, timer.holding());
  now += 10;
  TEST_ASSERT_TRUE(hold(timer, now, 5100));
  TEST_ASSERT_FALSE(hold(timer, now, 9000));
}

void test_button_hold_needs_to_be_seen() {
  core::HoldTimer stuck;
  uint32_t now = 0;
  TEST_ASSERT_FALSE(hold(stuck, now, 20000));

  // Two presses either side of a long file download are not a hold.
  core::HoldTimer timer;
  timer.update(false, 1000);
  timer.update(true, 1010);
  TEST_ASSERT_FALSE(timer.update(true, 20000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_average_rounds_and_resets);
  RUN_TEST(test_ring_drops_oldest);
  RUN_TEST(test_temperature_range_skips_old_readings);
  RUN_TEST(test_whole_degrees);
  RUN_TEST(test_earlier_readings_are_dated);
  RUN_TEST(test_csv_rows);
  RUN_TEST(test_csv_rows_read_back);
  RUN_TEST(test_chart_survives_a_power_cut);
  RUN_TEST(test_log_file_names);
  RUN_TEST(test_settings_limits);
  RUN_TEST(test_host_name);
  RUN_TEST(test_first_setup);
  RUN_TEST(test_wrong_password_is_not_saved);
  RUN_TEST(test_old_link_is_not_taken_for_the_new_network);
  RUN_TEST(test_failed_switch_returns_to_a_saved_network);
  RUN_TEST(test_tries_each_saved_network);
  RUN_TEST(test_offline_scans_again_unless_someone_is_setting_up);
  RUN_TEST(test_short_dropout_is_ignored);
  RUN_TEST(test_forgetting_the_last_network_opens_portal);
  RUN_TEST(test_join_order);
  RUN_TEST(test_qr_code);
  RUN_TEST(test_update_code);
  RUN_TEST(test_update_code_stops_guessing);
  RUN_TEST(test_new_codes_do_not_give_more_guesses);
  RUN_TEST(test_button_tap);
  RUN_TEST(test_button_hold_can_be_cancelled);
  RUN_TEST(test_button_hold_needs_to_be_seen);
  return UNITY_END();
}
