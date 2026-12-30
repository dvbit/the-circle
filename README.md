# The Circle – ESPHome Composable LED Ring Component

[Documentazione in italiano](README.it.md) · [Specification](docs/SPEC.md) · [Lovelace card](https://github.com/dvbit/the-circle-card)

<p align="center"><img src="images/the-circle.svg" width="260" alt="Two LED rings showing a rainbow, a comet and a clock hand"></p>

<p align="center"><em>25 composable primitives · 10 named profiles · runtime HA binding · 4 control layers</em></p>

## Overview

The Circle is an ESPHome external component that turns 3 concentric circular LED strips into a composable notification and clock display system. Visual effects are built from **13 visual primitives** and **4 control primitives**, composed into **profiles** with up to 10 visual layers per strip + 4 profile-level control layers, and dynamically bound to Home Assistant entities at runtime — no recompilation needed.

## Panoramica

The Circle è un componente esterno ESPHome che trasforma 3 strip LED circolari concentriche in un sistema componibile di notifiche e orologio. Gli effetti visivi sono costruiti da **13 primitive visive** e **4 primitive di controllo**, composte in **profili** con fino a 10 layer visivi per strip + 4 control layer a livello di profilo, collegabili dinamicamente a entità Home Assistant a runtime — senza ricompilare.

---

## Hardware

| Strip | Chip | LEDs | GPIO | Index |
|-------|------|------|------|-------|
| Inner Aura | SK9822 | 263 | D16/D17 (SPI) | 0 |
| Outer Aura | APA102 | 133 | D19/D18 (SPI) | 1 |
| Inner Glow (optional) | SK6812 RGBW | 111 | D26 | 2 |

All strips start at **12-o'clock (0°)** and run **clockwise** to 360°.

Additional hardware: LD2410 mmWave (presence/distance), BH1750 (ambient light), piezo buzzer (GPIO23), 4× capacitive touch pads (Left/Right/OK/Esc), BLE proxy.

---

## Installation

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/dvbit/the-circle
    components: [the_circle]
```

---

## Architecture

```
┌──────────────────────────────────────────────────┐
│ Home Assistant                                    │
│  ├─ entity states ──→ subscribe_homeassistant     │
│  ├─ services ──────→ register_service             │
│  └─ template sensors (clock angles)               │
└──────────────┬──────────────────────┬─────────────┘
               │                      │
          HA values             configure_layer
               │                set_profile ...
               ▼
┌──────────────────────────────────────────────────┐
│ TheCircleComponent (ESP32)                        │
│  ├─ Profiles[10]                                  │
│  │   ├─ Visual Layers[3 strips][10 layers]        │
│  │   │   └─ Primitive (dot/arc/when/mask/...)      │
│  │   └─ Control Layers[4]                         │
│  │       └─ buzzer / lux_gate / mmwave / ha_gate  │
│  ├─ Renderer (painter's algorithm, ~60fps)        │
│  ├─ Local sensors (BH1750, LD2410, buzzer)        │
│  ├─ Flash persistence (NVS)                       │
│  ├─ JSON export (action responses)                │
│  └─ UI entities (select/number/text)              │
└──────────────────────────────────────────────────┘
```

---

## Visual Primitives (1–13)

These render LEDs on the circular strips. Each can be bound to an HA entity and optionally has a **threshold modifier** that overrides color based on value zones.

Common parameters for all visual primitives:

| Parameter | Field | Description |
|-----------|-------|-------------|
| Primary color | `color_r`, `color_g`, `color_b` | RGB color (0–255) |
| Additional colors | via `set_layer_color` service | Up to 4 color slots (0–3) |
| Intensity | `intensity` | Global brightness (0–255) |
| HA binding | `entity_id` | HA entity to read value from |
| Value mapping | `value_min`, `value_max` | Maps entity range to 0°–360° |
| Threshold | via `set_threshold` service | Color override by value zones |

---

### 1. Dot (type: 1)

<img src="images/dot.svg" width="120" alt="dot primitive"/>

A single point or small cluster of LEDs at a specific angle on the ring.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Angle | `param0` | Position in degrees (0–360), overridden by entity | 0 |
| Spread | `param1` | LEDs lit on each side of center (0 = single LED) | 0 |

**Example: Hour hand dot (red, wide)**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0          # Inner Aura
    layer: 0
    type: 1            # dot
    color_r: 255
    color_g: 0
    color_b: 0
    param0: 0          # angle from entity
    param1: 3          # 3 LEDs each side = 7 LED cluster
    param2: 0
    param3: 0
    entity_id: "sensor.the_circle_clock_hour_angle"
    value_min: 0
    value_max: 360
    intensity: 255
```

---

### 2. Arc (type: 2)

<img src="images/arc.svg" width="120" alt="arc primitive"/>

An arc spanning from a start angle to an end angle. Handles wrap-around (e.g. 350°→30°).

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Start | `param0` | Start angle in degrees | 0 |
| End | `param1` | End angle in degrees; if HA-bound, end = start + mapped_angle | 0 |

**Example: Fixed orange arc from 1 o'clock to 5 o'clock**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 1          # Outer Aura
    layer: 0
    type: 2            # arc
    color_r: 255
    color_g: 102
    color_b: 0
    param0: 30         # start: 30°
    param1: 150        # end: 150°
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 360
    intensity: 200
```

---

### 3. Trail (type: 3)

<img src="images/trail.svg" width="120" alt="trail primitive"/>

A progress bar from a configurable start angle to an end angle. Supports solid color or gradient between two colors. Handles wrap-around (e.g. 300°→60°).

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Start angle | `param0` | Start position in degrees | 0 |
| End angle | `param1` | End position; if HA-bound, end = start + mapped_angle | 0 |
| Color mode | `param2` | 0 = solid (`colors[0]`), 1 = gradient (`colors[0]` → `colors[1]`) | 0 |

When `param2` = 1, set the gradient end color via `set_layer_color` with `color_index: 1`.

**Example 1: Solid dishwasher progress (0–100% → 0°–360°)**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 5
    strip: 0
    layer: 0
    type: 3            # trail
    color_r: 0
    color_g: 128
    color_b: 255
    param0: 0          # start: 0° (12 o'clock)
    param1: 0          # end: from entity
    param2: 0          # solid mode
    param3: 0
    entity_id: "sensor.lavastoviglie_program_progress"
    value_min: 0
    value_max: 100
    intensity: 255
```

**Example 2: Gradient oven progress (green→red, starting at 6 o'clock)**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 0
    type: 3            # trail
    color_r: 0         # gradient start: green
    color_g: 255
    color_b: 0
    param0: 180        # start: 180° (6 o'clock)
    param1: 0          # end: from entity
    param2: 1          # gradient mode
    param3: 0
    entity_id: "sensor.forno_program_progress"
    value_min: 0
    value_max: 100
    intensity: 255
# Set gradient end color (red)
- action: esphome.the_circle_set_layer_color
  data:
    profile: 4
    strip: 0
    layer: 0
    color_index: 1
    r: 255
    g: 0
    b: 0
```

---

### 4. Solid (type: 4)

<img src="images/solid.svg" width="120" alt="solid primitive"/>

The entire strip filled with a single color. Useful as a background layer.

No angle parameters needed.

**Example: Dim purple background**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 2          # Inner Glow
    layer: 0
    type: 4            # solid
    color_r: 80
    color_g: 0
    color_b: 120
    param0: 0
    param1: 0
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 100
```

---

### 5. Gradient (type: 5)

<img src="images/gradient.svg" width="120" alt="gradient primitive"/>

A smooth color transition between two colors across an arc.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Start | `param0` | Start angle | 0 |
| End | `param1` | End angle; if HA-bound, end = start + mapped_angle | 0 |

Uses `colors[0]` for start color and `colors[1]` for end color.

**Example: Red-to-blue gradient across half the ring**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 0
    type: 5            # gradient
    color_r: 255       # start: red
    color_g: 0
    color_b: 0
    param0: 0          # start angle
    param1: 180        # end angle
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 360
    intensity: 255
# Set end color (blue)
- action: esphome.the_circle_set_layer_color
  data:
    profile: 0
    strip: 0
    layer: 0
    color_index: 1
    r: 0
    g: 0
    b: 255
```

---

### 6. Segment (type: 6)

<img src="images/segment.svg" width="120" alt="segment primitive"/>

Up to 4 proportional segments filling the strip. Each segment's arc length is proportional to its value relative to the total.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Value 1 | `param0` | Segment 1 value; if HA-bound, overridden by entity | 0 |
| Value 2 | `param1` | Segment 2 value | 0 |
| Value 3 | `param2` | Segment 3 value | 0 |
| Value 4 | `param3` | Segment 4 value | 0 |

Uses `colors[0..3]` for each segment.

**Example: Energy consumption/production/import/export**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 3
    strip: 0
    layer: 0
    type: 6            # segment
    color_r: 255       # segment 1 (consumption): red
    color_g: 0
    color_b: 0
    param0: 0
    param1: 0
    param2: 0
    param3: 0
    entity_id: "sensor.consumo"
    value_min: 0
    value_max: 10000
    intensity: 255
- action: esphome.the_circle_set_layer_color
  data: { profile: 3, strip: 0, layer: 0, color_index: 1, r: 0, g: 255, b: 0 }     # production: green
- action: esphome.the_circle_set_layer_color
  data: { profile: 3, strip: 0, layer: 0, color_index: 2, r: 0, g: 0, b: 255 }     # import: blue
- action: esphome.the_circle_set_layer_color
  data: { profile: 3, strip: 0, layer: 0, color_index: 3, r: 255, g: 255, b: 0 }   # export: yellow
```

---

### 7. Pulse (type: 7)

<img src="images/pulse.svg" width="120" alt="pulse primitive"/>

The entire strip breathes (sinusoidal fade in/out) with one color.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Speed | `param0` | Cycles per minute | 30 |
| Min brightness | `param1` | Minimum brightness fraction (0.0–1.0) | 0.1 |
| Max brightness | `param2` | Maximum brightness fraction (0.0–1.0) | 1.0 |

**Example: Slow white breathing on Outer Aura**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 2
    strip: 1
    layer: 0
    type: 7            # pulse
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 20         # 20 cycles/min (3s period)
    param1: 0.05       # fade to 5%
    param2: 1.0        # up to 100%
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 180
```

---

### 8. Spin (type: 8)

<img src="images/spin.svg" width="120" alt="spin primitive"/>

A dot or small cluster that rotates continuously around the ring.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Spread | `param0` | LEDs on each side | 0 |
| Speed | `param1` | Revolutions per minute (RPM) | 10 |
| Direction | `param2` | 0 = clockwise, 1 = counter-clockwise | 0 |

**Example: Orange spinner at 15 RPM**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 3
    type: 8            # spin
    color_r: 255
    color_g: 170
    color_b: 0
    param0: 2          # spread = 2
    param1: 15         # 15 RPM
    param2: 0          # clockwise
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 9. Rainbow (type: 9)

<img src="images/rainbow.svg" width="120" alt="rainbow primitive"/>

A full-spectrum rainbow distributed across the strip, rotating over time.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Speed | `param0` | RPM of rotation | 5 |

Ignores color settings (uses HSV spectrum). Intensity controls overall brightness.

**Example: Slow rainbow on Inner Glow**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 2          # Inner Glow
    layer: 0
    type: 9            # rainbow
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 3          # 3 RPM
    param1: 0
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 200
```

---

### 10. Strobe (type: 10)

<img src="images/strobe.svg" width="120" alt="strobe primitive"/>

The entire strip flashes on and off at a configurable frequency.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Frequency | `param0` | Flashes per second (Hz) | 2 |
| Duty cycle | `param1` | Fraction of period that is ON (0.0–1.0) | 0.5 |

**Example: Fast white strobe (alert)**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 7
    strip: 0
    layer: 0
    type: 10           # strobe
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 5          # 5 Hz
    param1: 0.3        # 30% duty (short flashes)
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 11. Sparkle (type: 11)

<img src="images/sparkle.svg" width="120" alt="sparkle primitive"/>

Random LEDs flicker on and off across the strip, creating a twinkling effect.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Density | `param0` | Fraction of LEDs lit at any time (0.0–1.0) | 0.1 |
| Speed | `param1` | Pattern changes per second | 10 |

**Example: Sparse warm white twinkle**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 2
    layer: 1
    type: 11           # sparkle
    color_r: 255
    color_g: 200
    color_b: 100
    param0: 0.05       # 5% density
    param1: 8          # 8 changes/sec
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 200
```

---

### 12. Comet (type: 12)

<img src="images/comet.svg" width="120" alt="comet primitive"/>

A dot moving around the ring with a fading tail behind it.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Speed | `param0` | RPM | 10 |
| Tail length | `param1` | Number of LEDs in the tail | 20 |
| Direction | `param2` | 0 = CW, 1 = CCW | 0 |

**Example: Cyan comet with long tail**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 0
    type: 12           # comet
    color_r: 0
    color_g: 255
    color_b: 200
    param0: 8          # 8 RPM
    param1: 30         # 30 LED tail
    param2: 0          # clockwise
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 13. Threshold (type: 13)

<img src="images/threshold.svg" width="120" alt="threshold primitive"/>

Standalone primitive that changes color based on the bound entity's value crossing two thresholds. Can visualize as solid, trail, or dot.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Mode | `param0` | 0 = solid, 1 = trail, 2 = dot | 0 |
| Spread | `param1` | For dot mode: LEDs on each side | 0 |

Threshold colors are set via `set_threshold` service. Requires HA binding.

**Example: Temperature indicator — green/yellow/red**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 1
    layer: 0
    type: 13           # threshold
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 1          # trail mode
    param1: 0
    param2: 0
    param3: 0
    entity_id: "sensor.temperature_salon"
    value_min: 15
    value_max: 35
    intensity: 200
- action: esphome.the_circle_set_threshold
  data:
    profile: 6
    strip: 1
    layer: 0
    enabled: 1
    threshold1: 20     # below 20°C → green
    threshold2: 28     # above 28°C → red
    r0: 0
    g0: 255
    b0: 0
    r1: 255
    g1: 255
    b1: 0
    r2: 255
    g2: 0
    b2: 0
```

### Threshold Modifier

Any visual primitive (1–13) can also have a threshold modifier enabled via `set_threshold`. This overrides the primitive's color based on the bound entity value without changing the primitive type.

---

## Control Primitives (14–17)

Control primitives are **non-visual** and operate at **profile level** (not per-strip). They gate or trigger behavior for the entire profile. Each profile has 4 control layer slots.

| Slot | Type | ID | Function |
|------|------|----|----------|
| 0 | Buzzer | 14 | Plays sound when HA entity triggers |
| 1 | Lux Gate | 15 | Blocks profile if ambient light too high |
| 2 | mmWave Gate | 16 | Activates profile on physical presence |
| 3 | HA Presence Gate | 17 | Activates profile on HA presence entity |

**Gate logic:** if ANY gate returns "blocked", all strips render black. Gates are evaluated every frame before rendering.

Control layers are configured via `configure_control_layer` service (not `configure_layer`).

---

### 14. Buzzer (type: 14, slot: 0)

<img src="images/buzzer.svg" width="120" alt="buzzer primitive"/>

Monitors an HA entity. When the value transitions from off→on (rising edge), plays a preset sound sequence through the piezo buzzer.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Sound preset | `param0` | Preset index (0–5, see table below) | 0 |

| Preset | Name | Description |
|--------|------|-------------|
| 0 | notify | 2 short beeps |
| 1 | alert | 3 ascending tones |
| 2 | alarm | 6 rapid beeps |
| 3 | chime | Ding-dong |
| 4 | success | Ascending scale (C-E-G-C) |
| 5 | error | Descending scale |

Requires `entity_id` binding. Triggers once per rising edge (re-triggers when entity goes off→on again).

**Example: Chime when oven finishes**
```yaml
- action: esphome.the_circle_configure_control_layer
  data:
    profile: 4
    slot: 0            # buzzer slot
    type: 14           # buzzer
    param0: 3          # preset: chime
    entity_id: "binary_sensor.forno_finito"
```

---

### 15. Lux Gate (type: 15, slot: 1)

<img src="images/lux_gate.svg" width="120" alt="lux gate primitive"/>

Reads the BH1750 ambient light sensor directly. If lux exceeds the threshold, the profile is blocked (all LEDs off). Useful to disable LEDs during daytime.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Lux threshold | `param0` | Maximum lux before blocking | 500 |

No HA binding needed — reads from local BH1750 sensor.

**Example: Disable profile if room brightness > 300 lux**
```yaml
- action: esphome.the_circle_configure_control_layer
  data:
    profile: 1
    slot: 1            # lux gate slot
    type: 15           # lux_gate
    param0: 300        # threshold: 300 lux
    entity_id: ""
```

---

### 16. mmWave Gate (type: 16, slot: 2)

<img src="images/mmwave_gate.svg" width="120" alt="mmwave gate primitive"/>

Reads the LD2410 detection distance directly. Activates the profile only when someone is detected within the configured maximum distance. When no one is present, the profile is blocked (LEDs off).

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Max distance | `param0` | Maximum detection distance in cm | 400 |

No HA binding needed — reads from local LD2410 sensor. A distance of 0 means no target detected.

**Example: Show clock only when someone is within 2 meters**
```yaml
- action: esphome.the_circle_configure_control_layer
  data:
    profile: 1
    slot: 2            # mmwave gate slot
    type: 16           # mmwave_gate
    param0: 200        # max 200 cm
    entity_id: ""
```

---

### 17. HA Presence Gate (type: 17, slot: 3)

<img src="images/ha_presence_gate.svg" width="120" alt="ha presence gate primitive"/>

Like mmWave Gate but driven by a Home Assistant entity. Useful for room occupancy sensors, person trackers, or any binary/presence entity.

No custom parameters — the gate is open when the entity value ≥ 0.5 (on/home/true) and closed when < 0.5 (off/not_home/false).

String states are automatically mapped: `home`→1, `not_home`→0, `on`→1, `off`→0, etc.

**Example: Show profile only when room is occupied**
```yaml
- action: esphome.the_circle_configure_control_layer
  data:
    profile: 1
    slot: 3            # ha presence gate slot
    type: 17           # ha_presence_gate
    param0: 0
    entity_id: "binary_sensor.occupazione_pranzo"
```

---

## Composition Primitives (18–25)

Types 18–21 since v3.1, 22–25 since v3.2. They go in the visual layers. When works on the next layers of the same strip; Mask, Rotate, Repeat and Wave work on what the layers below have drawn, and do not affect the layers above. Ticks, Countdown and Series draw something themselves.

- Parameters outside the range are set to the nearest valid value, with a warning in the log.
- An entity that is `unavailable` or `unknown` never triggers and draws nothing.
- Home Assistant sends the state of a **newly** used entity only at the next connection. If a layer does not react to a new entity, reload the ESPHome integration of the device once.

---

### 18. When (type: 18)

<img src="images/when.svg" width="120" alt="when primitive"/>

Shows the next layers only while a condition is true, or for a set time after it becomes true.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Layers | `param0` | Next layers controlled, 1–9, counting empty ones | 1 |
| Condition | `param1` | 0 on, 1 off, 2 above, 3 below, 4 any change | 0 |
| Threshold | `param2` | Limit for above and below | 0 |
| Seconds | `param3` | 0 = as long as the condition is true; at most 86400 | 0 |

The entity is required. `value_min`, `value_max`, colours and intensity are not used.

- With a time set, the layers stay for the whole time even if the entity goes back. A new trigger restarts the time.
- "Any change" is for doorbells and other event entities. It lasts 10 seconds if no time is given.
- The first value received after a restart never starts a timed alert.
- The time keeps running if the profile is changed meanwhile.

**Example: flash for 10 seconds when someone rings**
```yaml
# Layer 4 shows layer 5 for 10 seconds at every ring
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 4
    type: 18
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 1          # one layer
    param1: 4          # any change
    param2: 0          # not used
    param3: 10         # seconds
    entity_id: event.doorbell
    value_min: 0
    value_max: 100
    intensity: 255
# Layer 5: red strobe, over the clock drawn by layers 0-3
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 5
    type: 10
    color_r: 255
    color_g: 0
    color_b: 0
    param0: 3          # flashes per second
    param1: 0.5        # half on
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 19. Mask (type: 19)

<img src="images/mask.svg" width="120" alt="mask primitive"/>

Keeps an arc of what is below and turns off the rest, or the opposite.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Start angle | `param0` | 0–360 | 0 |
| End angle | `param1` | 0–360, not used with an entity | 360 |
| Mode | `param2` | 0 keep the arc, 1 turn off the arc | 0 |

With an entity, the value sets the length of the arc: none at `value_min`, the full ring at `value_max`.

**Example: rainbow progress bar of the oven**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 0
    type: 9
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 5          # turns per minute
    param1: 0
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 1
    type: 19
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 0          # from 12 o’clock
    param1: 360        # not used with an entity
    param2: 0          # keep the arc
    param3: 0
    entity_id: sensor.oven_program_progress
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 20. Rotate (type: 20)

<img src="images/rotate.svg" width="120" alt="rotate primitive"/>

Turns everything below it.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Fixed angle | `param0` | -360–360 | 0 |
| Speed | `param1` | -60–60 turns per minute, negative is anticlockwise | 0 |

With an entity, the value adds 0° (`value_min`) to 360° (`value_max`).

**Example: finger-shadow clock.** The hour and minute dots are turned by 180°, so the light is opposite to the hand and an object in the centre casts its shadow on the right time.
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 0
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # from the entity
    param1: 5          # LEDs on each side
    param2: 0
    param3: 0
    entity_id: sensor.the_circle_clock_hour_angle
    value_min: 0
    value_max: 360
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 1
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # from the entity
    param1: 3          # LEDs on each side
    param2: 0
    param3: 0
    entity_id: sensor.the_circle_clock_minute_angle
    value_min: 0
    value_max: 360
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 2
    type: 20
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 180        # degrees
    param1: 0          # not moving
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 21. Ticks (type: 21)

<img src="images/ticks.svg" width="120" alt="ticks primitive"/>

Draws evenly spaced marks, starting at 12 o'clock.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Marks | `param0` | 1–60 | 12 |
| Larger mark every | `param1` | 0–60, 0 = none | 3 |
| Normal size | `param2` | 0–10 extra LEDs on each side | 0 |
| Larger size | `param3` | 0–10 extra LEDs on each side | 1 |

`color[0]` is for normal marks and `color[1]` for larger ones. If `color[1]` is black, larger marks use `color[0]`.

**Example: clock face with yellow quarters**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 0
    layer: 0
    type: 21
    color_r: 60
    color_g: 60
    color_b: 80
    param0: 12         # marks
    param1: 3          # a larger one every 3
    param2: 0          # normal size
    param3: 1          # larger size
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_set_layer_color
  data:
    profile: 1
    strip: 0
    layer: 0
    color_index: 1       # larger marks
    r: 255
    g: 200
    b: 0
```

---

### 22. Repeat (type: 22)

<img src="images/repeat.svg" width="120" alt="repeat primitive"/>

Repeats what is below around the ring. Since v3.2.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Copies | `param0` | 2–12 | 2 |
| Mode | `param1` | 0 whole drawing, 1 first slice, 2 first slice mirrored | 0 |

Mode 0 overlays turned copies of the whole ring; where they meet, the original wins. Modes 1 and 2 use only the slice that starts at 12 o'clock.

**Example: three comets that chase each other**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 8
    strip: 0
    layer: 0
    type: 12
    color_r: 0
    color_g: 255
    color_b: 200
    param0: 10         # turns per minute
    param1: 20         # tail in LEDs
    param2: 0          # clockwise
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 8
    strip: 0
    layer: 1
    type: 22
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 3          # copies
    param1: 0          # whole drawing
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 23. Wave (type: 23)

<img src="images/wave.svg" width="120" alt="wave primitive"/>

Changes the brightness of everything below it. Since v3.2.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Mode | `param0` | 0 breathe, 1 blink, 2 follow the entity | 0 |
| Speed | `param1` | 1–300 cycles per minute, for modes 0 and 1 | 30 |
| Minimum | `param2` | Lowest brightness, 0–1 | 0.1 |
| Maximum | `param3` | Highest brightness, 0–1 | 1 |

Mode 2 needs an entity: the brightness goes from the minimum at `value_min` to the maximum at `value_max`. While the entity is unavailable it stays at the minimum.

**Example: the drawing of layers 0–3 gets dimmer with the light in the room**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 0
    layer: 4
    type: 23
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 2          # follow the entity
    param1: 30         # not used
    param2: 0.1        # brightness in the dark
    param3: 1          # brightness in full light
    entity_id: sensor.room_illuminance
    value_min: 0
    value_max: 200
    intensity: 255
```

---

### 24. Countdown (type: 24)

<img src="images/countdown.svg" width="120" alt="countdown primitive"/>

A ring that empties over a set time, measured by the board. Since v3.2.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Seconds | `param0` | 1–86400 | 60 |
| Start angle | `param1` | 0–360 | 0 |
| Direction | `param2` | The dark part grows 0 clockwise, 1 anticlockwise | 0 |

The entity is required: turning on starts the countdown and turning off cancels it. With a Home Assistant timer, `active` counts as on and every other state as off, but the duration is still `param0`.

- It keeps running if the profile is changed or the entity becomes unavailable. A restart of the board cancels it.
- With `set_threshold`, the colour follows the percentage left (100 to 0).

**Example: 10-minute kitchen timer**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 5
    strip: 0
    layer: 0
    type: 21
    color_r: 60
    color_g: 60
    color_b: 80
    param0: 12         # marks
    param1: 3          # a larger one every 3
    param2: 0          # normal size
    param3: 1          # larger size
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 5
    strip: 0
    layer: 1
    type: 24
    color_r: 0
    color_g: 90
    color_b: 255
    param0: 600        # 10 minutes
    param1: 0          # from 12 o’clock
    param2: 0          # clockwise
    param3: 0
    entity_id: input_boolean.kitchen_timer
    value_min: 0
    value_max: 100
    intensity: 255
```

---

### 25. Series (type: 25)

<img src="images/series.svg" width="120" alt="series primitive"/>

Colours equal sectors from a list of numbers in one entity, such as `0.12,0.15,0.31`. Since v3.2.

| Param | Field | Description | Default |
|-------|-------|-------------|---------|
| Sectors | `param0` | 0 = as many as the values, or 2–48 | 0 |
| Start angle | `param1` | 0–360 | 0 |

The entity is required. The limits and the three colours come from `set_threshold`, which is always on for this type.

- Home Assistant limits a state to 255 characters: with 24 prices, use up to 3 decimals.
- A missing or unreadable value leaves its sector as drawn below. Unreadable ones are logged as a warning.
- Square brackets around the list are accepted.

**Example: energy prices of the day, with a dot on the current hour**
```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 1
    layer: 0
    type: 25
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 24         # 24 hours
    param1: 0          # from 12 o’clock
    param2: 0
    param3: 0
    entity_id: sensor.energy_prices_today
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_set_threshold
  data:
    profile: 1
    strip: 1
    layer: 0
    enabled: 1
    threshold1: 0.15     # green below
    threshold2: 0.25     # yellow below, red above
    r0: 0
    g0: 255
    b0: 0
    r1: 255
    g1: 255
    b1: 0
    r2: 255
    g2: 0
    b2: 0
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 1
    layer: 1
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # from the entity
    param1: 1          # LEDs on each side
    param2: 0
    param3: 0
    entity_id: sensor.hour_of_day
    value_min: 0
    value_max: 24
    intensity: 255
```

The list can come from a template sensor. This one assumes that your price sensor has the 24 values in an attribute called `prices`:

```yaml
template:
  - sensor:
      - name: Energy prices today
        state: >
          {{ state_attr('sensor.my_prices', 'prices') | map('round', 3) | join(',') }}
        availability: >
          {{ state_attr('sensor.my_prices', 'prices') is not none }}
      - name: Hour of day
        state: "{{ now().hour + now().minute / 60 }}"
```

---

## HA Services

### Visual Layer Services

| Service | Description | Key params |
|---------|-------------|------------|
| `configure_layer` | Create/configure a visual primitive | `profile, strip, layer, type, color_r/g/b, param0-3, entity_id, value_min/max, intensity` |
| `set_layer_color` | Set color slot 0–3 | `profile, strip, layer, color_index, r, g, b` |
| `set_threshold` | Configure threshold modifier | `profile, strip, layer, enabled, threshold1/2, r0-2/g0-2/b0-2` |
| `bind_entity` | Bind/rebind HA entity to layer | `profile, strip, layer, entity_id, value_min/max` |
| `clear_layer` | Remove a visual layer | `profile, strip, layer` |

### Control Layer Services

| Service | Description | Key params |
|---------|-------------|------------|
| `configure_control_layer` | Configure a control primitive | `profile, slot (0-3), type (14-17), param0, entity_id` |
| `clear_control_layer` | Remove a control layer | `profile, slot` |

### Profile Services

| Service | Description | Key params |
|---------|-------------|------------|
| `set_profile` | Switch active profile | `profile_index` |
| `next_profile` | Cycle to next profile (wraps) | — |
| `prev_profile` | Cycle to previous profile (wraps) | — |
| `rename_profile` | Set profile name | `profile, name` |
| `save_profiles` | Persist all profiles to flash, control layers included (since v2.2) | — |

### JSON Export Services

| Service | Description | Key params |
|---------|-------------|------------|
| `get_profile_config` | Publish profile config on the text sensor | `profile` |
| `refresh_profiles_list` | Publish a new revision on the text sensor | — |
| `get_profiles` | Return the profiles overview (YAML action) | — |
| `get_profile` | Return one full profile (YAML action) | `profile` |

---

## Touch Controls

| Touch Pad | Action |
|-----------|--------|
| Left | Previous profile (cycles 1→10→1) |
| Right | Next profile (cycles 10→1→10) |
| OK | Next profile |
| Esc | Previous profile |

---

## YAML Configuration

```yaml
the_circle:
  id: circle
  strips:
    - light_id: i_a        # Strip 0: Inner Aura
    - light_id: o_a        # Strip 1: Outer Aura
    - light_id: i_g        # Strip 2: Inner Glow (optional)
  num_profiles: 10
  layers_per_strip: 10                # 1 to 10
  # Local sensor references for control primitives
  lux_sensor_id: illuminance          # BH1750 sensor id
  presence_distance_id: detection_distance  # LD2410 sensor id
  buzzer_id: buzzer_output            # LEDC output id
```

See `the-circle.yaml` for the complete configuration including UI entities (select, number, text).

---

## HA Package

The file `ha_package_the_circle.yaml` provides:

- **Template sensors** for clock angles (hour/min/sec → 0°–360°)
- **Preset scripts** for 6 pre-configured profiles (off, clock, clock+pulse, energy, oven, dishwasher)
- **Master script** `the_circle_setup_all_presets` to configure all presets and save to flash

Copy to `config/packages/the_circle.yaml`.

---

## JSON Export (v2.1)

Home Assistant rejects states over 255 characters, so the JSON is returned as an **action response** ([`api.respond`](https://esphome.io/components/api/)). Add the two actions to your YAML (see `the-circle.yaml`):

```yaml
api:
  custom_services: true
  homeassistant_states: true
  actions:
    - action: get_profiles
      supports_response: only
      then:
        - api.respond:
            data: !lambda |-
              root["data"] = id(circle).export_profiles_list();
    - action: get_profile
      supports_response: only
      variables:
        profile: int
      then:
        - api.respond:
            data: !lambda |-
              root["data"] = id(circle).export_profile(profile);
```

- `esphome.the_circle_get_profiles` → `{"active":0,"count":10,"layers":10,"types":25,"leds":[263,133,0],"profiles":[{"i":0,"n":"Clock"},...]}`
- `esphome.the_circle_get_profile` → `{"p":0,"n":"Clock","s":[{"i":0,"l":[{"i":0,"t":1,...}]}],"cl":[...]}` (`cl` = control layers)

A strip that is not fitted reports 0 LEDs. `types` is the highest primitive type of this firmware (since v3.1).

Since v3.1 a profile leaves out what has its default value, so the text is about 40% shorter: strips without layers, black colours after the first, `int` 255, `vn` 0, `vx` 100, `hv` 0, thresholds that are off (`th`) and parameters 4–7 when they are 0. Card 2.0 and later read it. What is saved in flash does not change.

The text sensor `profiles_list` holds only `{"active":1,"rev":12}`: it changes with every edit or profile switch, so a card knows when to read again. `profile_config` holds the whole profile if it fits, otherwise `{"p":1,"rev":12}`.

---

## Saving profiles (v3.0)

`save_profiles` writes the profiles to flash in the background, one layer per frame, so the rings keep moving.

- Only the layers that changed are written.
- Profiles saved with 2.x are loaded unchanged.
- The log says how many slots were written. If one cannot be saved, an error names its profile, strip and layer.
- A normal restart or an update waits for the save to finish. If the power goes off in the middle, the layers not yet written keep their previous version.

To watch the board, `the-circle.yaml` adds two sensors with the [debug component](https://esphome.io/components/debug/):

```yaml
debug:
  update_interval: 30s

sensor:
  - platform: debug
    free:
      name: "Free Memory"
    loop_time:
      name: "Loop Time"
```

### Upgrading from 3.0 or 3.1

Rebuild with 3.2; profiles do not change. Types 18–21 need card 2.1 and types 22–25 need card 2.2. If you go back to an earlier version, layers with types it does not know are not loaded.

### Upgrading from 2.x

Set `layers_per_strip: 10` and compile again. The card needs version 2.0 to show the new layers.

---

## File Structure

```
the-circle/
├── README.md                               # This file
├── README.it.md                            # Italian documentation
├── the-circle.yaml                         # ESPHome config example
├── the-circle-minimal-test.yaml            # Hardware isolation test (strips only, no component)
├── ha_package_the_circle.yaml              # HA package (templates + presets)
├── hacs.json                               # HACS metadata
├── images/                                 # Animations of the primitives
├── docs/SPEC.md                            # Specification
├── tests/                                  # Storage and layer tests, run on a PC
├── translations/                           # Entity labels (en/it/fr/es/de)
└── components/the_circle/
    ├── __init__.py                          # Component registration + codegen
    ├── select.py                            # Select entity platform
    ├── number.py                            # Number entity platform
    ├── text.py                              # Text entity platform
    ├── text_sensor.py                       # JSON export sensors
    ├── primitive.h                          # 25 primitive types
    ├── profile.h                            # Profile (10 visual + 4 control layers)
    ├── renderer.h                           # Painter's algorithm compositor
    ├── storage.h                            # Flash persistence (NVS)
    ├── ui_entities.h / .cpp                 # Web UI entity classes
    └── the_circle.h                         # Main component
```

---

### Capacitive touch: phantom triggers / stuck-on pads

**EN** — On ESP32 classic a pad reads *touched* when its raw value drops **below**
the threshold. If a pad's resting (untouched) value sits close to its threshold
and the noise band dips below it, the pad fires on its own (chatter / stuck ON).
Fix by calibrating: set `esp32_touch: setup_mode: true`, reflash, and read each
pad's raw value in the VERBOSE device log (untouched vs touched). Choose a
threshold safely between the two, then set `setup_mode: false`. For weakly
coupled pads, add a `delayed_on_off` debounce filter. Example (as shipped for
Touch Right / OK, whose resting value sat on the old threshold of 180):

```yaml
  - platform: esp32_touch
    name: "Touch Right"
    pin: GPIO2
    threshold: 235          # above resting noise; a real touch drops far lower
    filters:
      - delayed_on_off: 20ms # combined filter — NOT delayed_on + delayed_off
```

If a pad still chatters after calibration, its raw swing (untouched → touched)
is too small: that's a hardware issue (pad size, trace length, ground
reference), not something a threshold can fix.

**IT** — Su ESP32 classic un pad risulta *toccato* quando il valore raw scende
**sotto** la soglia. Se il valore a riposo è vicino alla soglia e il rumore
scende sotto, il pad scatta da solo (chatter / bloccato ON). Calibra con
`esp32_touch: setup_mode: true`, reflash, leggi i valori raw nel log VERBOSE
(a riposo vs toccato), scegli una soglia in mezzo, poi `setup_mode: false`.
Per pad con accoppiamento debole aggiungi il filtro `delayed_on_off`. Se il
chatter persiste dopo la calibrazione, l'escursione raw è troppo piccola →
problema hardware, non risolvibile via soglia.

---

## License

MIT
