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
  CHECK(circle.export_profiles_list().find("\"layers\":10,\"types\":25,\"leds\":[120,0,0]") != std::string::npos);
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
  puts(failures ? "FAILED" : "all checks passed");
  return failures ? 1 : 0;
}
