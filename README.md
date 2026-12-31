# The Circle – ESPHome Composable LED Ring Component

[Italiano](README.it.md) · [Specification](docs/SPEC.md) · [Lovelace card](https://github.com/dvbit/the-circle-card)

<p align="center"><img src="images/the-circle.svg" width="260" alt="Two LED rings showing a rainbow, a comet and a clock hand"></p>

The Circle is an ESPHome component that turns concentric LED rings into a clock and a display for your home. You build what they show from simple **primitives**, such as dots, bars, marks and countdowns, stacked in layers and bound to Home Assistant entities. You can change everything while the board runs, without compiling again.

[The object](#the-object) · [How it works](#how-it-works) · [Making a profile](#making-a-profile) · [Primitives](#primitives) · [Combined profiles](#combined-profiles) · [Hardware](#hardware) · [Installation](#installation) · [Actions](#actions) · [Troubleshooting](#troubleshooting)

## The object

The Circle is a round frame in dark wood that hangs on the wall like a clock without a face. Two LED strips run along it:

- **Inner Aura** follows the inner edge and lights the white disc inside the frame;
- **Outer Aura** is behind the frame and makes a halo on the wall around it.

You do not see the LEDs of the halo, only their light. The board, the sensors and the power supply are in the frame, and a single mains cable comes out of it.

<table>
<tr>
<td align="center" width="33%"><img src="images/photos/wall.jpg" width="240" alt="A colour comet inside, a red arc on the wall"><br>A colour comet inside, a red arc on the wall</td>
<td align="center" width="33%"><img src="images/photos/aura.jpg" width="240" alt="Two rings, two colours"><br>Two rings, two colours</td>
<td align="center" width="33%"><img src="images/photos/segments.jpg" width="240" alt="Segments, one colour each"><br>Segments, one colour each</td>
</tr>
<tr>
<td align="center" width="33%"><img src="images/photos/arc.jpg" width="240" alt="An arc"><br>An arc</td>
<td align="center" width="33%"><img src="images/photos/white.jpg" width="240" alt="A full ring, in the dark"><br>A full ring, in the dark</td>
<td align="center" width="33%"><img src="images/photos/shadow.jpg" width="240" alt="Shadow clock: a finger in the centre casts the two hands"><br>Shadow clock: a finger in the centre casts the two hands</td>
</tr>
</table>

### What it does

- **Clock**: hands as dots, bars or colours, or as shadows, with the time of Home Assistant.
- **Home display**: oven and dishwasher progress, energy, weather, electricity prices, timers: any entity of Home Assistant.
- **Alerts**: a doorbell, an alarm or a finished timer calls up its own profile and sounds the buzzer; then the previous profile comes back.
- **Mood light**: rainbows, waves, sparkles and plain colours.
- **It knows its surroundings**: it can light up only when someone is near, or only when the room is dark.
- **Touch control**: four pads on the object change the profile, with a short beep. Two pads together switch everything off and keep it off, whatever the automations do.
- **Ten profiles** stay on the board, which keeps them after a power cut. You edit them from Home Assistant with the [card](https://github.com/dvbit/the-circle-card), while it runs.

## Hardware

This is the hardware of the object in the photos, and `the-circle.yaml` is written for it. With other parts, change the pins and the LED counts there.

### Parts

| Part | Model | What it is for |
|---|---|---|
| Board | [ESP32 WLED controller, 8 channels](https://www.tindie.com/products/giovannicas/esp32-wled-controller-8chan) by GiovanniCas | Runs ESPHome, drives and powers the strips |
| Inner ring | SK9822 strip, 263 LEDs | Inner Aura, index 0 |
| Outer ring | APA102 strip, 133 LEDs | Outer Aura, index 1 |
| Power supply | Mean Well LPS-50-5, 5 V 10 A | Powers everything |
| Radar | HLK-LD2410C | Presence and distance |
| Light sensor | BH1750, address 0x23 | Brightness of the room |
| Buzzer | Passive piezo, KY-006 type | Sounds and touch beep |
| Touch pads | 4 pads, read by the ESP32 itself | Left, Right, OK, Esc |
| 5 V bridge | 1 A fuse and a switch | Powers the ESP32 and the radar, see [Power](#power) |

Both rings start at **12 o'clock (0°)** and run **clockwise**. The component can also draw a third ring, Inner Glow (index 2). It is not fitted here: OUTPUT 4 + and IO25 are kept free for it.

### The board

- **ESP32-WROOM-32D** module, with a micro-USB port for the first installation and for recovery.
- **8 data outputs**, LED1 to LED8 = IO18, IO19, IO17, IO16, IO26, IO25, IO33, IO32. 74ACT125 chips raise them from 3.3 V to the 5 V of the strips. A strip with data and clock uses two.
- **4 power outputs** for the strips, OUTPUT 1 to 4, each with its own blade fuse, F2 to F5.
- **Free pins** on two headers: IO35, IO34, IO27, IO14, IO12 and IO15, IO2, IO23, IO22, IO21. The sensors, the buzzer and the touch pads use these.
- **EXT-RELAY** connector (signal, GND, 5V) and **ESP32 UART** header (3V3, TX, RX, IO0, GND): here they only power the sensors.

### Connections

| Part | Its pin | Goes to, on the board |
|---|---|---|
| **Inner Aura** | Data | IO16 |
| | Clock | IO17 |
| | 5 V and GND, start of the strip | OUTPUT 1 + and − (fuse F2, 5 A) |
| | 5 V and GND, end of the strip | OUTPUT 2 + and − (fuse F3, 7.5 A) |
| **Outer Aura** | Data | IO19 |
| | Clock | IO18 |
| | 5 V and GND, both ends together | OUTPUT 3 + and − (fuse F4, 5 A) |
| **Radar LD2410C** | TX | IO35 |
| | RX | IO14 |
| | VCC | EXT-RELAY 5V |
| | GND | EXT-RELAY GND |
| **Light sensor BH1750** | SDA | IO22 |
| | SCL | IO21 |
| | VCC | ESP32 UART 3V3, never 5 V |
| | GND | ESP32 UART GND |
| | ADDR | Not connected |
| **Buzzer** | Signal (S) | IO23 |
| | GND (−) | OUTPUT 4 − |
| **Touch pads** | Left | IO27 |
| | Right | IO15 |
| | OK | IO2 |
| | Esc | IO12 |
| **Kept for Inner Glow** | Data and 5 V | IO25 and OUTPUT 4 + (fuse F5 not fitted) |

- Each Aura has its own SPI bus. On a shared bus, one strip would also show the colours of the other.
- IO12 is also the signal pin of EXT-RELAY: leave that pin of the connector free.

### Power

| From | To |
|---|---|
| Power supply, 5 V output (2 wires) | POSITIVE IN (both terminals) |
| Power supply, 0 V output (2 wires) | NEGATIVE IN (both terminals) |
| POSITIVE IN | 1 A fuse → switch → EXT-RELAY 5V |

The last row is the **5 V bridge**. The board also accepts 12 V, and its regulator lowers the voltage for the ESP32. From 5 V too little is left: 3.9 V and 2.7 V were measured on the 5V and 3V3 pins. With the bridge they are 4.95 V and 3.3 V, with both rings on full white.

- **The bridge is only for a 5 V supply.** With 12 V it would destroy the ESP32 and the radar.
- **Never connect the USB port while the bridge is closed.** To use the USB port, switch off the power supply and open the switch of the bridge.
- `the-circle.yaml` limits the current of the strips to 4.5 A and 2 A (`power_estimation`), and the Wi-Fi power to 10 dB, which avoids a restart after an update.
- Disconnect the mains before you work inside the frame.

## Installation

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/dvbit/the-circle
    components: [the_circle]
```

Start from `the-circle.yaml`, which has the complete configuration: rings, sensors, touch pads and actions. The part of the component is:

```yaml
the_circle:
  id: circle
  strips:
    - light_id: i_a        # Strip 0: Inner Aura
    - light_id: o_a        # Strip 1: Outer Aura
    - light_id: i_g        # Strip 2: Inner Glow (optional)
  num_profiles: 10
  layers_per_strip: 10                # 1 to 10
  # Local sensors for the rules
  lux_sensor_id: illuminance          # BH1750 sensor id
  presence_distance_id: detection_distance  # LD2410 sensor id
  buzzer_id: buzzer_output            # LEDC output id
```

## How it works

### Profiles, rings and layers

A **profile** is a complete picture for all the rings. There are 10 and one is shown at a time. Each profile has:

- for each **ring** (Inner Aura, Outer Aura and the optional Inner Glow), up to 10 **layers**;
- up to five **rules**, which apply to the whole profile: a sound, three conditions to show it, and a sensor that calls it up.

A layer holds one **primitive**: a simple drawing, such as a dot or a bar, or a change to other layers, such as a rotation. It has its own parameters, colours and brightness, and can follow an entity of Home Assistant.

```
Profile "Clock"
├── Inner Aura
│   ├── layer 1   Ticks   the clock face
│   ├── layer 2   Dot     hours,   bound to the hour angle
│   └── layer 3   Dot     minutes, bound to the minute angle
├── Outer Aura
│   └── layer 1   Trail   oven progress, bound to a sensor
└── Rules         only below 200 lux
```

### The drawing order

Every ring is drawn again many times a second. It starts dark, then its layers are drawn one after the other, from the first to the last. **Each layer covers what is already there.** Colours do not blend: where two layers light the same LED, the last one wins. The LEDs that a layer does not touch keep what is below.

| ![1. Solid](images/step-build-1.svg) | ![+ 2. Ticks](images/step-build-2.svg) | ![+ 3. Dot, hours](images/step-build-3.svg) | ![+ 4. Dot, minutes](images/step-build-4.svg) |
|:-:|:-:|:-:|:-:|
| 1. Solid | + 2. Ticks | + 3. Dot, hours | + 4. Dot, minutes |

So put backgrounds first and what matters most last. With the Solid layer at the end, it would cover the whole clock:

| ![Ticks, Dot, Dot, Solid](images/step-build-5.svg) |
|:-:|
| Ticks, Dot, Dot, Solid |

### Primitives that act on other layers

Five primitives draw nothing themselves:

- **Mask**, **Rotate**, **Repeat** and **Wave** change everything **below** them on the same ring, as it is at that point. What comes after stays as it is.
- **When** decides whether the **next** layers are drawn.

The place of these layers therefore changes the result:

| ![Rainbow, Ticks](images/step-order-1.svg) | ![Rainbow, Mask, Ticks: all the marks stay](images/step-order-2.svg) | ![Rainbow, Ticks, Mask: it also hides marks](images/step-order-3.svg) |
|:-:|:-:|:-:|
| Rainbow, Ticks | Rainbow, **Mask**, Ticks: all the marks stay | Rainbow, Ticks, **Mask**: it also hides marks |

A ring never acts on another one. To show something for a while over a clock, put When and its layers after the clock.

### Angles and entities

Angles start at 12 o'clock and go clockwise: 90° is 3 o'clock, 180° is 6 o'clock.

If you bind a layer to an entity, its value becomes an angle. You choose a **range**: its first value is 0° and its second is 360°. With the range 0 to 6000, a power of 1500 W fills a quarter of the ring. Values outside the range stop at its ends.

| Primitive | What the entity sets |
|---|---|
| Dot | the position |
| Arc, Trail, Gradient | the length, from the start angle |
| Mask | the length of the arc |
| Rotate | an extra turn, from 0° to 360° |
| Wave, mode 2 | the brightness |
| Threshold | the colour, and the position or length |
| Segments | the first value, as it is |
| When, Countdown, Series | see their sections: they do not use the range |
| Solid, Pulse, Spin, Strobe, Sparkle, Comet | only the colour, with colour by value |

States that are words count as numbers: `on`, `home`, `open`, `locked`, `heat` and `armed_away` are 1; `opening`, `closing` and `armed_home` are 0.5; `triggered` and `cool` are 2; `auto` is 3; any other word is 0. If the entity is unavailable, the first 13 types use the start of the range, and the later ones draw nothing or do nothing.

**The first time you use an entity, reload the ESPHome integration of the device once** (Settings, Devices & services, ESPHome): Home Assistant sends new entities to the board only when it connects.

### Colour by value

A layer bound to an entity can take its colour from the value. Two limits make three zones: below the first, between the two, and from the second up. They use the real value, not the angle. For example, limits 2000 and 4500 make a power bar green up to 2000 W, yellow up to 4500 W and red above.

It replaces the first colour of the layer, and works with Dot, Arc, Trail, Solid, Gradient, Segments, Pulse, Spin, Strobe, Sparkle, Comet and Countdown. Threshold and Series always use it.

### Rules

Rules belong to the profile, not to a ring. The light, radar and presence rules must all be true, otherwise every ring stays dark. The buzzer rule only plays a sound and only for the profile that is shown.

The activation rule is different: it works for every profile, also those not shown. When its sensor triggers it, its profile takes the place of the one on the rings, and then gives it back.

## Making a profile

### With the card

The [Lovelace card](https://github.com/dvbit/the-circle-card) edits every layer with a live preview, without YAML. Its README has these same examples as steps for the card.

### From Home Assistant

`ha_package_the_circle.yaml` contains a script that loads a whole profile from a short description. Copy the file to `config/packages/` ([how packages work](https://www.home-assistant.io/docs/configuration/packages/)), check the configuration and restart. If your board is not called `the_circle`, replace `esphome.the_circle_` in the file.

Then run it from an automation, a script, or **Tools, Actions** in YAML mode (Developer tools before 2026.8):

```yaml
action: script.the_circle_load_profile
data:
  profile: 0                # 0 to 9; its content is replaced
  name: Clock
  inner:                    # layers of the Inner Aura, first to last
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  outer:                    # the same for the Outer Aura
    - {type: trail, params: [0, 0, 0], color: [0, 128, 255], entity: sensor.dishwasher_progress, range: [0, 100]}
  rules:
    max_lux: 200
  save: true                # keep it after a restart
```

| Key of a layer | Meaning | If missing |
|---|---|---|
| `type` | The primitive | required |
| `params` | Its parameters, in the order of the tables below | 0 |
| `color` | `[red, green, blue]`, 0–255 | white |
| `colors` | A list of up to four colours, instead of `color` | |
| `entity` | The entity that drives it | none |
| `range` | Values of the entity for 0° and 360° | `[0, 100]` |
| `limits` | The two limits of [colour by value](#colour-by-value) | off |
| `limit_colors` | Low, middle and high colour | green, yellow, red |
| `brightness` | 0–255 | 255 |

| Key of the profile | Meaning | If missing |
|---|---|---|
| `profile` | 0–9 | required |
| `name` | Up to 15 characters | unchanged |
| `inner`, `outer` | Layers of each ring, at most 10 | the ring is emptied |
| `glow` | Layers of the Inner Glow, if fitted | unchanged |
| `rules` | `buzzer`, `max_lux`, `max_distance`, `presence`, `activate` | removed |
| `show` | Make it the active profile | `true` |
| `save` | Write all the profiles to flash | `false` |

If a primitive does not exist or a ring has more than 10 layers, the script changes nothing and writes an error in the log.

### With the actions of the board

The script calls the actions of the board, which you can also use to change a single layer. `strip` is 0 for the Inner Aura, 1 for the Outer Aura and 2 for the Inner Glow. `layer` goes from 0 to 9, so the layer 1 of the card is `layer: 0`. `configure_layer` needs all its fields:

```yaml
# Trail: the first layer of the Outer Aura
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 1
    layer: 0
    type: 3
    color_r: 0
    color_g: 255
    color_b: 0
    param0: 0
    param1: 0
    param2: 0
    param3: 0
    entity_id: sensor.house_power
    value_min: 0
    value_max: 6000
    intensity: 255
# Colour by value
- action: esphome.the_circle_set_threshold
  data:
    profile: 0
    strip: 1
    layer: 0
    enabled: 1
    threshold1: 2000
    threshold2: 4500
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

`configure_layer` builds the layer from scratch: call `set_layer_color` and `set_threshold` after it.

## Primitives

There are 21 primitives for the layers and 5 rules. Click a name for its settings and examples.

**Shapes**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Dot](images/dot.svg)<br>**[Dot](#dot)** | ![Arc](images/arc.svg)<br>**[Arc](#arc)** | ![Trail](images/trail.svg)<br>**[Trail](#trail)** | ![Solid](images/solid.svg)<br>**[Solid](#solid)** |
| ![Gradient](images/gradient.svg)<br>**[Gradient](#gradient)** | ![Segments](images/segment.svg)<br>**[Segments](#segments)** | ![Ticks](images/ticks.svg)<br>**[Ticks](#ticks)** |  |

**Movement**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Pulse](images/pulse.svg)<br>**[Pulse](#pulse)** | ![Spin](images/spin.svg)<br>**[Spin](#spin)** | ![Rainbow](images/rainbow.svg)<br>**[Rainbow](#rainbow)** | ![Strobe](images/strobe.svg)<br>**[Strobe](#strobe)** |
| ![Sparkle](images/sparkle.svg)<br>**[Sparkle](#sparkle)** | ![Comet](images/comet.svg)<br>**[Comet](#comet)** |  |  |

**Data and time**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Threshold](images/threshold.svg)<br>**[Threshold](#threshold)** | ![Countdown](images/countdown.svg)<br>**[Countdown](#countdown)** | ![Series](images/series.svg)<br>**[Series](#series)** |  |

**Changing other layers**

| | | | |
|:-:|:-:|:-:|:-:|
| ![When](images/when.svg)<br>**[When](#when)** | ![Mask](images/mask.svg)<br>**[Mask](#mask)** | ![Rotate](images/rotate.svg)<br>**[Rotate](#rotate)** | ![Repeat](images/repeat.svg)<br>**[Repeat](#repeat)** |
| ![Wave](images/wave.svg)<br>**[Wave](#wave)** |  |  |  |

The examples show the part to put in [`script.the_circle_load_profile`](#from-home-assistant). They use the Inner Aura (`inner`), but work on any ring. Values missing at the end of `params` are 0. Replace the entities with yours.

### Shapes

#### Dot

`dot` · type 1

A point at an angle, fixed or set by an entity. Use it for clock hands and pointers.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Angle | Position. Not used with an entity | 0–360 |
| `param1` | Spread | Extra LEDs on each side | 0 = 1 LED |

Example: **Hour hand**

![Hour hand](images/example-dot-1.svg)

```yaml
inner:
  - {type: dot, params: [0, 3], color: [255, 0, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
```

Example: **Direction of the sun, with north at 12 o'clock**

![Direction of the sun, with north at 12 o'clock](images/example-dot-2.svg)

```yaml
inner:
  - {type: dot, params: [0, 5], color: [255, 200, 0], entity: sensor.sun_solar_azimuth, range: [0, 360]}
```

This sensor of the Sun integration is off at first: enable it in the settings of its entity.

#### Arc

`arc` · type 2

A lit part of the ring between two angles. It can cross 12 o'clock. At the minimum value one LED stays on.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Start | Start angle | 0–360 |
| `param1` | End | End angle. With an entity: start + value | 0–360 |

Example: **Working hours on a clock face, from 9 to 5**

![Working hours on a clock face, from 9 to 5](images/example-arc-1.svg)

```yaml
inner:
  - {type: arc, params: [270, 150], color: [0, 60, 120]}
```

Example: **Phone battery, from 6 o'clock**

![Phone battery, from 6 o'clock](images/example-arc-2.svg)

```yaml
inner:
  - {type: arc, params: [180, 0], color: [0, 200, 255], entity: sensor.phone_battery_level, range: [0, 100]}
```

#### Trail

`trail` · type 3

A progress bar, in one colour or shaded. At the minimum value it is off.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Start | Start angle | 0–360 |
| `param1` | End | End angle. With an entity: start + value | 0–360 |
| `param2` | Fill | 0 one colour, 1 shaded from the first to the second colour | 0–1 |

Example: **Dishwasher progress**

![Dishwasher progress](images/example-trail-1.svg)

```yaml
inner:
  - {type: trail, params: [0, 0, 0], color: [0, 128, 255], entity: sensor.dishwasher_progress, range: [0, 100]}
```

Example: **Oven progress, shaded from green to red**

![Oven progress, shaded from green to red](images/example-trail-2.svg)

```yaml
inner:
  - {type: trail, params: [0, 0, 1], colors: [[0, 255, 0], [255, 0, 0]], entity: sensor.oven_progress, range: [0, 100]}
```

#### Solid

`solid` · type 4

The whole ring in one colour. Use it as a background, or bind it and let the colour follow the value.

Example: **Soft night light**

![Soft night light](images/example-solid-1.svg)

```yaml
inner:
  - {type: solid, color: [255, 140, 40], brightness: 60}
```

Example: **Front door: red if unlocked, green if locked**

![Front door: red if unlocked, green if locked](images/example-solid-2.svg)

```yaml
inner:
  - {type: solid, color: [255, 255, 255], entity: lock.front_door, range: [0, 1], limits: [0.5, 2], limit_colors: [[255, 0, 0], [0, 255, 0], [0, 255, 0]]}
```

#### Gradient

`gradient` · type 5

A shade from the first to the second colour along an arc.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Start | Start angle | 0–360 |
| `param1` | End | End angle. With an entity: start + value | 0–360 |

Example: **Sunset on the upper half**

![Sunset on the upper half](images/example-gradient-1.svg)

```yaml
inner:
  - {type: gradient, params: [270, 90], colors: [[255, 60, 0], [120, 0, 160]]}
```

Example: **Water tank level, from blue to white**

![Water tank level, from blue to white](images/example-gradient-2.svg)

```yaml
inner:
  - {type: gradient, params: [0, 0], colors: [[0, 40, 255], [200, 230, 255]], entity: sensor.water_tank_level, range: [0, 100]}
```

#### Segments

`segment` · type 6

Up to four parts, each in proportion to its value and with its own colour.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Value 1 | Size of part 1. Not used with an entity | ≥ 0 |
| `param1` | Value 2 | Size of part 2 | ≥ 0 |
| `param2` | Value 3 | Size of part 3 | ≥ 0 |
| `param3` | Value 4 | Size of part 4 | ≥ 0 |

An entity can set only the first value: the other three are fixed.

Example: **How a day is divided: sleep, work, home, free time**

![How a day is divided: sleep, work, home, free time](images/example-segment-1.svg)

```yaml
inner:
  - {type: segment, params: [8, 8, 3, 5], colors: [[60, 60, 200], [255, 120, 0], [0, 180, 120], [255, 220, 0]]}
```

#### Ticks

`ticks` · type 21

Evenly spaced marks, starting at 12 o'clock.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Marks | How many | 1–60 |
| `param1` | Larger every | A larger mark every so many, 0 = none | 0–60 |
| `param2` | Normal size | Extra LEDs on each side | 0–10 |
| `param3` | Larger size | Extra LEDs on each side | 0–10 |

The first colour is for normal marks, the second for larger ones. If the second is black, both use the first.

Example: **Clock face with yellow quarters**

![Clock face with yellow quarters](images/example-ticks-1.svg)

```yaml
inner:
  - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [255, 200, 0]]}
```

Example: **One mark a minute, larger every five**

![One mark a minute, larger every five](images/example-ticks-2.svg)

```yaml
inner:
  - {type: ticks, params: [60, 5, 0, 1], colors: [[30, 30, 45], [150, 150, 190]]}
```

### Movement

#### Pulse

`pulse` · type 7

The whole ring fades in and out.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Speed | Cycles per minute | > 0 |
| `param1` | Minimum | Lowest brightness | 0–1 |
| `param2` | Maximum | Highest brightness | 0–1 |

Example: **Slow white breathing**

![Slow white breathing](images/example-pulse-1.svg)

```yaml
inner:
  - {type: pulse, params: [10, 0.05, 1], color: [255, 255, 255], brightness: 180}
```

Example: **Breathing in the colour of the CO₂ level**

![Breathing in the colour of the CO₂ level](images/example-pulse-2.svg)

```yaml
inner:
  - {type: pulse, params: [20, 0.2, 1], color: [255, 255, 255], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200]}
```

#### Spin

`spin` · type 8

A point that keeps going round.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Spread | Extra LEDs on each side | ≥ 0 |
| `param1` | Speed | Turns per minute | > 0 |
| `param2` | Direction | 0 clockwise, 1 anticlockwise | 0–1 |

Example: **Waiting sign**

![Waiting sign](images/example-spin-1.svg)

```yaml
inner:
  - {type: spin, params: [2, 20, 0], color: [255, 170, 0]}
```

Example: **One turn a minute**

![One turn a minute](images/example-spin-2.svg)

```yaml
inner:
  - {type: spin, params: [0, 1, 0], color: [0, 90, 255]}
```

It takes a minute, but it does not point at the real seconds.

#### Rainbow

`rainbow` · type 9

All the colours around the ring, turning.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Speed | Turns per minute | > 0 |

Example: **Slow and soft rainbow**

![Slow and soft rainbow](images/example-rainbow-1.svg)

```yaml
inner:
  - {type: rainbow, params: [3], brightness: 80}
```

#### Strobe

`strobe` · type 10

The whole ring flashes. While it is off, the layers below show.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Frequency | Flashes per second | > 0 |
| `param1` | On time | Share of the time it is on | 0–1 |

Fast flashing can trigger seizures in people with photosensitive epilepsy: stay below 3 flashes per second where others can see it.

Example: **Alert**

![Alert](images/example-strobe-1.svg)

```yaml
inner:
  - {type: strobe, params: [2, 0.5], color: [255, 0, 0]}
```

Example: **Beacon: a short flash every two seconds**

![Beacon: a short flash every two seconds](images/example-strobe-2.svg)

```yaml
inner:
  - {type: strobe, params: [0.5, 0.1], color: [255, 255, 255]}
```

#### Sparkle

`sparkle` · type 11

Random LEDs that light up and go out.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Density | Share of the LEDs lit | 0–1 |
| `param1` | Speed | Changes per second | > 0 |

Example: **Warm twinkle**

![Warm twinkle](images/example-sparkle-1.svg)

```yaml
inner:
  - {type: sparkle, params: [0.05, 5], color: [255, 190, 90]}
```

Example: **Snow**

![Snow](images/example-sparkle-2.svg)

```yaml
inner:
  - {type: sparkle, params: [0.15, 2], color: [190, 220, 255], brightness: 150}
```

#### Comet

`comet` · type 12

A point that goes round with a fading tail.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Speed | Turns per minute | > 0 |
| `param1` | Tail | Length in LEDs | ≥ 1 |
| `param2` | Direction | 0 clockwise, 1 anticlockwise | 0–1 |

Example: **Working…**

![Working…](images/example-comet-1.svg)

```yaml
inner:
  - {type: comet, params: [10, 40, 0], color: [0, 255, 200]}
```

Example: **Anticlockwise, short tail**

![Anticlockwise, short tail](images/example-comet-2.svg)

```yaml
inner:
  - {type: comet, params: [20, 15, 1], color: [180, 60, 255]}
```

### Data and time

#### Threshold

`threshold` · type 13

The colour depends on the value of an entity: low, middle or high. Limits and colours are those of [colour by value](#colour-by-value), always on here.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Show as | 0 whole ring, 1 bar, 2 dot | 0–2 |
| `param1` | Spread | Extra LEDs on each side | ≥ 0 |

The entity is required. For a bar, prefer Trail with colour by value: at the top of the range, the bar of Threshold shows a single LED.

Example: **Air quality at a glance**

![Air quality at a glance](images/example-threshold-1.svg)

```yaml
inner:
  - {type: threshold, params: [0], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200], brightness: 150}
```

Example: **Humidity as a coloured pointer**

![Humidity as a coloured pointer](images/example-threshold-2.svg)

```yaml
inner:
  - {type: threshold, params: [2, 4], entity: sensor.living_room_humidity, range: [0, 100], limits: [40, 60], limit_colors: [[255, 120, 0], [0, 255, 0], [0, 90, 255]]}
```

#### Countdown

`countdown` · type 24

A ring that empties over a set time. The board measures it.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Seconds | Length | 1–86400 |
| `param1` | Start | Start angle | 0–360 |
| `param2` | Direction | The dark part grows 0 clockwise, 1 anticlockwise | 0–1 |

The entity is required: turning on starts the countdown and turning off cancels it. With a Home Assistant timer, `active` counts as on, but the length is still the one set here.

It goes on if the profile changes or the entity becomes unavailable. A restart of the board cancels it. With limits, the colour follows the percentage left.

Example: **Tea, 4 minutes**

![Tea, 4 minutes](images/example-countdown-1.svg)

```yaml
inner:
  - {type: countdown, params: [240, 0, 0], color: [0, 200, 120], entity: input_boolean.tea_timer}
```

Example: **Laundry timer that turns yellow, then red**

![Laundry timer that turns yellow, then red](images/example-countdown-2.svg)

```yaml
inner:
  - {type: countdown, params: [3600, 0, 0], color: [0, 255, 0], entity: timer.laundry, limits: [10, 30], limit_colors: [[255, 0, 0], [255, 255, 0], [0, 255, 0]]}
```

#### Series

`series` · type 25

Equal sectors, coloured from a list of numbers in one entity, such as `0.12,0.15,0.31`.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Sectors | 0 = as many as the values | 0, 2–48 |
| `param1` | Start | Start angle | 0–360 |

The entity is required. Limits and colours are those of [colour by value](#colour-by-value), always on here.

Home Assistant limits a state to 255 characters: with 24 prices, use up to 3 decimals. A missing or unreadable value leaves its sector as drawn below.

Example: **Energy prices of the day, hour by hour**

![Energy prices of the day, hour by hour](images/example-series-1.svg)

```yaml
inner:
  - {type: series, params: [24, 0], entity: sensor.energy_prices_today, limits: [0.15, 0.25]}
```

Example: **Rain in the next hour, every 5 minutes**

![Rain in the next hour, every 5 minutes](images/example-series-2.svg)

```yaml
inner:
  - {type: series, params: [12, 0], entity: sensor.rain_next_hour, limits: [0.1, 2], limit_colors: [[20, 20, 40], [0, 120, 255], [160, 0, 255]]}
```

### Changing other layers

#### When

`when` · type 18

Shows the next layers only while a condition is true, or for a set time after it becomes true.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Layers | How many of the next layers it controls, counting empty ones | 1–9 |
| `param1` | Condition | 0 on, 1 off, 2 above, 3 below, 4 any change | 0–4 |
| `param2` | Limit | For above and below | any |
| `param3` | Seconds | 0 = as long as the condition is true | 0–86400 |

The entity is required. "Any change" is for doorbells and other event entities; it lasts 10 seconds if no time is given.

With a time set, the layers stay for the whole time, and a new trigger restarts it. The first value after a restart never starts it.

Example: **Flash for 10 seconds when someone rings**

![Flash for 10 seconds when someone rings](images/example-when-1.svg)

```yaml
inner:
  # Any change, 10 seconds, 1 layer
  - {type: when, params: [1, 4, 0, 10], entity: event.doorbell}
  # What it shows
  - {type: strobe, params: [2, 0.5], color: [255, 0, 0]}
```

Example: **Red ring while the freezer is above -15 °C**

![Red ring while the freezer is above -15 °C](images/example-when-2.svg)

```yaml
inner:
  - {type: when, params: [1, 2, -15, 0], entity: sensor.freezer_temperature}
  - {type: pulse, params: [30, 0.2, 1], color: [255, 0, 0]}
```

#### Mask

`mask` · type 19

Keeps an arc of what is below and turns off the rest, or the opposite.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Start | Start angle | 0–360 |
| `param1` | End | End angle. Not used with an entity: the value sets the length | 0–360 |
| `param2` | Mode | 0 keep the arc, 1 turn it off | 0–1 |

Example: **Rainbow progress bar**

![Rainbow progress bar](images/example-mask-1.svg)

```yaml
inner:
  - {type: rainbow, params: [5]}
  - {type: mask, params: [0, 360, 0], entity: sensor.oven_progress, range: [0, 100]}
```

Example: **Leave out the lowest part of the ring**

![Leave out the lowest part of the ring](images/example-mask-2.svg)

```yaml
inner:
  - {type: solid, color: [0, 120, 255]}
  - {type: mask, params: [150, 210, 1]}
```

#### Rotate

`rotate` · type 20

Turns everything below it, by a fixed angle, without stopping, or by the value of an entity.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Angle | Fixed turn | -360–360 |
| `param1` | Speed | Turns per minute, negative is anticlockwise | -60–60 |

With an entity, the value adds 0° (at the minimum) to 360° (at the maximum).

Example: **Finger-shadow clock**

![Finger-shadow clock](images/example-rotate-1.svg)

```yaml
inner:
  - {type: dot, params: [0, 5], color: [255, 255, 255], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
  - {type: dot, params: [0, 3], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  - {type: rotate, params: [180, 0]}
```

The light is opposite to the time, so a finger in the centre casts its shadow on the right hour.

Example: **Moving shade**

![Moving shade](images/example-rotate-2.svg)

```yaml
inner:
  - {type: gradient, params: [0, 300], colors: [[0, 20, 60], [0, 200, 255]]}
  - {type: rotate, params: [0, 10]}
```

#### Repeat

`repeat` · type 22

Repeats what is below around the ring.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Copies | How many in all | 2–12 |
| `param1` | Mode | 0 the whole drawing, turned; 1 the first slice; 2 the first slice, every second one mirrored | 0–2 |

Slices start at 12 o'clock. In mode 0, where the copies meet, the original wins.

Example: **Three comets that chase each other**

![Three comets that chase each other](images/example-repeat-1.svg)

```yaml
inner:
  - {type: comet, params: [10, 40, 0], color: [0, 255, 200]}
  - {type: repeat, params: [3, 0]}
```

Example: **Volume that grows on both sides, from the top to the bottom**

![Volume that grows on both sides, from the top to the bottom](images/example-repeat-2.svg)

```yaml
inner:
  # 0–100 % fills half of the ring
  - {type: trail, params: [0, 0, 0], color: [180, 60, 255], entity: sensor.living_room_volume, range: [0, 200]}
  - {type: repeat, params: [2, 2]}
```

#### Wave

`wave` · type 23

Changes the brightness of everything below it.

| Parameter | Name | Meaning | Values |
|:-:|---|---|---|
| `param0` | Mode | 0 breathe, 1 blink, 2 follow the entity | 0–2 |
| `param1` | Speed | Cycles per minute, for modes 0 and 1 | 1–300 |
| `param2` | Minimum | Lowest brightness | 0–1 |
| `param3` | Maximum | Highest brightness | 0–1 |

Mode 2 needs an entity. While it is unavailable, the brightness stays at the minimum.

Example: **A breathing shade**

![A breathing shade](images/example-wave-1.svg)

```yaml
inner:
  - {type: gradient, params: [0, 360], colors: [[255, 60, 0], [120, 0, 255]]}
  - {type: wave, params: [0, 20, 0.2, 1]}
```

Example: **Dimmer in a dark room**

![Dimmer in a dark room](images/example-wave-2.svg)

```yaml
inner:
  - {type: ticks, params: [12, 3, 0, 1], color: [255, 255, 255]}
  - {type: wave, params: [2, 30, 0.1, 1], entity: sensor.living_room_illuminance, range: [0, 200]}
```

### Rules of a profile

#### Buzzer

![Buzzer](images/buzzer.svg)

`buzzer` · type 14, slot 0

Plays a sound when an entity turns on, while its profile is active.

Sound: 0 `notify`, 1 `alert`, 2 `alarm`, 3 `chime`, 4 `success`, 5 `error`. The sounds differ in rhythm, not in pitch.

Example: **Chime when the oven is done**

```yaml
rules:
  buzzer: {sound: chime, entity: binary_sensor.oven_finished}
```

#### Light rule

![Light rule](images/lux_gate.svg)

`lux_gate` · type 15, slot 1

Shows the profile only when the room is dark enough, read by the light sensor of the board.

Limit in lux.

Example: **Only below 300 lux**

```yaml
rules:
  max_lux: 300
```

#### Radar rule

![Radar rule](images/mmwave_gate.svg)

`mmwave_gate` · type 16, slot 2

Shows the profile only when the radar of the board sees someone near.

Distance in cm.

Example: **Only with someone within 2 metres**

```yaml
rules:
  max_distance: 200
```

#### Presence rule

![Presence rule](images/ha_presence_gate.svg)

`ha_presence_gate` · type 17, slot 3

Shows the profile only while an entity of Home Assistant is on or home.

No parameter: only the entity.

Example: **Only when the living room is occupied**

```yaml
rules:
  presence: binary_sensor.living_room_occupancy
```

#### Activate profile

![Activate profile](images/activate_profile.svg)

`activate_profile` · type 26, slot 4

Shows its profile when an entity turns on, turns off or changes, whatever profile is shown at that moment. The entity can be a binary sensor, a switch, a light or a helper: anything whose states are on and off.

Trigger (`when` in the script): 0 `turns_on`, 1 `turns_off`, 2 `changes`. Seconds: then the previous profile comes back; 0 = the profile stays; -1 (`until_back: true` in the script) = the previous profile comes back when the entity changes again.

- If the sensor starts the rule again before the end, the time restarts.
- If two rules are in progress, the last one started is shown. When it ends, the other one comes back, if it is still in progress.
- If you choose a profile yourself, or an automation does, it stays, and the rules in progress are cancelled. They start again the next time their sensor triggers them.
- The state the sensor already has when the board restarts, or when you create the rule, does not start it. An unavailable sensor changes nothing.
- The first time you use a sensor, reload the ESPHome integration of the device once: until then the board does not receive it, and the rule does not start.
- The other rules of the profile still count: if its light rule is not met, the rings stay dark.
- Saving the profiles while a rule is in progress keeps the previous one as the profile to show after a restart.

The rule needs firmware 3.3 and card 2.3. Starting it when the sensor turns off or changes needs firmware 3.4 and card 2.4; rules made before keep starting when it turns on.

Example: **Show the profile for 30 seconds when someone rings**

```yaml
rules:
  activate: {entity: binary_sensor.doorbell_ringing, seconds: 30}
```

Example: **Show the profile as long as the TV is on**

```yaml
rules:
  activate: {entity: binary_sensor.tv_on, until_back: true}
```

Example: **In the evening, switch to this profile and stay there**

```yaml
rules:
  activate: {entity: binary_sensor.evening, seconds: 0}
```

Example: **On an empty profile: rings dark while the lamp is off**

```yaml
rules:
  activate: {entity: switch.lamp, when: turns_off, until_back: true}
```

Example: **Show the profile for 10 seconds every time the door opens or closes**

```yaml
rules:
  activate: {entity: binary_sensor.front_door, when: changes, seconds: 10}
```

## Combined profiles

Complete profiles made of several primitives. Each one is ready to run as an action of Home Assistant. `profile` is the slot to use, from 0 to 9: **what it holds is replaced**. Add `save: true` to keep the profile after a restart of the board. In the pictures the outer circle is the Inner Aura, and time runs faster than in real life.

| | | |
|:-:|:-:|:-:|
| [Evening clock](#evening-clock) | [Energy now](#energy-now) | [Energy prices](#energy-prices) |
| [Pomodoro timer](#pomodoro-timer) | [Who is home](#who-is-home) | [Pasta timer](#pasta-timer) |
| [Wind](#wind) | [House and outside temperature](#house-and-outside-temperature) | [Camera intrusion alarm](#camera-intrusion-alarm) |
| [Air quality](#air-quality) | [Oven and washing machine](#oven-and-washing-machine) | [Doorbell](#doorbell) |

### Evening clock

![Evening clock](images/profile-clock.svg)

A clock that lights up only in the dark and when someone is near.

```yaml
action: script.the_circle_load_profile
data:
  profile: 0
  name: Clock
  inner:
    # Clock face
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    # Hours
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    # Minutes
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  rules:
    max_lux: 200
    max_distance: 300
```

The hands come after the face, so they cover its marks. The two angle sensors are in `ha_package_the_circle.yaml`.

### Energy now

![Energy now](images/profile-energy.svg)

Power used by the house on one ring, solar power on the other, both from 0 to 6 kW. Sparkles show that you are exporting.

```yaml
action: script.the_circle_load_profile
data:
  profile: 1
  name: Energy
  inner:
    # House, W
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.house_power, range: [0, 6000], limits: [2000, 4500]}
    # One mark for each kW
    - {type: ticks, params: [6, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Solar, W
    - {type: trail, params: [0, 0, 0], color: [255, 150, 0], entity: sensor.solar_power, range: [0, 6000]}
    # Exporting more than 100 W
    - {type: when, params: [1, 2, 100, 0], entity: sensor.grid_export_power}
    - {type: sparkle, params: [0.12, 6], color: [0, 255, 80]}
    - {type: ticks, params: [6, 0, 0, 0], color: [255, 255, 255], brightness: 120}
```

If the orange bar is longer than the other one, the sun covers the house.

### Energy prices

![Energy prices](images/profile-prices.svg)

The 24 prices of the day as sectors, with a pointer on the present hour. The other ring has the colour of the present price.

```yaml
action: script.the_circle_load_profile
data:
  profile: 2
  name: Prices
  inner:
    # Price of each hour
    - {type: series, params: [24, 0], entity: sensor.energy_prices_today, limits: [0.15, 0.25], brightness: 150}
    # Black edge, so that the pointer stands out
    - {type: dot, params: [0, 4], color: [0, 0, 0], entity: sensor.hour_of_day, range: [0, 24]}
    # Present hour
    - {type: dot, params: [0, 2], color: [255, 255, 255], entity: sensor.hour_of_day, range: [0, 24]}
  outer:
    # Present price
    - {type: threshold, params: [0], entity: sensor.energy_price_now, range: [0, 0.5], limits: [0.15, 0.25], brightness: 120}
```

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
template:
  - sensor:
      # A list such as 0.121,0.115,... : replace the entity and the attribute with yours
      - name: Energy prices today
        state: >
          {{ state_attr('sensor.my_prices', 'prices') | map('round', 3) | join(',') }}
        availability: >
          {{ state_attr('sensor.my_prices', 'prices') is not none }}
      - name: Hour of day
        state: "{{ now().hour + now().minute / 60 }}"
```

</details>

### Pomodoro timer

![Pomodoro timer](images/profile-pomodoro.svg)

25 minutes of work in red, then 5 minutes of break in green. The other ring counts the finished rounds, up to four.

```yaml
action: script.the_circle_load_profile
data:
  profile: 3
  name: Pomodoro
  inner:
    # Work, 25 minutes
    - {type: countdown, params: [1500, 0, 0], color: [255, 30, 0], entity: input_boolean.pomodoro_focus}
    # Break, 5 minutes
    - {type: countdown, params: [300, 0, 0], color: [0, 220, 80], entity: input_boolean.pomodoro_break}
    # Five equal parts: 5 minutes of work or 1 of break
    - {type: ticks, params: [5, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Four wide marks
    - {type: ticks, params: [4, 0, 10, 0], color: [255, 120, 0]}
    # To the middle of each quarter
    - {type: rotate, params: [45, 0]}
    # Shows only the finished ones
    - {type: mask, params: [0, 360, 0], entity: counter.pomodoro, range: [0, 4]}
  rules:
    buzzer: {sound: chime, entity: input_boolean.pomodoro_break}
```

To start, turn on `input_boolean.pomodoro_focus`. The automations go from work to break and back, and stop after four rounds.

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
input_boolean:
  pomodoro_focus:
    name: Pomodoro focus
  pomodoro_break:
    name: Pomodoro break

counter:
  pomodoro:
    name: Pomodoro rounds
    minimum: 0
    maximum: 4

automation:
  - alias: Pomodoro - from work to break
    id: pomodoro_focus_over
    triggers:
      - trigger: state
        entity_id: input_boolean.pomodoro_focus
        to: "on"
        for:
          minutes: 25
    actions:
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pomodoro_focus
      - action: counter.increment
        target:
          entity_id: counter.pomodoro
      - action: input_boolean.turn_on
        target:
          entity_id: input_boolean.pomodoro_break
  - alias: Pomodoro - from break to work
    id: pomodoro_break_over
    triggers:
      - trigger: state
        entity_id: input_boolean.pomodoro_break
        to: "on"
        for:
          minutes: 5
    actions:
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pomodoro_break
      - if:
          - condition: numeric_state
            entity_id: counter.pomodoro
            below: 4
        then:
          - action: input_boolean.turn_on
            target:
              entity_id: input_boolean.pomodoro_focus
        else:
          - action: counter.reset
            target:
              entity_id: counter.pomodoro
```

</details>

### Who is home

![Who is home](images/profile-presence.svg)

Each person has a quarter of the ring, coloured while they are home and grey while they are out. The other ring breathes while someone is in the living room.

```yaml
action: script.the_circle_load_profile
data:
  profile: 4
  name: At home
  inner:
    # A grey quarter…
    - {type: arc, params: [5, 85], color: [35, 35, 45]}
    # …repeated four times
    - {type: repeat, params: [4, 1]}
    # Anna is home
    - {type: when, params: [1, 0, 0, 0], entity: person.anna}
    - {type: arc, params: [5, 85], color: [255, 120, 0]}
    # Ben is home
    - {type: when, params: [1, 0, 0, 0], entity: person.ben}
    - {type: arc, params: [95, 175], color: [0, 120, 255]}
    # Carla is home
    - {type: when, params: [1, 0, 0, 0], entity: person.carla}
    - {type: arc, params: [185, 265], color: [255, 0, 120]}
    # Dan is home
    - {type: when, params: [1, 0, 0, 0], entity: person.dan}
    - {type: arc, params: [275, 355], color: [0, 220, 90]}
  outer:
    # Living room occupied
    - {type: when, params: [1, 0, 0, 0], entity: binary_sensor.living_room_occupancy}
    - {type: pulse, params: [10, 0.15, 0.7], color: [90, 120, 255]}
```

This uses all 10 layers of the ring. For three people, use thirds: arcs of 110° and Repeat with 3 copies.

### Pasta timer

![Pasta timer](images/profile-pasta.svg)

Nine minutes, one mark each. The ring is green, then yellow, and red in the last minute. When the pasta is ready, the other ring blinks and the buzzer sounds.

```yaml
action: script.the_circle_load_profile
data:
  profile: 5
  name: Pasta
  inner:
    # 9 minutes, colour by percentage left
    - {type: countdown, params: [540, 0, 0], color: [0, 255, 0], entity: input_boolean.pasta_timer, limits: [11.2, 34], limit_colors: [[255, 0, 0], [255, 255, 0], [0, 255, 0]]}
    # One mark a minute
    - {type: ticks, params: [9, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Ready: shows 2 layers
    - {type: when, params: [2, 0, 0, 0], entity: input_boolean.pasta_ready}
    - {type: solid, color: [255, 80, 0]}
    # Blinks
    - {type: wave, params: [1, 60, 0.1, 1]}
  rules:
    buzzer: {sound: alarm, entity: input_boolean.pasta_ready}
    activate: {entity: binary_sensor.pasta_in_progress, until_back: true}
```

Turn on `input_boolean.pasta_timer`: the profile appears by itself, and the previous one comes back after the signal. For another shape, change the seconds, the number of marks and the minutes of the automation. For the last minute in red, set the first limit just above 100 divided by the minutes.

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
input_boolean:
  pasta_timer:
    name: Pasta timer
  pasta_ready:
    name: Pasta ready

template:
  - binary_sensor:
      # On from the start of the timer to the end of the signal
      - name: Pasta in progress
        state: >
          {{ is_state('input_boolean.pasta_timer', 'on')
             or is_state('input_boolean.pasta_ready', 'on') }}

automation:
  - alias: Pasta - ready
    id: pasta_ready
    triggers:
      - trigger: state
        entity_id: input_boolean.pasta_timer
        to: "on"
        for:
          minutes: 9
    actions:
      # First the signal, then the timer: the profile must not go away in between
      - action: input_boolean.turn_on
        target:
          entity_id: input_boolean.pasta_ready
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pasta_timer
      - delay:
          minutes: 1
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pasta_ready
```

</details>

### Wind

![Wind](images/profile-wind.svg)

A compass with a pointer on where the wind comes from. The other ring shows the speed from 0 to 100 km/h, a white dot for the gusts, and blinks when they pass 60.

```yaml
action: script.the_circle_load_profile
data:
  profile: 6
  name: Wind
  inner:
    # Compass points
    - {type: ticks, params: [8, 2, 0, 2], colors: [[60, 60, 80], [150, 150, 190]]}
    # North
    - {type: dot, params: [0, 2], color: [255, 0, 0]}
    # Where it comes from
    - {type: dot, params: [0, 9], color: [0, 220, 255], entity: sensor.wind_bearing, range: [0, 360]}
  outer:
    # Speed, km/h
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.wind_speed, range: [0, 100], limits: [30, 60]}
    # Gusts
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.wind_gust_speed, range: [0, 100]}
    # Gusts above 60 km/h
    - {type: when, params: [1, 2, 60, 0], entity: sensor.wind_gust_speed}
    # Blinks
    - {type: wave, params: [1, 60, 0.3, 1]}
```

To show where the wind goes instead, add Rotate by 180° after the pointer, and draw the marks and the north after it.

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
template:
  - sensor:
      # Replace weather.home with your weather entity
      - name: Wind bearing
        unit_of_measurement: "°"
        state: "{{ state_attr('weather.home', 'wind_bearing') }}"
        availability: "{{ state_attr('weather.home', 'wind_bearing') is number }}"
      - name: Wind speed
        unit_of_measurement: km/h
        state: "{{ state_attr('weather.home', 'wind_speed') }}"
        availability: "{{ state_attr('weather.home', 'wind_speed') is number }}"
      - name: Wind gust speed
        unit_of_measurement: km/h
        state: "{{ state_attr('weather.home', 'wind_gust_speed') }}"
        availability: "{{ state_attr('weather.home', 'wind_gust_speed') is number }}"
```

</details>

### House and outside temperature

![House and outside temperature](images/profile-temperature.svg)

Two thermometers with the same scale, from -10 to 40 °C, so you can compare them at a glance. A green dot marks the target of the thermostat, and the outside ring sparkles below zero.

```yaml
action: script.the_circle_load_profile
data:
  profile: 7
  name: Temperatures
  inner:
    # The whole scale
    - {type: gradient, params: [0, 360], colors: [[0, 60, 255], [255, 30, 0]]}
    # Up to the house temperature
    - {type: mask, params: [0, 360, 0], entity: sensor.living_room_temperature, range: [-10, 40]}
    # Every 10 °C
    - {type: ticks, params: [5, 0, 0, 0], color: [255, 255, 255]}
    # Target
    - {type: dot, params: [0, 2], color: [0, 255, 0], entity: sensor.thermostat_target, range: [-10, 40]}
  outer:
    - {type: gradient, params: [0, 360], colors: [[0, 60, 255], [255, 30, 0]]}
    # Up to the outside temperature
    - {type: mask, params: [0, 360, 0], entity: sensor.outside_temperature, range: [-10, 40]}
    - {type: ticks, params: [5, 0, 0, 0], color: [255, 255, 255]}
    # Below 0 °C
    - {type: when, params: [1, 3, 0, 0], entity: sensor.outside_temperature}
    - {type: sparkle, params: [0.12, 4], color: [190, 220, 255]}
```

Mask works only on the layers below it, so the marks and the dot, drawn later, are always complete.

### Camera intrusion alarm

![Camera intrusion alarm](images/profile-camera.svg)

Normally a dim clock. If a camera sees a person while the alarm is armed, red and blue halves turn for 30 seconds and the buzzer sounds. The other ring shows which side of the house it is.

```yaml
action: script.the_circle_load_profile
data:
  profile: 8
  name: Cameras
  inner:
    # Clock face
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    # Hours
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    # Minutes
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
    # Alarm: shows 3 layers for 30 seconds
    - {type: when, params: [3, 0, 0, 30], entity: binary_sensor.intrusion}
    - {type: arc, params: [0, 180], color: [255, 0, 0]}
    - {type: arc, params: [180, 360], color: [0, 40, 255]}
    # Turns the two halves
    - {type: rotate, params: [0, 30]}
  outer:
    # Front door camera, 30 seconds
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.front_door_person}
    - {type: arc, params: [315, 45], color: [255, 0, 0]}
    # Driveway camera, 30 seconds
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.driveway_person}
    - {type: arc, params: [45, 135], color: [255, 0, 0]}
    # Garden camera, 30 seconds
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.garden_person}
    - {type: arc, params: [135, 225], color: [255, 0, 0]}
    # Garage camera, 30 seconds
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.garage_person}
    - {type: arc, params: [225, 315], color: [255, 0, 0]}
    # Blinks
    - {type: wave, params: [1, 60, 0.2, 1]}
  rules:
    buzzer: {sound: alarm, entity: binary_sensor.intrusion}
    activate: {entity: binary_sensor.intrusion, seconds: 30}
```

If another profile is shown, this one takes its place for the 30 seconds. Set the four arcs as your cameras are placed around the house. They show a person also when the alarm is off. The rings are a visual sign, not a security system.

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
template:
  - binary_sensor:
      - name: Intrusion
        device_class: safety
        state: >
          {{ states('alarm_control_panel.home') in ['armed_away', 'armed_night', 'triggered']
             and (is_state('binary_sensor.front_door_person', 'on')
                  or is_state('binary_sensor.driveway_person', 'on')
                  or is_state('binary_sensor.garden_person', 'on')
                  or is_state('binary_sensor.garage_person', 'on')) }}
```

</details>

### Air quality

![Air quality](images/profile-air.svg)

CO₂ from 400 to 2000 ppm on one ring, which breathes when it is time to open a window. Humidity as a pointer on the other, over a green comfort zone from 40 to 60 %.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Air
  inner:
    # CO₂, ppm
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200]}
    # Above 1200 ppm
    - {type: when, params: [1, 2, 1200, 0], entity: sensor.living_room_co2}
    # Breathes
    - {type: wave, params: [0, 20, 0.25, 1]}
  outer:
    # Comfort zone, 40–60 %
    - {type: arc, params: [144, 216], color: [0, 70, 25]}
    # Humidity
    - {type: dot, params: [0, 3], color: [0, 150, 255], entity: sensor.living_room_humidity, range: [0, 100]}
```

### Oven and washing machine

![Oven and washing machine](images/profile-appliances.svg)

One ring for each appliance. When one finishes, its ring breathes in green for a minute; the oven also sounds.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Appliances
  inner:
    # Oven
    - {type: trail, params: [0, 0, 1], colors: [[255, 200, 0], [255, 30, 0]], entity: sensor.oven_progress, range: [0, 100]}
    # Finished, 60 seconds
    - {type: when, params: [1, 0, 0, 60], entity: binary_sensor.oven_finished}
    - {type: pulse, params: [20, 0.2, 1], color: [0, 255, 0]}
  outer:
    # Washing machine
    - {type: trail, params: [0, 0, 0], color: [0, 110, 255], entity: sensor.washing_machine_progress, range: [0, 100]}
    # Finished, 60 seconds
    - {type: when, params: [1, 0, 0, 60], entity: binary_sensor.washing_machine_finished}
    - {type: pulse, params: [20, 0.2, 1], color: [0, 255, 0]}
  rules:
    buzzer: {sound: success, entity: binary_sensor.oven_finished}
```

### Doorbell

![Doorbell](images/profile-doorbell.svg)

When someone rings, two blue arcs turn and the buzzer sounds. After 30 seconds the previous profile comes back.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Doorbell
  inner:
    # One arc…
    - {type: arc, params: [0, 60], color: [0, 120, 255]}
    # …and its copy opposite
    - {type: repeat, params: [2, 0]}
    # Turns both
    - {type: rotate, params: [0, 20]}
  outer:
    - {type: pulse, params: [60, 0.1, 1], color: [255, 255, 255]}
  rules:
    buzzer: {sound: chime, entity: binary_sensor.doorbell_ringing}
    activate: {entity: binary_sensor.doorbell_ringing, seconds: 30}
```

The rule needs a binary sensor. If your doorbell is an event entity, this one turns on for five seconds at every ring. The rings show the profile for 30 seconds in any case.

<details>
<summary>Helpers, sensors and automations for Home Assistant</summary>

```yaml
template:
  - triggers:
      - trigger: state
        entity_id: event.doorbell
        not_from:
          - unavailable
          - unknown
        not_to:
          - unavailable
          - unknown
    binary_sensor:
      - name: Doorbell ringing
        state: "{{ true }}"
        auto_off:
          seconds: 5
```

</details>

### Show a profile only when it is needed

The rule [Activate profile](#activate-profile) does it without automations, as in the pasta timer, the cameras and the doorbell. Load these profiles with `show: false` to leave the present one on the rings.

For a condition that is not a binary sensor, make a [template binary sensor](https://www.home-assistant.io/integrations/template/). This one is on in the evening:

```yaml
template:
  - binary_sensor:
      - name: Evening
        state: "{{ now().hour >= 20 }}"
```

## Actions

All start with `esphome.<device>_`, such as `esphome.the_circle_set_profile`.

| Action | What it does | Fields |
|---|---|---|
| `configure_layer` | Create a layer | `profile, strip, layer, type, color_r/g/b, param0-3, entity_id, value_min, value_max, intensity` |
| `set_layer_color` | Set one colour, 0–3 | `profile, strip, layer, color_index, r, g, b` |
| `set_threshold` | Set colour by value | `profile, strip, layer, enabled, threshold1, threshold2, r0-2, g0-2, b0-2` |
| `bind_entity` | Bind a layer to another entity | `profile, strip, layer, entity_id, value_min, value_max` |
| `clear_layer` | Remove a layer | `profile, strip, layer` |
| `configure_control_layer` | Create a rule | `profile, slot, type, param0, entity_id` |
| `configure_activate_rule` | Create an activation rule | `profile, trigger, seconds, entity_id` |
| `clear_control_layer` | Remove a rule | `profile, slot` |
| `set_profile` | Show a profile | `profile_index` |
| `next_profile` | Next profile, then again from the first | — |
| `prev_profile` | Previous profile | — |
| `rename_profile` | Rename, up to 15 characters | `profile, name` |
| `save_profiles` | Save all the profiles to flash, rules included | — |
| `get_profiles` | Return the list of the profiles (YAML action) | — |
| `get_profile` | Return a complete profile (YAML action) | `profile` |
| `get_profile_config` | Publish a profile on the text sensor | `profile` |
| `refresh_profiles_list` | Publish a new revision on the text sensor | — |

## Touch pads and web page

Right and OK show the next profile, Left and Esc the previous one, from the first to the last and round again.

The web page of the board can also edit layers: choose profile, strip and layer, then the primitive, its parameters, colour and entity. It does not show the values already saved, so the card is easier.

### Two pads together

Pressing any two pads within a quarter of a second switches the rings off and **blocks** them, with a scale going down. Pressing two pads again brings back the last profile you chose, with a scale going up. If the rings were only off, two pads switch them on.

While The Circle is blocked:

- The rings stay off. If an automation or a person switches them on in Home Assistant, they go off again at once. Your presence or radar automations need no change.
- The Activate profile rules do nothing, and what they missed is not made up for later. The buzzer rules and the network tunes are silent.
- A single pad does nothing.
- The block survives a restart and a power cut.

The `Block` switch sets and clears the block from Home Assistant, without a sound. Clearing it there does not switch the rings on. To keep an automation from trying at all, use the switch as a condition:

```yaml
conditions:
  - condition: state
    entity_id: switch.the_circle_block
    state: "off"
```

### Sounds of the board

| Sound | When |
| --- | --- |
| Beep | One pad pressed, a quarter of a second later |
| Scale down, scale up | Two pads: rings off, rings on |
| Start-up tune | Power is applied; not after an update or an automatic restart |
| Network connected | WiFi connects after a start, or comes back after an announced loss |
| Network lost | WiFi has been missing for 10 seconds, once |

The `System Sounds` switch silences the last three. The tunes are in `the-circle.yaml` in RTTTL format and can be changed there. In a configuration of your own, call `pad_pressed` from each pad and give the component its sounds:

```yaml
the_circle:
  # ...the options shown under Installation
  on_pad:        # one pad alone
    - script.execute: touch_beep
  on_pads_off:   # two pads, rings off
    - rtttl.play: "off:d=16,o=5,b=240:c6,b,a,g,f,e,d,c"
  on_pads_on:    # two pads, rings on
    - rtttl.play: "on:d=16,o=5,b=240:c,d,e,f,g,a,b,c6"

binary_sensor:
  - platform: esp32_touch
    name: "Touch Right"
    pin: GPIO15
    threshold: 330
    on_press:
      # A different number for each pad, then +1 (next) or -1 (previous profile)
      - lambda: id(circle).pad_pressed(2, 1);
```

## Home Assistant package

`ha_package_the_circle.yaml` contains:

- the template sensors for the angles of the clock: `sensor.the_circle_clock_hour_angle`, `sensor.the_circle_clock_min_angle` and `sensor.the_circle_clock_sec_angle`. Home Assistant updates them once a minute;
- the script `the_circle_load_profile` described [above](#from-home-assistant);
- six older scripts with ready profiles, and `the_circle_setup_all_presets`, which runs them all and saves. Their entities are examples to replace.

## JSON export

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

- `esphome.the_circle_get_profiles` → `{"active":0,"count":10,"layers":10,"types":26,"triggers":3,"leds":[263,133,0],"profiles":[{"i":0,"n":"Clock"},...]}`
- `esphome.the_circle_get_profile` → `{"p":0,"n":"Clock","s":[{"i":0,"l":[{"i":0,"t":1,...}]}],"cl":[...]}` (`cl` = control layers)

A strip that is not fitted reports 0 LEDs. `types` is the highest primitive type of this firmware (since v3.1).

Since v3.1 a profile leaves out what has its default value, so the text is about 40% shorter: strips without layers, black colours after the first, `int` 255, `vn` 0, `vx` 100, `hv` 0, thresholds that are off (`th`) and parameters 4–7 when they are 0. Card 2.0 and later read it. What is saved in flash does not change.

The text sensor `profiles_list` holds only `{"active":1,"rev":12}`: it changes with every edit or profile switch, so a card knows when to read again. `profile_config` holds the whole profile if it fits, otherwise `{"p":1,"rev":12}`.

## Saving profiles

Changes are lost at a restart until you save them, with the card, `save: true` or the action `save_profiles`.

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

### Upgrading from an earlier 3.x

Rebuild with 3.5; profiles do not change. Types 18–21 need card 2.1 and types 22–25 need card 2.2. The activation rule (26) needs card 2.3, and card 2.4 to choose its trigger. If you go back to an earlier version, layers with types it does not know are not loaded.

### Upgrading from 2.x

Set `layers_per_strip: 10` and compile again. The card needs version 2.0 to show the new layers.

## Files

| Path | Content |
|---|---|
| `the-circle.yaml` | Complete ESPHome configuration |
| `the-circle-minimal-test.yaml` | Test of the LEDs only, without the component |
| `ha_package_the_circle.yaml` | Clock sensors and scripts for Home Assistant |
| `components/the_circle/` | The component |
| `docs/SPEC.md` | Specification |
| `images/` | Pictures, made by the card repository |
| `tests/` | Tests that run on a PC |
| `translations/` | Entity names in five languages |

## Troubleshooting

| What you see | What to do |
|---|---|
| A layer stays at the start of its range | Reload the ESPHome integration of the device, if the entity is new. Then check its `range` |
| The rings stay dark | A rule may hide the profile. Check that the lights of the rings are on too: they are off after a restart |
| A layer does not show | A later layer on the same ring may cover it |
| A When layer controls the wrong layers | It counts empty positions too |
| The profile is gone after a restart | It was not saved |
| The profile changes by itself | An activation rule of another profile has started. The log says which one |

### Touch pads that fire on their own

On ESP32 classic a pad reads *touched* when its raw value drops **below**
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

### Link error: `undefined reference to get_execute_arg_value<int>`

Solved since v1.4. If you write your own `register_service()` handlers, use `int32_t`, never `int`, for whole numbers: ESPHome defines this function only for `int32_t`, `float` and `std::string` ([issue #14470](https://github.com/esphome/esphome/issues/14470)).

## License

MIT
