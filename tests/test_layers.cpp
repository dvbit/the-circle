// Tests of the composition primitives (types 18-25) and of the data for the card, on a computer:
//   g++ -std=gnu++20 -Itests/stubs -Icomponents/the_circle tests/test_layers.cpp -o /tmp/t && /tmp/t
// Ref: docs/SPEC.md – "Release 3.1", "Release 3.2"
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>
#define private public  // the actions of Home Assistant are private
#include "the_circle.h"

namespace esphome { Flash flash; Preferences prefs; Preferences *global_preferences = &prefs; }
using namespace esphome;
using namespace esphome::the_circle;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #cond); } } while (0)

static const int LEDS = 120;  // 3 degrees each
static light::AddressableLight ring{std::vector<Color>(LEDS)};
static light::LightState ring_state{&ring};
static TheCircleComponent circle;

/// Layer of profile 0 on the ring, white unless told otherwise
static void layer(int index, int type, float p0 = 0, float p1 = 0, float p2 = 0, float p3 = 0,
                  const char *entity = "", int red = 255, float max = 100) {
  circle.on_configure_layer(0, 0, index, type, red, 0, 0, p0, p1, p2, p3, entity, 0, max, 255);
}
static void clear() { for (int i = 0; i < 10; i++) circle.on_clear_layer(0, 0, i); }
static void frame(uint32_t ms = 20) { stub_now += ms; circle.loop(); }
static int lit() { int n = 0; for (auto &c : ring.leds) n += c.r > 0; return n; }
static bool on(int led) { return ring.leds[led].r > 0; }

static void test_when_condition() {
  clear();
  layer(0, PRIM_WHEN, 2, 0, 0, 0, "binary_sensor.a");  // controls layers 1 and 2; 1 is empty
  layer(2, PRIM_DOT, 0);
  layer(3, PRIM_DOT, 180);
  frame(); CHECK(!on(0) && on(60));  // no value yet
  circle.receive("binary_sensor.a", "on");  frame(); CHECK(on(0) && on(60));
  circle.receive("binary_sensor.a", "unavailable"); frame(); CHECK(!on(0));
  circle.receive("binary_sensor.a", "off"); frame(); CHECK(!on(0));

  layer(0, PRIM_WHEN, 2, 1, 0, 0, "binary_sensor.a");  // "off": the last state is known already
  frame(); CHECK(on(0));
  circle.receive("binary_sensor.a", "unknown"); frame(); CHECK(!on(0));

  layer(0, PRIM_WHEN, 2, 2, 20.5, 0, "sensor.t");
  circle.receive("sensor.t", "20.5"); frame(); CHECK(!on(0));
  circle.receive("sensor.t", "20.6"); frame(); CHECK(on(0));
  layer(0, PRIM_WHEN, 2, 3, -5, 0, "sensor.t");
  circle.receive("sensor.t", "-6"); frame(); CHECK(on(0));
  circle.receive("sensor.t", "unavailable"); frame(); CHECK(!on(0));

  const int warnings = stub_warnings;
  layer(0, PRIM_WHEN, 1);  // no entity
  CHECK(stub_warnings == warnings + 1);
  frame(); CHECK(!on(3));
}

static void test_when_timed() {
  clear();
  layer(0, PRIM_WHEN, 1, 0, 0, 5, "binary_sensor.b");
  layer(1, PRIM_SOLID);
  circle.receive("binary_sensor.b", "on");  frame(); CHECK(lit() == 0);  // first value: no alert
  circle.receive("binary_sensor.b", "off"); frame(); CHECK(lit() == 0);
  circle.receive("binary_sensor.b", "on");  frame(); CHECK(lit() == LEDS);
  circle.receive("binary_sensor.b", "off"); frame(4000); CHECK(lit() == LEDS);  // the whole time
  circle.receive("binary_sensor.b", "on");  frame(4000); CHECK(lit() == LEDS);  // restarted
  frame(1500); CHECK(lit() == 0);
  // A lost connection is not a trigger
  circle.receive("binary_sensor.b", "unavailable");
  circle.receive("binary_sensor.b", "on"); frame(); CHECK(lit() == 0);
}

static void test_when_any_change() {
  clear();
  layer(0, PRIM_WHEN, 1, 4, 0, 0, "event.bell");
  layer(1, PRIM_SOLID);
  circle.receive("event.bell", "2026-12-30T10:00:00.000+00:00"); frame(); CHECK(lit() == 0);
  circle.receive("event.bell", "2026-12-30T10:00:09.000+00:00"); frame(); CHECK(lit() == LEDS);
  frame(9900); CHECK(lit() == LEDS);  // 10 seconds if none given
  frame(200);  CHECK(lit() == 0);
  circle.receive("event.bell", "unavailable"); frame(); CHECK(lit() == 0);
  circle.receive("event.bell", "2026-12-30T10:00:09.000+00:00"); frame(); CHECK(lit() == 0);
  // The time runs also while another profile is shown
  circle.on_set_profile(1);
  circle.receive("event.bell", "2026-12-30T10:01:00.000+00:00"); frame(6000); CHECK(lit() == 0);
  circle.on_set_profile(0); frame(); CHECK(lit() == LEDS);
  frame(4100); CHECK(lit() == 0);
}

static void test_when_nested() {
  clear();
  layer(0, PRIM_WHEN, 3, 0, 0, 0, "binary_sensor.c");
  layer(1, PRIM_WHEN, 1, 0, 0, 0, "binary_sensor.d");
  layer(2, PRIM_DOT, 0);
  layer(3, PRIM_DOT, 90);
  layer(4, PRIM_DOT, 180);
  circle.receive("binary_sensor.c", "off"); circle.receive("binary_sensor.d", "on");
  frame(); CHECK(!on(0) && !on(30) && on(60));
  circle.receive("binary_sensor.c", "on"); frame(); CHECK(on(0) && on(30) && on(60));
  circle.receive("binary_sensor.d", "off"); frame(); CHECK(!on(0) && on(30) && on(60));
}

static void test_mask() {
  clear();
  layer(0, PRIM_SOLID);
  layer(1, PRIM_MASK, 0, 90, 0);   frame(); CHECK(lit() == 30 && on(0) && on(29) && !on(30));
  layer(1, PRIM_MASK, 0, 90, 1);   frame(); CHECK(lit() == 90 && !on(0) && on(30));
  layer(1, PRIM_MASK, 270, 90, 0); frame(); CHECK(lit() == 60 && on(90) && on(29) && !on(60));
  layer(1, PRIM_MASK, 0, 360, 0);  frame(); CHECK(lit() == LEDS);
  layer(1, PRIM_MASK, 0, 0, 0, 0, "sensor.oven");
  frame(); CHECK(lit() == 0);
  circle.receive("sensor.oven", "0");   frame(); CHECK(lit() == 0);
  circle.receive("sensor.oven", "50");  frame(); CHECK(lit() == 60);
  circle.receive("sensor.oven", "100"); frame(); CHECK(lit() == LEDS);
  circle.receive("sensor.oven", "unavailable"); frame(); CHECK(lit() == 0);
  layer(2, PRIM_DOT, 0); frame(); CHECK(lit() == 1);  // layers above are not affected
}

static void test_rotate() {
  clear();
  layer(0, PRIM_DOT, 30);
  layer(1, PRIM_ROTATE, 180);  frame(); CHECK(lit() == 1 && on(70));
  layer(1, PRIM_ROTATE, -90);  frame(); CHECK(lit() == 1 && on(100));
  layer(1, PRIM_ROTATE, 0, 0, 0, 0, "sensor.r");
  circle.receive("sensor.r", "25"); frame(); CHECK(on(40));
  circle.receive("sensor.r", "unknown"); frame(); CHECK(on(10));
  // 1 turn per minute, also after 40 days
  stub_now = 40u * 86400u * 1000u; layer(1, PRIM_ROTATE, 0, 1);
  frame(15000); CHECK(on(40)); frame(500); CHECK(on(41));
  layer(1, PRIM_ROTATE, 0, -1); stub_now = 40u * 86400u * 1000u; frame(15000); CHECK(on(100));
}

static void test_ticks() {
  clear();
  layer(0, PRIM_TICKS, 12, 3, 0, 1); frame();
  CHECK(lit() == 8 + 4 * 3);
  CHECK(on(119) && on(0) && on(1) && on(10) && !on(11) && on(29) && on(31));
  CHECK(ring.leds[0].b == 0);
  circle.on_set_layer_color(0, 0, 0, 1, 9, 0, 99); frame();
  CHECK(ring.leds[0].b == 99 && ring.leds[10].b == 0);
  layer(0, PRIM_TICKS, 4, 0, 0, 1); frame(); CHECK(lit() == 4);
}

static void test_repeat() {
  clear();
  layer(0, PRIM_DOT, 30);  // LED 10
  layer(1, PRIM_REPEAT, 3); frame(); CHECK(lit() == 3 && on(10) && on(50) && on(90));
  layer(1, PRIM_REPEAT, 7); frame(); CHECK(lit() == 7);  // 120 is not a multiple of 7
  layer(1, PRIM_REPEAT, 4, 1); frame(); CHECK(lit() == 4 && on(10) && on(40) && on(70) && on(100));
  layer(1, PRIM_REPEAT, 4, 2); frame(); CHECK(lit() == 4 && on(10) && on(49) && on(70) && on(109));
  // The original wins over the copies, and slices use only the first one
  layer(0, PRIM_DOT, 0, 0, 0, 0, "", 200);
  layer(1, PRIM_DOT, 180, 0, 0, 0, "", 100);
  layer(2, PRIM_REPEAT, 2); frame(); CHECK(ring.leds[0].r == 200 && ring.leds[60].r == 100);
  layer(2, PRIM_REPEAT, 2, 1); frame(); CHECK(ring.leds[0].r == 200 && ring.leds[60].r == 200);
}

static void test_wave() {
  clear();
  layer(0, PRIM_SOLID, 0, 0, 0, 0, "", 200);
  layer(1, PRIM_WAVE, 1, 60, 0.5, 1);  // blinks once per second
  stub_now = 60000; frame(100); CHECK(ring.leds[0].r == 200);
  frame(500); CHECK(ring.leds[0].r == 100);
  layer(1, PRIM_WAVE, 0, 60, 0, 1);
  stub_now = 60000; frame(250); CHECK(ring.leds[0].r >= 199);
  frame(500); CHECK(ring.leds[0].r <= 1);
  layer(1, PRIM_WAVE, 2, 30, 0.1, 0.6, "sensor.w");
  circle.receive("sensor.w", "50"); frame(); CHECK(abs(ring.leds[0].r - 70) <= 1);
  circle.receive("sensor.w", "unavailable"); frame(); CHECK(ring.leds[0].r == 20);
  const int warnings = stub_warnings;
  layer(1, PRIM_WAVE, 2, 30, 0.1, 0.6); CHECK(stub_warnings == warnings + 1);
  layer(1, PRIM_WAVE, 0, 30, 0.1, 0.6); CHECK(stub_warnings == warnings + 1);
}

static void test_countdown() {
  clear();
  layer(0, PRIM_COUNTDOWN, 100, 0, 0, 0, "switch.t");
  circle.receive("switch.t", "on");  frame(); CHECK(lit() == 0);  // first value: a restart cancels it
  circle.receive("switch.t", "off"); frame(); CHECK(lit() == 0);
  circle.receive("switch.t", "on");  circle.loop(); frame(16); CHECK(lit() == LEDS);
  frame(25000 - 16); CHECK(lit() == 90 && !on(0) && !on(29) && on(30) && on(119));
  circle.receive("switch.t", "unavailable"); frame(25000); CHECK(lit() == 60);
  circle.receive("switch.t", "on"); circle.on_set_profile(1); frame(25000); CHECK(lit() == 0);
  circle.on_set_profile(0); frame(); CHECK(lit() == 30);
  circle.receive("switch.t", "off"); frame(); CHECK(lit() == 0);

  layer(0, PRIM_COUNTDOWN, 10, 90, 1, 0, "timer.t");
  circle.on_set_threshold(0, 0, 0, 1, 25, 50, 1, 0, 0, 2, 0, 0, 3, 0, 0);
  circle.receive("timer.t", "idle"); circle.receive("timer.t", "active");
  frame(4000); CHECK(lit() == 72 && on(30) && on(101) && !on(29) && !on(102) && ring.leds[30].r == 3);
  frame(2000); CHECK(ring.leds[30].r == 2);
  frame(2000); CHECK(ring.leds[30].r == 1);
  frame(2100); CHECK(lit() == 0);
}

static void test_series() {
  clear();
  layer(0, PRIM_SERIES, 0, 0, 0, 0, "sensor.prices");
  circle.on_set_threshold(0, 0, 0, 1, 0.1, 0.2, 1, 0, 0, 2, 0, 0, 3, 0, 0);
  circle.receive("sensor.prices", "0.05, 0.15,0.25,0.1"); frame();
  CHECK(ring.leds[0].r == 1 && ring.leds[29].r == 1 && ring.leds[30].r == 2 && ring.leds[60].r == 3 && ring.leds[90].r == 2);
  int warnings = stub_warnings;
  circle.receive("sensor.prices", "[0.05,,oops,-1]"); frame();
  CHECK(stub_warnings == warnings + 1 && lit() == 60 && on(0) && !on(30) && !on(60) && on(90));
  circle.receive("sensor.prices", "unknown"); frame(); CHECK(lit() == 0);
  layer(0, PRIM_SERIES, 24, 90, 0, 0, "sensor.prices");
  circle.on_set_threshold(0, 0, 0, 1, 0.1, 0.2, 1, 0, 0, 2, 0, 0, 3, 0, 0);
  circle.receive("sensor.prices", "1,1"); frame(); CHECK(lit() == 10 && on(30) && on(39) && !on(40));
  layer(0, PRIM_SERIES, 2, 0, 0, 0, "sensor.prices");  // fewer sectors than values
  circle.on_set_threshold(0, 0, 0, 1, 0.1, 0.2, 1, 0, 0, 2, 0, 0, 3, 0, 0);
  circle.receive("sensor.prices", "1,1,1"); frame(); CHECK(lit() == LEDS);
}

static void test_limits() {
  clear();
  int before = stub_warnings;
  layer(0, PRIM_TICKS, 0, 99, -1, 11);
  Primitive *p = circle.get_profiles()[0].layers[0][0].primitive;
  CHECK(p->params[0] == 1 && p->params[1] == 60 && p->params[2] == 0 && p->params[3] == 10);
  CHECK(stub_warnings == before + 4);
  layer(0, PRIM_SERIES, 1, 400, 0, 0, "sensor.prices");
  p = circle.get_profiles()[0].layers[0][0].primitive;
  CHECK(p->params[0] == 2 && p->params[1] == 360);
  before = stub_warnings;
  layer(0, PRIM_ROTATE, -360, 60);
  layer(0, PRIM_DOT, 5000, -3);  // types 1-17 are not touched
  p = circle.get_profiles()[0].layers[0][0].primitive;
  CHECK(p->params[0] == 5000 && p->params[1] == -3 && stub_warnings == before);
}

static void test_json() {
  clear();
  CHECK(circle.export_profile(0) == "{\"p\":0,\"n\":\"Profile 1\",\"s\":[],\"cl\":[]}");
  layer(1, PRIM_DOT, 90, 2);
  CHECK(circle.export_profile(0) ==
        "{\"p\":0,\"n\":\"Profile 1\",\"s\":[{\"i\":0,\"l\":[{\"i\":1,\"t\":1,\"c\":[[255,0,0]],\"p\":[90,2,0,0]}]}],\"cl\":[]}");
  layer(1, PRIM_ARC, 0, 0, 0, 0, "sensor.x", 0, 360);
  circle.receive("sensor.x", "12.5");
  circle.on_set_layer_color(0, 0, 1, 2, 1, 2, 3);
  circle.on_set_threshold(0, 0, 1, 1, 10, 20, 0, 1, 2, 3, 4, 5, 6, 7, 8);
  circle.get_profiles()[0].layers[0][1].primitive->intensity = 40;
  CHECK(circle.export_profile(0).find(
        "{\"i\":1,\"t\":2,\"c\":[[0,0,0],[0,0,0],[1,2,3]],\"p\":[0,0,0,0],\"int\":40,\"eid\":\"sensor.x\",\"vx\":360,"
        "\"hv\":12.500,\"th\":{\"on\":1,\"t1\":10,\"t2\":20,\"c\":[[0,1,2],[3,4,5],[6,7,8]]}}") != std::string::npos);
  CHECK(circle.export_profiles_list().find("\"layers\":10,\"types\":26,\"triggers\":3,\"leds\":[120,0,0]") != std::string::npos);
}

// ── Activate rule (type 26, slot 4) ──────────────────────────────────────────
static void rule(int profile, float seconds, const char *entity) {
  circle.on_configure_control_layer(profile, 4, PRIM_ACTIVATE, seconds, entity);
}
static int shown() { frame(); return circle.get_current_profile(); }
static void set(const char *entity, bool on) { circle.receive(entity, on ? "on" : "off"); }

static void test_activate() {
  circle.on_set_profile(0);
  // The first value never triggers, neither after a restart nor for a new rule
  rule(3, 30, "binary_sensor.bell");
  set("binary_sensor.bell", true); CHECK(shown() == 0);
  set("binary_sensor.bell", false); CHECK(shown() == 0);
  rule(3, 30, "binary_sensor.bell");  // the state is known already: still the first value
  // For a time: back at the end, whatever the sensor does; a new trigger restarts it
  set("binary_sensor.bell", true); CHECK(shown() == 3);
  set("binary_sensor.bell", false); frame(20000); CHECK(shown() == 3);
  set("binary_sensor.bell", true); frame(); frame(20000); CHECK(shown() == 3);
  frame(10000); CHECK(shown() == 0);
  set("binary_sensor.bell", false);

  // While on: only a valid "off" ends it, and the saved profile stays the previous one
  rule(4, -1, "binary_sensor.pasta");
  set("binary_sensor.pasta", false);
  set("binary_sensor.pasta", true); CHECK(shown() == 4 && circle.base_profile_ == 0);
  circle.receive("binary_sensor.pasta", "unavailable"); frame(100000); CHECK(shown() == 4);
  set("binary_sensor.pasta", true); CHECK(shown() == 4);

  // Two rules: the last wins, then the other one comes back
  set("binary_sensor.bell", true); CHECK(shown() == 3);
  frame(30000); CHECK(shown() == 4);
  set("binary_sensor.bell", false); set("binary_sensor.bell", true); CHECK(shown() == 3);
  set("binary_sensor.pasta", false); CHECK(shown() == 3);  // the one below ends first
  frame(30000); CHECK(shown() == 0);
  set("binary_sensor.bell", false);

  // By hand: it stays, and the rules wait for the next time the sensor turns on
  set("binary_sensor.pasta", true); CHECK(shown() == 4);
  circle.next_profile(); CHECK(shown() == 5);
  set("binary_sensor.pasta", false); CHECK(shown() == 5);
  set("binary_sensor.pasta", true); CHECK(shown() == 4);
  set("binary_sensor.pasta", false); CHECK(shown() == 5);

  // 0 = it stays, and it is where the other rules go back to
  rule(6, 0, "binary_sensor.night");
  set("binary_sensor.night", false);
  set("binary_sensor.pasta", true); CHECK(shown() == 4);
  set("binary_sensor.night", true); CHECK(shown() == 6 && circle.base_profile_ == 6);
  set("binary_sensor.night", false); set("binary_sensor.pasta", false); CHECK(shown() == 6);
  set("binary_sensor.pasta", true); CHECK(shown() == 4);

  // Changing or removing a rule in progress ends it
  circle.on_clear_control_layer(4, 4); CHECK(shown() == 6);
  set("binary_sensor.bell", true); CHECK(shown() == 3);
  rule(3, 10, "binary_sensor.bell"); CHECK(shown() == 6);

  // On its own profile nothing moves
  circle.on_set_profile(3);
  set("binary_sensor.bell", false); set("binary_sensor.bell", true); CHECK(shown() == 3);
  frame(11000); CHECK(shown() == 3);

  // Values, slot, entity, and the data for the card
  int before = stub_warnings;
  rule(3, -7, "binary_sensor.bell"); CHECK(stub_warnings == before + 1);
  CHECK(circle.export_profile(3).find("{\"i\":4,\"t\":26,\"c\":[[255,255,255]],\"p\":[-1,0,0,0],\"eid\":\"binary_sensor.bell\"") != std::string::npos);
  rule(3, 100000, "binary_sensor.bell"); CHECK(circle.activate_rule_(3)->params[0] == 86400);
  before = stub_warnings;
  rule(2, 5, ""); CHECK(stub_warnings == before + 1);
  circle.on_configure_control_layer(2, 0, PRIM_ACTIVATE, 5, "a.b");  // wrong slot
  circle.on_configure_control_layer(2, 4, PRIM_BUZZER, 0, "a.b");
  CHECK(stub_warnings == before + 3 && circle.profiles_[2].control_layers[0].primitive == nullptr);

  // A presence rule on an entity already known works at once
  circle.on_configure_control_layer(3, 3, PRIM_HA_PRESENCE_GATE, 0, "binary_sensor.bell");
  CHECK(circle.profiles_[3].evaluate_gates());
  for (int p = 2; p <= 6; p++) for (int c = 3; c < 5; c++) circle.on_clear_control_layer(p, c);
  circle.on_set_profile(0);
}

static void rule(int profile, int trigger, float seconds, const char *entity) {
  circle.on_configure_activate_rule(profile, trigger, seconds, entity);
}

static void test_activate_triggers() {
  const char *lamp = "switch.lamp";
  circle.on_set_profile(1);
  // Turns off: the first value never triggers, turning on does not either
  rule(3, 1, 0, lamp);
  set(lamp, false); CHECK(shown() == 1);
  set(lamp, true); CHECK(shown() == 1);
  circle.receive(lamp, "unavailable"); CHECK(shown() == 1);
  set(lamp, true); CHECK(shown() == 1);
  set(lamp, false); CHECK(shown() == 3 && circle.base_profile_ == 3);  // it stays
  set(lamp, true); CHECK(shown() == 3);

  // Turns off, until it turns on again; unavailable does not end it
  circle.on_set_profile(1);
  rule(3, 1, -1, lamp);
  set(lamp, false); CHECK(shown() == 3 && circle.base_profile_ == 1);
  circle.receive(lamp, "unavailable"); frame(100000); CHECK(shown() == 3);
  set(lamp, false); CHECK(shown() == 3);
  set(lamp, true); CHECK(shown() == 1);

  // Turns off, for a time
  rule(3, 1, 10, lamp);
  set(lamp, false); CHECK(shown() == 3);
  set(lamp, true); CHECK(shown() == 3);
  frame(10000); CHECK(shown() == 1);

  // Changes: both ways, each change restarts the time
  rule(3, 2, 10, lamp);
  set(lamp, true); CHECK(shown() == 1);  // the same state again is no change
  set(lamp, false); CHECK(shown() == 3);
  frame(8000); set(lamp, true); frame(); frame(8000); CHECK(shown() == 3);
  frame(2000); CHECK(shown() == 1);
  // on, unavailable, off is a change; on, unavailable, on is not
  circle.receive(lamp, "unavailable"); set(lamp, true); CHECK(shown() == 1);
  circle.receive(lamp, "unavailable"); set(lamp, false); CHECK(shown() == 3);
  frame(10000); CHECK(shown() == 1);

  // Two profiles, one for on and one for off
  rule(3, 1, 0, lamp); rule(4, 0, 0, lamp);
  set(lamp, true); CHECK(shown() == 4);
  set(lamp, false); CHECK(shown() == 3);

  // Limits: "changes" has no way back; an unknown trigger is "turns on"
  int before = stub_warnings;
  rule(3, 2, -1, lamp); CHECK(circle.activate_rule_(3)->stays());
  rule(3, 7, 5, lamp); CHECK(circle.activate_rule_(3)->trigger() == ActivatePrimitive::TURNS_ON);
  CHECK(stub_warnings == before + 2);
  rule(3, 1, -1, lamp);
  CHECK(circle.export_profile(3).find("\"t\":26,\"c\":[[255,255,255]],\"p\":[-1,1,0,0]") != std::string::npos);
  CHECK(circle.export_profiles_list().find("\"types\":26,\"triggers\":3") != std::string::npos);
  rule(3, 30, lamp); CHECK(circle.activate_rule_(3)->trigger() == ActivatePrimitive::TURNS_ON);  // the 3.3 action
  circle.on_clear_control_layer(3, 4); circle.on_clear_control_layer(4, 4);
  circle.on_set_profile(0);
}

static void test_pads_and_block() {
  auto pads = [](int a, int b, uint32_t gap = 100) {
    circle.pad_pressed(a, 1); frame(gap); circle.pad_pressed(b, -1); frame(1100);
  };
  auto &light = ring_state.remote_values;
  clear();
  layer(0, PRIM_SOLID);
  circle.on_set_profile(0);
  light.on = true;

  // One pad acts after the wait, once; a bounce of the same pad is not a pair
  circle.pad_pressed(1, 1); frame(200); CHECK(shown() == 0);
  circle.pad_pressed(1, 1); frame(60); CHECK(shown() == 1);
  frame(300); CHECK(shown() == 1 && circle.on_pad_.count == 1);
  circle.pad_pressed(2, -1); frame(260); CHECK(shown() == 0);
  // Too far apart: two single presses
  pads(1, 2, 300); CHECK(shown() == 0 && !circle.is_blocked() && circle.on_pad_.count == 4);

  // Two pads: off, blocked, same profile. A third finger does nothing
  CHECK(lit() == LEDS);
  circle.pad_pressed(1, 1); frame(100); circle.pad_pressed(2, -1); frame(100); circle.pad_pressed(3, 1);
  frame(1100);
  CHECK(circle.is_blocked() && !light.on && shown() == 0 && lit() == 0);
  CHECK(circle.on_pads_off_.count == 1 && circle.on_pad_.count == 4);

  // Blocked: black even if switched on, one pad and the rules do nothing
  light.on = true; frame(); CHECK(lit() == 0);
  light.on = false;
  circle.pad_pressed(1, 1); frame(300); CHECK(shown() == 0 && circle.on_pad_.count == 4);
  rule(3, 0, -1, "binary_sensor.presence");
  circle.on_configure_control_layer(0, 0, PRIM_BUZZER, 1, "binary_sensor.ring");
  set("binary_sensor.ring", false);
  set("binary_sensor.presence", false); set("binary_sensor.presence", true); set("binary_sensor.ring", true);
  CHECK(shown() == 0 && !circle.buzzer_playing_);

  // It survives a restart
  static TheCircleComponent restarted;
  restarted.setup(); CHECK(restarted.is_blocked());

  // Two pads again: on, last profile chosen; the lost triggers do not come back
  pads(3, 4); CHECK(!circle.is_blocked() && light.on && shown() == 0 && lit() == LEDS);
  CHECK(circle.on_pads_on_.count == 1 && !circle.buzzer_playing_);
  set("binary_sensor.presence", false); set("binary_sensor.presence", true); CHECK(shown() == 3);

  // Off during a rule: back on with the profile chosen by hand, not the one of the rule
  pads(1, 2); CHECK(circle.is_blocked()); pads(1, 2); CHECK(shown() == 0);
  // Switched off by Home Assistant, not blocked: two pads switch on
  light.on = false; pads(1, 2); CHECK(light.on && !circle.is_blocked());

  // From Home Assistant: no sound, and unblocking does not switch on
  const int sounds = circle.on_pads_on_.count + circle.on_pads_off_.count;
  circle.set_blocked(true); CHECK(!light.on);
  circle.on_set_profile(1); CHECK(circle.is_blocked() && circle.base_profile_ == 1);  // kept for later
  circle.set_blocked(false); CHECK(!light.on);
  CHECK(circle.on_pads_on_.count + circle.on_pads_off_.count == sounds);
  circle.on_clear_control_layer(3, 4); circle.on_clear_control_layer(0, 0);
  circle.on_set_profile(0);
}

int main() {
  circle.set_strip(0, &ring_state);
  circle.setup();
  test_when_condition();
  test_when_timed();
  test_when_any_change();
  test_when_nested();
  test_mask();
  test_rotate();
  test_ticks();
  test_repeat();
  test_wave();
  test_countdown();
  test_series();
  test_limits();
  test_json();
  test_activate();
  test_activate_triggers();
  test_pads_and_block();
  puts(failures ? "FAILED" : "all checks passed");
  return failures ? 1 : 0;
}
