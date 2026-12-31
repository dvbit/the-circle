/**
 * @file primitive.h
 * @brief Base class and concrete primitives for The Circle LED composition.
 *
 * Each primitive renders onto a circular LED buffer using angular coordinates.
 * Strip layout: 0° = 12-o'clock, clockwise to 360°.
 * All angles are in degrees (0–360 float).
 *
 * Threshold modifier: any primitive can optionally override its color based on
 * the bound HA entity value crossing configurable thresholds.
 *
 * Ref: ESPHome addressable light buffer API
 *   https://esphome.io/components/light/index.html#addressable-lambda
 */

#pragma once

#include "esphome/core/color.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace esphome {
namespace the_circle {

// ── Maximum constants ────────────────────────────────────────────────────────
static const int MAX_COLORS = 4;

// ── Primitive type enum ──────────────────────────────────────────────────────
enum PrimitiveType : uint8_t {
  PRIM_NONE = 0,
  PRIM_DOT,
  PRIM_ARC,
  PRIM_TRAIL,
  PRIM_SOLID,
  PRIM_GRADIENT,
  PRIM_SEGMENT,
  PRIM_PULSE,
  PRIM_SPIN,
  PRIM_RAINBOW,
  PRIM_STROBE,
  PRIM_SPARKLE,
  PRIM_COMET,
  PRIM_THRESHOLD,
  // ── Control primitives (non-visual, operate on profile level) ──────
  PRIM_BUZZER,          // 14 – sound alert triggered by HA entity
  PRIM_LUX_GATE,        // 15 – blocks profile if lux > threshold
  PRIM_MMWAVE_GATE,     // 16 – activates profile on mmwave presence
  PRIM_HA_PRESENCE_GATE, // 17 – activates profile on HA presence entity
  // ── Composition primitives (visual, since v3.1) ────────────────────
  PRIM_WHEN,            // 18 – shows the next layers only on a condition
  PRIM_MASK,            // 19 – keeps or turns off an arc of what is below
  PRIM_ROTATE,          // 20 – turns everything below
  PRIM_TICKS,           // 21 – evenly spaced marks
  PRIM_REPEAT,          // 22 – repeats what is below around the ring
  PRIM_WAVE,            // 23 – changes the brightness of what is below
  PRIM_COUNTDOWN,       // 24 – a ring that empties over a set time
  PRIM_SERIES,          // 25 – sectors colored from a list of numbers
  // ── Rule (control, since v3.3) ─────────────────────────────────────
  PRIM_ACTIVATE,        // 26 – shows its profile when an HA entity turns on, off or changes
  PRIM_MAX
};

// ── Threshold modifier config ────────────────────────────────────────────────
// Applied on top of any primitive: overrides color based on bound value.
struct ThresholdConfig {
  bool enabled{false};
  float threshold1{33.0f};   // below this → color[0]
  float threshold2{66.0f};   // below this → color[1], above → color[2]
  Color colors[3]{
      Color(0, 255, 0),   // green  – low zone
      Color(255, 255, 0), // yellow – mid zone
      Color(255, 0, 0)    // red    – high zone
  };
};

// ── Helper: angle → LED index ────────────────────────────────────────────────
// Maps a degree (0–360) to a LED index on a strip of `num_leds`.
// Wraps around at 360° = 0°.
static inline int angle_to_led(float angle_deg, int num_leds) {
  // Normalize to [0, 360)
  float a = fmodf(angle_deg, 360.0f);
  if (a < 0) a += 360.0f;
  return ((int)(a * num_leds / 360.0f)) % num_leds;
}

// ── Helper: LEDs covered by a clockwise arc ──────────────────────────────────
// Number of steps from the first to the last LED. An arc of 360° or more covers
// the whole ring: start and end fall on the same LED, so it needs its own case.
static inline int arc_span(float start_deg, float end_deg, int num_leds) {
  if (end_deg - start_deg >= 360.0f) return num_leds - 1;
  int span = angle_to_led(end_deg, num_leds) - angle_to_led(start_deg, num_leds);
  return span >= 0 ? span : span + num_leds;
}

// ── Base Primitive ───────────────────────────────────────────────────────────
/**
 * Abstract base for all visual primitives.
 * Subclasses implement render() which writes into a Color buffer.
 * The renderer calls render() for each active layer; painter's algorithm
 * means later layers overwrite earlier ones on the same LED.
 */
struct Primitive {
  PrimitiveType type{PRIM_NONE};

  // ── Visual params ──────────────────────────────────────────────────────
  Color colors[MAX_COLORS]{
      Color(255, 255, 255),
      Color(0, 0, 0),
      Color(0, 0, 0),
      Color(0, 0, 0)
  };
  uint8_t intensity{255};       // global brightness scaler 0–255
  float params[8]{0};           // meaning depends on subclass

  // ── HA entity binding ──────────────────────────────────────────────────
  std::string ha_entity_id;     // e.g. "sensor.forno_program_progress"
  float ha_value{0.0f};         // updated by subscription callback
  std::string ha_state_str;     // raw string state from HA (for non-numeric)
  float value_map_min{0.0f};    // HA value range min (maps to 0°/0%)
  float value_map_max{100.0f};  // HA value range max (maps to 360°/100%)
  bool ha_bound{false};         // true when entity_id is set
  bool ha_valid{false};         // false until HA sends a value, and while it is unavailable/unknown

  // ── Threshold modifier ─────────────────────────────────────────────────
  ThresholdConfig threshold;

  // ── Runtime helpers ────────────────────────────────────────────────────

  /**
   * Map the raw HA value to a normalized 0–1 range using value_map_min/max.
   */
  float mapped_value() const {
    if (value_map_max == value_map_min) return 0.0f;
    float v = (ha_value - value_map_min) / (value_map_max - value_map_min);
    return fmaxf(0.0f, fminf(1.0f, v));
  }

  /**
   * Like mapped_value(), but 0 while the entity has no valid value.
   * Ref: docs/SPEC.md – an unavailable entity never draws anything (types 18+)
   */
  float valid_mapped_value() const { return ha_valid ? mapped_value() : 0.0f; }

  /**
   * Receive a new state of the bound entity, also while the profile is not shown.
   * @param state  State as sent by Home Assistant
   * @param value  The same state as a number (-1 if not valid)
   * @param valid  false for unavailable and unknown
   */
  virtual void on_state(const std::string &state, float value, bool valid, uint32_t now_ms) {
    ha_value = value;
    ha_state_str = state;
    ha_valid = valid;
  }

  /**
   * Map the raw HA value to an angle in degrees (0–360).
   */
  float mapped_angle() const {
    return mapped_value() * 360.0f;
  }

  /**
   * Get the effective color considering threshold modifier.
   * If threshold is enabled, returns the threshold color matching the current
   * HA value; otherwise returns colors[color_index].
   */
  Color effective_color(int color_index = 0) const {
    Color c = colors[color_index];
    if (threshold.enabled && ha_bound) {
      float v = ha_value;  // use raw value for threshold comparison
      if (v < threshold.threshold1)
        c = threshold.colors[0];
      else if (v < threshold.threshold2)
        c = threshold.colors[1];
      else
        c = threshold.colors[2];
    }
    return dim(c);
  }

  /// Color of the zone of a value, for the types that do not compare ha_value itself.
  Color zone_color(float v) const {
    return dim(threshold.colors[v < threshold.threshold1 ? 0 : v < threshold.threshold2 ? 1 : 2]);
  }

  /// A color scaled by the intensity.
  Color dim(const Color &c) const {
    return Color(
        (uint8_t)((uint16_t)c.r * intensity / 255),
        (uint8_t)((uint16_t)c.g * intensity / 255),
        (uint8_t)((uint16_t)c.b * intensity / 255)
    );
  }

  /**
   * Render this primitive into a Color buffer.
   * @param buffer   Array of Color, one per LED
   * @param num_leds Total LEDs in the strip
   * @param now_ms   Current time in milliseconds (for animated primitives)
   *
   * Only non-BLACK pixels are written (painter's algorithm):
   * a primitive only writes the LEDs it "owns", leaving others untouched.
   */
  virtual void render(Color *buffer, int num_leds, uint32_t now_ms) = 0;

  /**
   * Whether this is a control primitive (non-visual, profile-level).
   * Control primitives don't render LEDs; they gate/trigger behavior.
   */
  virtual bool is_control() const { return false; }

  /**
   * Evaluate a gate control primitive. Returns true if the profile
   * should be active (or not blocked). Only meaningful for gate types.
   * Default: always allow.
   */
  virtual bool evaluate_gate() const { return true; }

  /**
   * Evaluate a trigger control primitive. Called each loop iteration.
   * Returns true if the trigger fired this cycle.
   * Default: no trigger.
   */
  virtual bool evaluate_trigger(uint32_t now_ms) { return false; }

  virtual ~Primitive() = default;
};

// ═══════════════════════════════════════════════════════════════════════════
// Concrete Primitives – F1: dot, arc, trail, solid
// ═══════════════════════════════════════════════════════════════════════════

/**
 * DOT – Illuminates a single point (or small cluster) at a given angle.
 *
 * params[0] = angle (degrees), overridden by mapped_angle() if ha_bound
 * params[1] = spread (number of additional LEDs on each side, 0 = single LED)
 *
 * colors[0] = dot color
 */
struct DotPrimitive : Primitive {
  DotPrimitive() { type = PRIM_DOT; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    // Determine angle: use HA-mapped angle if bound, else static param
    float angle = ha_bound ? mapped_angle() : params[0];
    int center = angle_to_led(angle, num_leds);
    int spread = (int)params[1];
    Color c = effective_color(0);

    // Write center + spread LEDs on each side
    for (int d = -spread; d <= spread; d++) {
      int idx = (center + d + num_leds) % num_leds;
      buffer[idx] = c;
    }
  }
};

/**
 * ARC – Illuminates an arc from start_angle to end_angle.
 *
 * params[0] = start angle (degrees)
 * params[1] = end angle (degrees)
 * When ha_bound: end angle = start + mapped_angle()
 *
 * colors[0] = arc color
 */
struct ArcPrimitive : Primitive {
  ArcPrimitive() { type = PRIM_ARC; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float start = params[0];
    float end = ha_bound ? (start + mapped_angle()) : params[1];
    Color c = effective_color(0);

    int led_start = angle_to_led(start, num_leds);
    int span = arc_span(start, end, num_leds);

    // Clockwise from start to end, wrapping past the last LED
    for (int i = 0; i <= span; i++)
      buffer[(led_start + i) % num_leds] = c;
  }
};

/**
 * TRAIL – Progress bar from a start angle to an end angle.
 *         Supports solid color or gradient between two colors.
 *
 * params[0] = start angle (degrees, default 0 = 12 o'clock)
 * params[1] = end angle (degrees), overridden by start + mapped_angle() if ha_bound
 * params[2] = color mode: 0 = solid (colors[0]), 1 = gradient (colors[0] → colors[1])
 *
 * colors[0] = solid color / gradient start color
 * colors[1] = gradient end color (only used when params[2] = 1)
 *
 * Ref: Spec – "start configurabile, opzione solid o gradiente tra due colori"
 */
struct TrailPrimitive : Primitive {
  TrailPrimitive() { type = PRIM_TRAIL; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float start_angle = params[0];
    float end_angle = ha_bound ? (start_angle + mapped_angle()) : params[1];
    int mode = (int)params[2];  // 0 = solid, 1 = gradient

    int led_start = angle_to_led(start_angle, num_leds);
    int span = arc_span(start_angle, end_angle, num_leds);
    if (span == 0) return;

    Color c_start = effective_color(0);

    if (mode == 0) {
      // Solid mode: fill with single color
      for (int i = 0; i <= span; i++) {
        int idx = (led_start + i) % num_leds;
        buffer[idx] = c_start;
      }
    } else {
      // Gradient mode: interpolate colors[0] → colors[1]
      Color c_end = Color(
          (uint8_t)((uint16_t)colors[1].r * intensity / 255),
          (uint8_t)((uint16_t)colors[1].g * intensity / 255),
          (uint8_t)((uint16_t)colors[1].b * intensity / 255));

      for (int i = 0; i <= span; i++) {
        int idx = (led_start + i) % num_leds;
        float t = (float)i / (float)span;
        buffer[idx] = Color(
            (uint8_t)(c_start.r + t * (c_end.r - c_start.r)),
            (uint8_t)(c_start.g + t * (c_end.g - c_start.g)),
            (uint8_t)(c_start.b + t * (c_end.b - c_start.b)));
      }
    }
  }
};

/**
 * SOLID – Entire strip filled with one color.
 *
 * No angle params needed.
 * colors[0] = fill color
 */
struct SolidPrimitive : Primitive {
  SolidPrimitive() { type = PRIM_SOLID; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    Color c = effective_color(0);
    for (int i = 0; i < num_leds; i++) {
      buffer[i] = c;
    }
  }
};

// ═══════════════════════════════════════════════════════════════════════════
// Concrete Primitives – F2: gradient, segment, pulse, spin, rainbow,
//                           strobe, sparkle, comet
// ═══════════════════════════════════════════════════════════════════════════

/**
 * GRADIENT – Color gradient across an arc.
 *
 * params[0] = start angle (degrees)
 * params[1] = end angle (degrees)
 * When ha_bound: end = start + mapped_angle()
 *
 * colors[0] = start color
 * colors[1] = end color
 *
 * Ref: Spec – "sfumatura tra due colori su un arco"
 */
struct GradientPrimitive : Primitive {
  GradientPrimitive() { type = PRIM_GRADIENT; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float start = params[0];
    float end = ha_bound ? (start + mapped_angle()) : params[1];

    int led_start = angle_to_led(start, num_leds);
    int span = arc_span(start, end, num_leds);
    if (span == 0) return;

    Color c_start = effective_color(0);
    // End color: apply intensity but not threshold (threshold acts on primary)
    Color c_end = Color(
        (uint8_t)((uint16_t)colors[1].r * intensity / 255),
        (uint8_t)((uint16_t)colors[1].g * intensity / 255),
        (uint8_t)((uint16_t)colors[1].b * intensity / 255));

    // Interpolate across the arc
    for (int i = 0; i <= span; i++) {
      int idx = (led_start + i) % num_leds;
      float t = (float)i / (float)span;
      buffer[idx] = Color(
          (uint8_t)(c_start.r + t * (c_end.r - c_start.r)),
          (uint8_t)(c_start.g + t * (c_end.g - c_start.g)),
          (uint8_t)(c_start.b + t * (c_end.b - c_start.b)));
    }
  }
};

/**
 * SEGMENT – Up to 4 proportional segments filling the strip.
 *
 * params[0..3] = values for segments 1–4 (relative proportions)
 * colors[0..3] = colors for segments 1–4
 *
 * When ha_bound: params[0] is overridden by ha_value (useful for dynamic
 * first segment, e.g. consumption vs production).
 *
 * Ref: Spec – "fino a 4 segmenti proporzionali (tipo torta lineare)"
 */
struct SegmentPrimitive : Primitive {
  SegmentPrimitive() { type = PRIM_SEGMENT; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float vals[4];
    vals[0] = ha_bound ? ha_value : params[0];
    vals[1] = params[1];
    vals[2] = params[2];
    vals[3] = params[3];

    float total = vals[0] + vals[1] + vals[2] + vals[3];
    if (total <= 0.0f) return;

    // Calculate LED counts per segment
    int led_pos = 0;
    for (int seg = 0; seg < 4; seg++) {
      int seg_leds = (int)(vals[seg] * num_leds / total);
      if (seg_leds <= 0) continue;

      Color c = effective_color(seg);
      for (int i = 0; i < seg_leds && led_pos < num_leds; i++) {
        buffer[led_pos++] = c;
      }
    }
  }
};

/**
 * PULSE – Solid color that breathes (sinusoidal fade in/out).
 *
 * params[0] = speed (cycles per minute, default 30)
 * params[1] = min brightness fraction (0.0–1.0, default 0.1)
 * params[2] = max brightness fraction (0.0–1.0, default 1.0)
 *
 * colors[0] = pulse color
 *
 * Ref: Spec – "solid che respira (fade in/out ciclico)"
 */
struct PulsePrimitive : Primitive {
  PulsePrimitive() {
    type = PRIM_PULSE;
    params[0] = 30.0f;  // 30 cycles/min = 2s period
    params[1] = 0.1f;   // min brightness 10%
    params[2] = 1.0f;   // max brightness 100%
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float speed = (params[0] > 0.0f) ? params[0] : 30.0f;
    float min_b = params[1];
    float max_b = params[2];

    // Sinusoidal oscillation: period = 60/speed seconds
    float period_ms = 60000.0f / speed;
    float phase = fmodf((float)now_ms, period_ms) / period_ms;
    // sin produces -1..1, map to min_b..max_b
    float breath = min_b + (max_b - min_b) * (0.5f + 0.5f * sinf(phase * 2.0f * M_PI));

    Color c = effective_color(0);
    Color dimmed = Color(
        (uint8_t)(c.r * breath),
        (uint8_t)(c.g * breath),
        (uint8_t)(c.b * breath));

    for (int i = 0; i < num_leds; i++) {
      buffer[i] = dimmed;
    }
  }
};

/**
 * SPIN – Dot or arc that rotates continuously around the strip.
 *
 * params[0] = spread (LEDs on each side, like dot)
 * params[1] = speed (RPM, revolutions per minute; default 10)
 * params[2] = direction (0 = CW, 1 = CCW)
 *
 * colors[0] = spin color
 *
 * Ref: Spec – "dot/arc rotante, velocità, direzione (CW/CCW)"
 */
struct SpinPrimitive : Primitive {
  SpinPrimitive() {
    type = PRIM_SPIN;
    params[0] = 0.0f;   // spread
    params[1] = 10.0f;  // 10 RPM
    params[2] = 0.0f;   // CW
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float spread = params[0];
    float rpm = (params[1] > 0.0f) ? params[1] : 10.0f;
    bool ccw = (params[2] != 0.0f);

    // Calculate current angle from time
    // angle = (time_in_minutes * rpm) * 360° mod 360°
    float angle = fmodf((float)now_ms / 60000.0f * rpm * 360.0f, 360.0f);
    if (ccw) angle = 360.0f - angle;

    int center = angle_to_led(angle, num_leds);
    int s = (int)spread;
    Color c = effective_color(0);

    for (int d = -s; d <= s; d++) {
      int idx = (center + d + num_leds) % num_leds;
      buffer[idx] = c;
    }
  }
};

/**
 * RAINBOW – Rotating rainbow across the entire strip.
 *
 * params[0] = speed (RPM, default 5)
 *
 * Intensity applies as global brightness.
 * Threshold modifier is ignored (rainbow has its own colors).
 *
 * Ref: Spec – "arcobaleno rotante su tutta la strip"
 */
struct RainbowPrimitive : Primitive {
  RainbowPrimitive() {
    type = PRIM_RAINBOW;
    params[0] = 5.0f;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float rpm = (params[0] > 0.0f) ? params[0] : 5.0f;
    // Offset in hue-space that shifts over time
    float offset = fmodf((float)now_ms / 60000.0f * rpm * 360.0f, 360.0f);

    for (int i = 0; i < num_leds; i++) {
      // Hue: distribute 360° across strip, add time offset
      float hue = fmodf((float)i * 360.0f / (float)num_leds + offset, 360.0f);
      Color c = hsv_to_rgb(hue, 1.0f, (float)intensity / 255.0f);
      buffer[i] = c;
    }
  }

 private:
  /**
   * HSV to RGB conversion.
   * @param h Hue 0–360
   * @param s Saturation 0–1
   * @param v Value 0–1
   * Ref: Standard HSV→RGB algorithm
   */
  static Color hsv_to_rgb(float h, float s, float v) {
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r, g, b;

    if (h < 60)       { r = c; g = x; b = 0; }
    else if (h < 120) { r = x; g = c; b = 0; }
    else if (h < 180) { r = 0; g = c; b = x; }
    else if (h < 240) { r = 0; g = x; b = c; }
    else if (h < 300) { r = x; g = 0; b = c; }
    else              { r = c; g = 0; b = x; }

    return Color(
        (uint8_t)((r + m) * 255),
        (uint8_t)((g + m) * 255),
        (uint8_t)((b + m) * 255));
  }
};

/**
 * STROBE – Flashing on/off at a configurable frequency.
 *
 * params[0] = frequency in Hz (flashes per second, default 2)
 * params[1] = duty cycle 0.0–1.0 (fraction of period that is ON, default 0.5)
 *
 * colors[0] = strobe color
 *
 * Ref: Spec – "lampeggio on/off, colore, frequenza"
 */
struct StrobePrimitive : Primitive {
  StrobePrimitive() {
    type = PRIM_STROBE;
    params[0] = 2.0f;  // 2 Hz
    params[1] = 0.5f;  // 50% duty
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float freq = (params[0] > 0.0f) ? params[0] : 2.0f;
    float duty = params[1];
    if (duty <= 0.0f || duty > 1.0f) duty = 0.5f;

    float period_ms = 1000.0f / freq;
    float phase = fmodf((float)now_ms, period_ms) / period_ms;

    // ON if within duty cycle portion
    if (phase < duty) {
      Color c = effective_color(0);
      for (int i = 0; i < num_leds; i++) {
        buffer[i] = c;
      }
    }
    // OFF phase: leave buffer untouched (black from clear, or lower layer)
  }
};

/**
 * SPARKLE – Random LEDs flicker on and off.
 *
 * params[0] = density (fraction of LEDs lit at any time, 0.0–1.0, default 0.1)
 * params[1] = speed (changes per second, default 10)
 *
 * colors[0] = sparkle color
 *
 * Uses a simple pseudo-random approach seeded by time to avoid
 * storing per-LED state. Each LED's on/off is determined by a hash
 * of its index and a time-based seed.
 *
 * Ref: Spec – "LED casuali che si accendono/spengono"
 */
struct SparklePrimitive : Primitive {
  SparklePrimitive() {
    type = PRIM_SPARKLE;
    params[0] = 0.1f;   // 10% density
    params[1] = 10.0f;  // 10 changes/sec
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float density = params[0];
    if (density <= 0.0f) return;
    if (density > 1.0f) density = 1.0f;

    float speed = (params[1] > 0.0f) ? params[1] : 10.0f;
    // Time-based seed: changes every (1000/speed) ms
    uint32_t seed = (uint32_t)(now_ms * speed / 1000.0f);

    Color c = effective_color(0);
    // Threshold for density: map 0–1 to 0–65535
    uint16_t thresh = (uint16_t)(density * 65535.0f);

    for (int i = 0; i < num_leds; i++) {
      // Simple hash: xorshift-like mixing of index + seed
      uint32_t h = (uint32_t)i * 2654435761u ^ seed * 2246822519u;
      h ^= h >> 16;
      h *= 0x45d9f3b;
      h ^= h >> 16;

      if ((h & 0xFFFF) < thresh) {
        buffer[i] = c;
      }
    }
  }
};

/**
 * COMET – A dot moving around the strip with a fading tail behind it.
 *
 * params[0] = speed (RPM, default 10)
 * params[1] = tail length (in LEDs, default 20)
 * params[2] = direction (0 = CW, 1 = CCW)
 *
 * colors[0] = comet head color (tail fades toward black)
 *
 * Ref: Spec – "dot con coda sfumata, velocità, lunghezza coda, direzione"
 */
struct CometPrimitive : Primitive {
  CometPrimitive() {
    type = PRIM_COMET;
    params[0] = 10.0f;  // 10 RPM
    params[1] = 20.0f;  // 20 LED tail
    params[2] = 0.0f;   // CW
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float rpm = (params[0] > 0.0f) ? params[0] : 10.0f;
    int tail_len = (int)params[1];
    if (tail_len < 1) tail_len = 1;
    bool ccw = (params[2] != 0.0f);

    // Head position from time
    float angle = fmodf((float)now_ms / 60000.0f * rpm * 360.0f, 360.0f);
    if (ccw) angle = 360.0f - angle;
    int head = angle_to_led(angle, num_leds);

    Color c = effective_color(0);

    // Head LED at full brightness
    buffer[head] = c;

    // Tail: LEDs behind the head, fading linearly to black
    for (int t = 1; t <= tail_len; t++) {
      // Behind = opposite direction of travel
      int idx;
      if (ccw) {
        idx = (head + t) % num_leds;            // tail trails CW if head moves CCW
      } else {
        idx = (head - t + num_leds) % num_leds;  // tail trails CCW if head moves CW
      }

      float fade = 1.0f - (float)t / (float)(tail_len + 1);
      buffer[idx] = Color(
          (uint8_t)(c.r * fade),
          (uint8_t)(c.g * fade),
          (uint8_t)(c.b * fade));
    }
  }
};

// ═══════════════════════════════════════════════════════════════════════════
// Concrete Primitives – F3: threshold as standalone primitive
// ═══════════════════════════════════════════════════════════════════════════

/**
 * THRESHOLD (standalone) – Fills the strip with a color determined by
 * the bound HA entity value relative to two thresholds.
 *
 * Can visualize as solid, trail, or dot depending on params[0]:
 *   params[0] = visualization mode (0 = solid, 1 = trail, 2 = dot)
 *   params[1] = spread (for dot mode)
 *
 * ThresholdConfig colors are used directly:
 *   threshold.colors[0] = below threshold1
 *   threshold.colors[1] = between threshold1 and threshold2
 *   threshold.colors[2] = above threshold2
 *
 * Ref: Spec – "primitiva threshold separata, cambia colore per soglie"
 */
struct ThresholdPrimitive : Primitive {
  ThresholdPrimitive() {
    type = PRIM_THRESHOLD;
    // Force threshold enabled by default for this primitive
    threshold.enabled = true;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    if (!ha_bound) return;

    // Determine color from threshold zones
    Color c;
    if (ha_value < threshold.threshold1)
      c = threshold.colors[0];
    else if (ha_value < threshold.threshold2)
      c = threshold.colors[1];
    else
      c = threshold.colors[2];

    // Apply intensity
    c = Color(
        (uint8_t)((uint16_t)c.r * intensity / 255),
        (uint8_t)((uint16_t)c.g * intensity / 255),
        (uint8_t)((uint16_t)c.b * intensity / 255));

    int mode = (int)params[0];

    switch (mode) {
      case 1: {
        // Trail mode: fill 0° to mapped angle with threshold color
        float end_angle = mapped_angle();
        int led_end = angle_to_led(end_angle, num_leds);
        for (int i = 0; i <= led_end && i < num_leds; i++) {
          buffer[i] = c;
        }
        break;
      }
      case 2: {
        // Dot mode: single dot at mapped angle with threshold color
        float angle = mapped_angle();
        int center = angle_to_led(angle, num_leds);
        int spread = (int)params[1];
        for (int d = -spread; d <= spread; d++) {
          int idx = (center + d + num_leds) % num_leds;
          buffer[idx] = c;
        }
        break;
      }
      default: {
        // Solid mode: entire strip with threshold color
        for (int i = 0; i < num_leds; i++) {
          buffer[i] = c;
        }
        break;
      }
    }
  }
};

// ═══════════════════════════════════════════════════════════════════════════
// Composition primitives (v3.1): when, mask, rotate, ticks
// Ref: docs/SPEC.md – "Release 3.1"
// ═══════════════════════════════════════════════════════════════════════════

/**
 * WHEN – Shows the next layers only while a condition is true, or for a set
 *        time after it becomes true. It draws nothing itself: the renderer
 *        skips the layers it controls while is_active() is false.
 *
 * params[0] = layers controlled, counting empty ones (1–9)
 * params[1] = condition: 0 on, 1 off, 2 above, 3 below, 4 any change
 * params[2] = threshold for above and below
 * params[3] = seconds; 0 = as long as the condition is true
 *
 * The entity is required. States arrive for every profile, so the time keeps
 * running if the profile is changed meanwhile.
 */
struct WhenPrimitive : Primitive {
  enum Condition { ON = 0, OFF, ABOVE, BELOW, ANY_CHANGE };
  static constexpr float ANY_CHANGE_SECONDS = 10.0f;  // if no time is given

  WhenPrimitive() {
    type = PRIM_WHEN;
    params[0] = 1;
  }

  int layers() const { return (int) params[0]; }

  uint32_t duration_ms() const {
    float seconds = params[3];
    if (seconds <= 0.0f && (int) params[1] == ANY_CHANGE) seconds = ANY_CHANGE_SECONDS;
    return (uint32_t) (seconds * 1000.0f);
  }

  bool condition_met() const {
    switch ((int) params[1]) {
      case ON:    return ha_value >= 0.5f;
      case OFF:   return ha_value < 0.5f;
      case ABOVE: return ha_value > params[2];
      case BELOW: return ha_value < params[2];
      default:    return false;  // any change: only on_state() can tell
    }
  }

  void on_state(const std::string &state, float value, bool valid, uint32_t now_ms) override {
    // unavailable/unknown never triggers. What was there before is kept, so
    // coming back with the same state does not trigger either.
    if (!valid) {
      ha_valid = false;
      return;
    }
    const bool first = !seen_;
    const bool changed = state != ha_state_str;
    Primitive::on_state(state, value, valid, now_ms);

    const bool met = condition_met();
    const bool triggered = (int) params[1] == ANY_CHANGE ? changed : met && !was_met_;
    seen_ = true;
    was_met_ = met;

    // The first value after a restart never starts a timed alert
    if (first || !triggered || duration_ms() == 0) return;
    ESP_LOGD("the_circle", "When: %s = %s, layers shown for %.1f s",
             ha_entity_id.c_str(), state.c_str(), duration_ms() / 1000.0f);
    started_ms_ = now_ms;  // a new trigger restarts the time
    running_ = true;
  }

  /// Whether the controlled layers are drawn now.
  bool is_active(uint32_t now_ms) {
    const uint32_t duration = duration_ms();
    if (duration == 0) {
      const bool shown = ha_bound && ha_valid && condition_met();
      if (shown != shown_)
        ESP_LOGD("the_circle", "When: %s, layers %s", ha_entity_id.c_str(), shown ? "shown" : "hidden");
      shown_ = shown;
      return shown;
    }
    if (running_ && now_ms - started_ms_ >= duration) {
      running_ = false;
      ESP_LOGD("the_circle", "When: %s, time over", ha_entity_id.c_str());
    }
    return running_;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

 private:
  bool seen_{false};     // a valid value has arrived
  bool was_met_{false};  // the condition with the last valid value
  bool running_{false};  // a timed alert is on
  bool shown_{false};    // last answer without a time, for the log
  uint32_t started_ms_{0};
};

/**
 * MASK – Keeps an arc of what is below and turns off the rest, or the opposite.
 *
 * params[0] = start angle, params[1] = end angle (0–360, clockwise)
 * params[2] = 0 keep the arc, 1 turn off the arc
 * When ha_bound: the value gives the length of the arc from the start angle,
 * from no arc at value_map_min to the full ring at value_map_max.
 */
struct MaskPrimitive : Primitive {
  MaskPrimitive() {
    type = PRIM_MASK;
    params[1] = 360;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float length = ha_bound ? valid_mapped_value() * 360.0f : params[1] - params[0];
    if (length < 0) length += 360.0f;  // past 12 o'clock
    const int count = std::min(num_leds, (int) (length * num_leds / 360.0f + 0.5f));
    const int first = angle_to_led(params[0], num_leds);
    const bool turn_off_arc = (int) params[2] == 1;

    for (int i = 0; i < num_leds; i++) {
      const bool in_arc = i < count;
      if (in_arc == turn_off_arc) buffer[(first + i) % num_leds] = Color(0, 0, 0);
    }
  }
};

/**
 * ROTATE – Turns everything below it.
 *
 * params[0] = fixed angle (-360–360)
 * params[1] = turns per minute (-60–60, negative = anticlockwise)
 * When ha_bound: the value adds 0–360°.
 */
struct RotatePrimitive : Primitive {
  RotatePrimitive() { type = PRIM_ROTATE; }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float turns = params[0] / 360.0f;
    if (ha_bound) turns += valid_mapped_value();
    if (params[1] != 0.0f) {
      // double: a float would move in jerks after some hours of uptime
      const double period_ms = 60000.0 / params[1];
      turns += (float) (fmod((double) now_ms, fabs(period_ms)) / period_ms);
    }
    int shift = (int) floorf(turns * num_leds + 0.5f) % num_leds;
    if (shift < 0) shift += num_leds;
    // The LED at 0 moves to `shift`
    std::rotate(buffer, buffer + (num_leds - shift), buffer + num_leds);
  }
};

/**
 * TICKS – Evenly spaced marks, starting at 12 o'clock.
 *
 * params[0] = marks (1–60)
 * params[1] = a larger mark every so many (0 = none)
 * params[2] = extra LEDs on each side of normal marks
 * params[3] = extra LEDs on each side of larger marks
 *
 * colors[0] = normal marks, colors[1] = larger marks (black = like colors[0])
 */
struct TicksPrimitive : Primitive {
  TicksPrimitive() {
    type = PRIM_TICKS;
    params[0] = 12;
    params[1] = 3;
    params[3] = 1;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    const int marks = std::max(1, (int) params[0]);
    const int every = (int) params[1];
    const Color &second = colors[1];
    const bool has_second = second.r || second.g || second.b;

    // Larger marks last, so that a normal one never covers them
    for (int large = 0; large <= 1; large++) {
      const Color &c = large && has_second ? second : colors[0];
      const Color dimmed = dim(c);
      const int spread = std::min((int) params[large ? 3 : 2], num_leds / 2);
      for (int m = 0; m < marks; m++) {
        if ((every > 0 && m % every == 0) != (large == 1)) continue;
        const int center = m * num_leds / marks;
        for (int d = -spread; d <= spread; d++)
          buffer[(center + d + num_leds) % num_leds] = dimmed;
      }
    }
  }
};

// ═══════════════════════════════════════════════════════════════════════════
// Composition primitives (v3.2): repeat, wave, countdown, series
// Ref: docs/SPEC.md – "Release 3.2"
// ═══════════════════════════════════════════════════════════════════════════

/**
 * REPEAT – Repeats what is below around the ring.
 *
 * params[0] = copies (2–12)
 * params[1] = 0 turned copies of the whole ring (where they meet, the original
 *             wins, then the first copy, and so on)
 *             1 the first slice, from 12 o'clock, again and again
 *             2 the same, with every second slice mirrored
 */
struct RepeatPrimitive : Primitive {
  enum Mode { WHOLE = 0, SLICE, MIRRORED };

  RepeatPrimitive() {
    type = PRIM_REPEAT;
    params[0] = 2;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    const int copies = std::max(1, (int) params[0]);
    const int mode = (int) params[1];

    if (mode == WHOLE) {
      // Shared by all Repeat layers, so memory is taken only once
      static std::vector<Color> below;
      below.assign(buffer, buffer + num_leds);
      for (int i = 0; i < num_leds; i++) {
        for (int k = 0; k < copies; k++) {
          const Color &c = below[(i - k * num_leds / copies + num_leds) % num_leds];
          if (c.r == 0 && c.g == 0 && c.b == 0) continue;
          buffer[i] = c;
          break;
        }
      }
      return;
    }

    // The first slice stays as it is: the others are read from it
    const int first_length = std::max(1, num_leds / copies);
    for (int k = 1; k < copies; k++) {
      const int start = k * num_leds / copies;
      const int length = (k + 1) * num_leds / copies - start;
      for (int i = 0; i < length; i++) {
        const int from = mode == MIRRORED && k % 2 == 1 ? length - 1 - i : i;
        buffer[start + i] = buffer[std::min(from, first_length - 1)];
      }
    }
  }
};

/**
 * WAVE – Changes the brightness of everything below it.
 *
 * params[0] = 0 breathe, 1 blink, 2 follow the entity
 * params[1] = cycles per minute (1–300)
 * params[2] = minimum brightness, params[3] = maximum brightness (0–1)
 * The entity is used only by mode 2, from the minimum at value_map_min to the
 * maximum at value_map_max.
 */
struct WavePrimitive : Primitive {
  enum Mode { BREATHE = 0, BLINK, FOLLOW };

  WavePrimitive() {
    type = PRIM_WAVE;
    params[1] = 30;
    params[2] = 0.1f;
    params[3] = 1;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    float wave;  // 0 = minimum, 1 = maximum
    if ((int) params[0] == FOLLOW) {
      wave = ha_bound ? valid_mapped_value() : 0.0f;
    } else {
      // double: a float would move in jerks after some hours of uptime
      const double period_ms = 60000.0 / fmaxf(1.0f, params[1]);
      const float phase = (float) (fmod((double) now_ms, period_ms) / period_ms);
      wave = (int) params[0] == BLINK ? (phase < 0.5f ? 1.0f : 0.0f)
                                      : 0.5f + 0.5f * sinf(phase * 2.0f * (float) M_PI);
    }
    const float level = params[2] + (params[3] - params[2]) * wave;
    for (int i = 0; i < num_leds; i++) {
      buffer[i] = Color((uint8_t) (buffer[i].r * level), (uint8_t) (buffer[i].g * level),
                        (uint8_t) (buffer[i].b * level));
    }
  }
};

/**
 * COUNTDOWN – A ring that empties over a set time, measured by the board.
 *
 * params[0] = seconds (1–86400)
 * params[1] = start angle (0–360)
 * params[2] = 0 clockwise, 1 anticlockwise: where the dark part grows from the start
 *
 * The entity is required: on starts the time, off cancels it. The state
 * "active" of a Home Assistant timer counts as on.
 * colors[0] = ring; with thresholds, the color follows the percentage left.
 */
struct CountdownPrimitive : Primitive {
  CountdownPrimitive() {
    type = PRIM_COUNTDOWN;
    params[0] = 60;
  }

  void on_state(const std::string &state, float value, bool valid, uint32_t now_ms) override {
    // The board measures the time: it goes on while the entity is unavailable
    if (!valid) {
      ha_valid = false;
      return;
    }
    Primitive::on_state(state, value, valid, now_ms);
    const bool on = value >= 0.5f || state == "active";
    // The first value never starts it: a restart of the board cancels the countdown
    if (seen_ && on && !was_on_) {
      started_ms_ = now_ms;
      running_ = true;
      ESP_LOGD("the_circle", "Countdown: %s, %.0f s", ha_entity_id.c_str(), params[0]);
    } else if (!on && running_) {
      running_ = false;
      ESP_LOGD("the_circle", "Countdown: %s cancelled", ha_entity_id.c_str());
    }
    seen_ = true;
    was_on_ = on;
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    if (!running_) return;
    const float left = 1.0f - (now_ms - started_ms_) / (params[0] * 1000.0f);
    if (left <= 0.0f) {
      running_ = false;
      ESP_LOGD("the_circle", "Countdown: %s, time over", ha_entity_id.c_str());
      return;
    }

    const Color c = threshold.enabled ? zone_color(left * 100.0f) : dim(colors[0]);
    const int start = angle_to_led(params[1], num_leds);
    const int lit = std::min(num_leds, (int) ceilf(left * num_leds));
    const bool anticlockwise = (int) params[2] == 1;
    // Clockwise, the LEDs left are the last ones before the start
    for (int i = 0; i < lit; i++) {
      const int step = anticlockwise ? i : num_leds - 1 - i;
      buffer[(start + step) % num_leds] = c;
    }
  }

 private:
  bool seen_{false};     // a valid value has arrived
  bool was_on_{false};   // the last valid value was on
  bool running_{false};
  uint32_t started_ms_{0};
};

/**
 * SERIES – Colors equal sectors from a list of numbers in one entity, such as
 *          "0.12,0.15,0.31". Square brackets around the list are accepted.
 *
 * params[0] = sectors: 0 = as many as the values, or 2–48
 * params[1] = start angle (0–360)
 *
 * threshold = two limits and three colors, always used.
 * A missing or unreadable value leaves its sector as drawn below.
 */
struct SeriesPrimitive : Primitive {
  static constexpr size_t MAX_VALUES = 48;

  SeriesPrimitive() {
    type = PRIM_SERIES;
    threshold.enabled = true;
  }

  void on_state(const std::string &state, float value, bool valid, uint32_t now_ms) override {
    Primitive::on_state(state, value, valid, now_ms);
    values_.clear();
    if (!valid) return;

    int unreadable = 0;
    size_t from = 0;
    while (from <= state.size() && values_.size() < MAX_VALUES) {
      const size_t to = std::min(state.find(',', from), state.size());
      const std::string item = trim_(state.substr(from, to - from));
      char *end = nullptr;
      float number = strtof(item.c_str(), &end);
      if (item.empty() || *end != '\0' || !std::isfinite(number)) {
        number = NAN;
        if (!item.empty()) unreadable++;
      }
      values_.push_back(number);
      from = to + 1;
    }
    if (unreadable > 0)
      ESP_LOGW("the_circle", "Series: %d unreadable values in %s", unreadable, ha_entity_id.c_str());
  }

  void render(Color *buffer, int num_leds, uint32_t now_ms) override {
    const int count = (int) values_.size();
    const int sectors = params[0] > 0 ? (int) params[0] : count;
    const int start = angle_to_led(params[1], num_leds);
    for (int s = 0; s < std::min(sectors, count); s++) {
      if (std::isnan(values_[s])) continue;
      const Color c = zone_color(values_[s]);
      for (int i = s * num_leds / sectors; i < (s + 1) * num_leds / sectors; i++)
        buffer[(start + i) % num_leds] = c;
    }
  }

 private:
  static std::string trim_(const std::string &s) {
    const size_t first = s.find_first_not_of(" []");
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(" []") - first + 1);
  }

  std::vector<float> values_;  // NAN = missing or unreadable
};

// ═══════════════════════════════════════════════════════════════════════════
// Control Primitives (non-visual, profile-level gates/triggers)
// Stored in control_layers[] per profile, evaluated before rendering.
// ═══════════════════════════════════════════════════════════════════════════

/**
 * BUZZER – Monitors an HA entity; when value goes from 0→1 (or off→on),
 * plays a preset sound sequence via RTTTL.
 *
 * params[0] = sound preset index (0–5):
 *   0 = notify  (2 short beeps)
 *   1 = alert   (3 ascending tones)
 *   2 = alarm   (rapid beeping)
 *   3 = chime   (ding-dong)
 *   4 = success (ascending scale)
 *   5 = error   (descending scale)
 *
 * Binding: ha_entity_id → monitored entity (binary or numeric, triggers on >0.5)
 *
 * Note: actual sound playback is handled by TheCircleComponent which holds
 * the RTTTL output reference. This primitive only signals when to trigger.
 *
 * Ref: Spec – "monitora entità HA, quando diventa true esegue sequenza suoni"
 */
struct BuzzerPrimitive : Primitive {
  BuzzerPrimitive() {
    type = PRIM_BUZZER;
    params[0] = 0;  // default: notify
  }

  bool is_control() const override { return true; }

  // No-op render (control primitive doesn't draw LEDs)
  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

  /**
   * Returns true on rising edge: ha_value crosses 0.5 threshold upward.
   * Resets when value drops back below 0.5.
   */
  bool evaluate_trigger(uint32_t now_ms) override {
    bool active = ha_bound && ha_value >= 0.5f;
    bool fired = active && !prev_active_;
    prev_active_ = active;
    return fired;
  }

  int get_sound_preset() const { return (int)params[0]; }

 private:
  bool prev_active_{false};
};

/**
 * LUX_GATE – Blocks profile rendering if ambient light exceeds threshold.
 * Reads directly from the BH1750 sensor on the device.
 *
 * params[0] = lux threshold (above this → profile blocked, LEDs off)
 *
 * The lux value is injected by TheCircleComponent from the BH1750 sensor.
 * Stored in ha_value for consistency (even though it's a local sensor).
 *
 * Ref: Spec – "monitora luminosità, se superiore a soglia non attiva profilo"
 */
struct LuxGatePrimitive : Primitive {
  LuxGatePrimitive() {
    type = PRIM_LUX_GATE;
    params[0] = 500.0f;  // default: block above 500 lux
  }

  bool is_control() const override { return true; }
  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

  /**
   * Returns true (allow) if lux is below threshold.
   * ha_value is set by the component from the BH1750 sensor.
   */
  bool evaluate_gate() const override {
    float threshold = params[0];
    return ha_value < threshold;
  }
};

/**
 * MMWAVE_GATE – Activates profile on mmWave presence, deactivates on absence.
 * Reads directly from the LD2410 detection_distance sensor.
 *
 * params[0] = max detection distance in cm (default 400).
 *             If detected distance > this, treated as absent.
 *
 * The detection distance is injected by TheCircleComponent from the LD2410.
 * Stored in ha_value.
 * A value of 0 = no detection = absent.
 *
 * Ref: Spec – "attivazione profilo triggerata da presenza mmWave, distanza parametrizzabile"
 */
struct MmwaveGatePrimitive : Primitive {
  MmwaveGatePrimitive() {
    type = PRIM_MMWAVE_GATE;
    params[0] = 400.0f;  // default: 400cm max distance
  }

  bool is_control() const override { return true; }
  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

  /**
   * Returns true (allow) if someone is detected within distance.
   * ha_value is detection_distance in cm from LD2410 (0 = no detection).
   */
  bool evaluate_gate() const override {
    float max_dist = params[0];
    // ha_value = detection_distance; 0 means no target
    if (ha_value <= 0.0f) return false;  // no detection → block
    return ha_value <= max_dist;          // within range → allow
  }
};

/**
 * HA_PRESENCE_GATE – Like mmwave_gate but driven by an HA entity.
 * Useful for room occupancy sensors, person tracking, etc.
 *
 * Binding: ha_entity_id → presence entity
 *   - Binary sensor: on=present, off=absent
 *   - Numeric: >0.5 = present
 *   - String: "home"/"on"/"true" = present (via map_string_state)
 *
 * No params needed (simple on/off gate from HA value).
 *
 * Ref: Spec – "stessa funzionalità mmWave ma collegata a entità HA (es. occupazione stanza)"
 */
struct HaPresenceGatePrimitive : Primitive {
  HaPresenceGatePrimitive() {
    type = PRIM_HA_PRESENCE_GATE;
  }

  bool is_control() const override { return true; }
  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

  /**
   * Returns true (allow) if HA entity indicates presence.
   * ha_value is set by the binding system (numeric or mapped string).
   */
  bool evaluate_gate() const override {
    if (!ha_bound) return true;  // no binding → don't block
    return ha_value >= 0.5f;     // present → allow
  }
};

/**
 * ACTIVATE – Shows the profile it belongs to when an HA entity turns on, turns
 * off or changes.
 * Unlike the other rules it is watched whatever profile is shown.
 *
 * params[0] = seconds: then the previous profile comes back
 *             0  = the profile stays
 *             -1 = the previous profile comes back when the entity changes again
 *                  (not for the trigger CHANGES, which has no way back)
 * params[1] = trigger: 0 turns on, 1 turns off, 2 changes (since v3.4)
 *
 * This primitive only notices the changes; TheCircleComponent switches the
 * profiles, because several rules can be in progress at the same time.
 *
 * Ref: docs/SPEC.md – "Release 3.3", "Release 3.4"
 */
struct ActivatePrimitive : Primitive {
  static constexpr float UNTIL_BACK = -1.0f;
  enum Trigger { TURNS_ON = 0, TURNS_OFF = 1, CHANGES = 2 };

  ActivatePrimitive() { type = PRIM_ACTIVATE; }

  bool is_control() const override { return true; }
  void render(Color *buffer, int num_leds, uint32_t now_ms) override {}

  Trigger trigger() const { return (Trigger) (int) params[1]; }
  bool until_back() const { return params[0] < 0.0f; }
  bool stays() const { return params[0] == 0.0f; }
  uint32_t duration_ms() const { return (uint32_t) (params[0] * 1000.0f); }

  void on_state(const std::string &state, float value, bool valid, uint32_t now_ms) override {
    // unavailable and unknown change nothing: what was there before is kept
    if (!valid) {
      ha_valid = false;
      return;
    }
    Primitive::on_state(state, value, valid, now_ms);
    const bool on = value >= 0.5f;
    // The first value after a restart, or for a new rule, never triggers
    if (seen_ && on != on_ && (trigger() == CHANGES || on == (trigger() == TURNS_ON))) triggered_ = true;
    seen_ = true;
    on_ = on;
  }

  /// Whether the trigger has happened since the last call.
  bool take_trigger() {
    const bool triggered = triggered_;
    triggered_ = false;
    return triggered;
  }

  /// Whether the entity is still in the state that started the rule.
  bool holds() const { return on_ == (trigger() == TURNS_ON); }

  /// What the entity did, for the log.
  const char *event() const { return on_ ? "turned on" : "turned off"; }

 private:
  bool seen_{false};
  bool on_{false};
  bool triggered_{false};
};

// ═══════════════════════════════════════════════════════════════════════════
// Factory function – creates a Primitive subclass by type enum
// ═══════════════════════════════════════════════════════════════════════════

/**
 * Allocate a new Primitive on the heap by type.
 * Returns nullptr for unknown/PRIM_NONE types.
 * Caller owns the pointer.
 */
inline Primitive *create_primitive(PrimitiveType type) {
  switch (type) {
    case PRIM_DOT:              return new DotPrimitive();
    case PRIM_ARC:              return new ArcPrimitive();
    case PRIM_TRAIL:            return new TrailPrimitive();
    case PRIM_SOLID:            return new SolidPrimitive();
    case PRIM_GRADIENT:         return new GradientPrimitive();
    case PRIM_SEGMENT:          return new SegmentPrimitive();
    case PRIM_PULSE:            return new PulsePrimitive();
    case PRIM_SPIN:             return new SpinPrimitive();
    case PRIM_RAINBOW:          return new RainbowPrimitive();
    case PRIM_STROBE:           return new StrobePrimitive();
    case PRIM_SPARKLE:          return new SparklePrimitive();
    case PRIM_COMET:            return new CometPrimitive();
    case PRIM_THRESHOLD:        return new ThresholdPrimitive();
    case PRIM_BUZZER:           return new BuzzerPrimitive();
    case PRIM_LUX_GATE:         return new LuxGatePrimitive();
    case PRIM_MMWAVE_GATE:      return new MmwaveGatePrimitive();
    case PRIM_HA_PRESENCE_GATE: return new HaPresenceGatePrimitive();
    case PRIM_WHEN:             return new WhenPrimitive();
    case PRIM_MASK:             return new MaskPrimitive();
    case PRIM_ROTATE:           return new RotatePrimitive();
    case PRIM_TICKS:            return new TicksPrimitive();
    case PRIM_REPEAT:           return new RepeatPrimitive();
    case PRIM_WAVE:             return new WavePrimitive();
    case PRIM_COUNTDOWN:        return new CountdownPrimitive();
    case PRIM_SERIES:           return new SeriesPrimitive();
    case PRIM_ACTIVATE:         return new ActivatePrimitive();
    default:             return nullptr;
  }
}

// ── Limits of the parameters ─────────────────────────────────────────────────

struct ParamRange {
  float min, max;
  bool whole;  // whole numbers only
};

/// Whether a primitive does nothing useful without an entity.
inline bool needs_entity(const Primitive &prim) {
  return prim.type == PRIM_WHEN || prim.type == PRIM_COUNTDOWN || prim.type == PRIM_SERIES ||
         prim.type == PRIM_ACTIVATE ||
         (prim.type == PRIM_WAVE && (int) prim.params[0] == WavePrimitive::FOLLOW);
}

/**
 * Bring the parameters of a primitive made since v3.1 to the nearest valid value.
 * Types 1–17 are left as they are, so profiles made earlier do not change.
 * @returns a bit for each corrected parameter (bit 0 = param0)
 *
 * Ref: docs/SPEC.md – "Out-of-range parameters are limited to the nearest valid value"
 */
inline uint8_t limit_params(Primitive &prim) {
  static const ParamRange RANGES[][4] = {
      // When: layers, condition, threshold, seconds (at most a day)
      {{1, 9, true}, {0, 4, true}, {-1e9f, 1e9f, false}, {0, 86400, false}},
      // Mask: start, end, mode
      {{0, 360, false}, {0, 360, false}, {0, 1, true}, {0, 0, true}},
      // Rotate: angle, turns per minute
      {{-360, 360, false}, {-60, 60, false}, {0, 0, true}, {0, 0, true}},
      // Ticks: marks, larger mark every, size of normal and larger marks
      {{1, 60, true}, {0, 60, true}, {0, 10, true}, {0, 10, true}},
      // Repeat: copies, mode
      {{2, 12, true}, {0, 2, true}, {0, 0, true}, {0, 0, true}},
      // Wave: mode, cycles per minute, minimum and maximum brightness
      {{0, 2, true}, {1, 300, false}, {0, 1, false}, {0, 1, false}},
      // Countdown: seconds (at most a day), start, direction
      {{1, 86400, false}, {0, 360, false}, {0, 1, true}, {0, 0, true}},
      // Series: sectors, start
      {{0, 48, true}, {0, 360, false}, {0, 0, true}, {0, 0, true}},
  };
  if (prim.type == PRIM_ACTIVATE) {
    // Trigger: 0, 1 or 2; anything else is the default
    const float t = prim.params[1];
    if (t != 1.0f && t != 2.0f) prim.params[1] = 0.0f;
    // Seconds, at most a day; any negative number means "until the entity changes
    // again", which the trigger CHANGES does not have: there the profile stays
    const float v = prim.params[0];
    if (!std::isfinite(v)) prim.params[0] = 0.0f;
    else if (v < 0.0f) prim.params[0] = t == 2.0f ? 0.0f : ActivatePrimitive::UNTIL_BACK;
    else prim.params[0] = fminf(v, 86400.0f);
    return (prim.params[0] != v ? 1 : 0) | (prim.params[1] != t ? 2 : 0);
  }
  if (prim.type < PRIM_WHEN || prim.type > PRIM_SERIES) return 0;

  uint8_t corrected = 0;
  for (int i = 0; i < 4; i++) {
    const ParamRange &range = RANGES[prim.type - PRIM_WHEN][i];
    float v = prim.params[i];
    if (!std::isfinite(v)) v = 0.0f;
    if (range.whole) v = roundf(v);
    v = fmaxf(range.min, fminf(range.max, v));
    if (prim.type == PRIM_SERIES && i == 0 && v == 1.0f) v = 2.0f;  // 0 or 2–48
    if (v != prim.params[i]) {
      prim.params[i] = v;
      corrected |= 1 << i;
    }
  }
  return corrected;
}

}  // namespace the_circle
}  // namespace esphome
