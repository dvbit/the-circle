# The Circle 3.x: new primitives and 10 layers

Specification, 30 December 2026

The Circle gets eight new primitives and 10 layers per ring, in three releases. Release 3.0 first fixes how profiles are saved, because extra layers make that problem bigger.

The work starts from firmware 2.2 and The Circle Card 1.2. The component stays generic.

## Releases

| Release | Component | Card |
| --- | --- | --- |
| 3.0 | Saving fix, 10 layers, free-memory and loop-time sensors | 2.0: 10 layers |
| 3.1 | When, Mask, Rotate, Ticks | 2.1: the four new types |
| 3.2 | Repeat, Wave, Countdown, Series | 2.2: the four new types |
| 3.3 | Activate, a rule that shows its profile when a binary sensor turns on | 2.3: the new rule |
| 3.4 | Activate starts when the entity turns on, turns off or changes | 2.4: choice of the trigger |
| 3.5 | Two pads together: rings off and blocked; start-up and network tunes | no change |

Each release is compiled, reviewed and installed only after approval.

## Rules for all primitives

- The last layer still wins and colours are never blended. Mask, Rotate, Repeat and Wave move, hide or dim what the layers below have drawn. Layers above them are not affected.
- Every new primitive fits the existing layer action: four parameters, one entity with its minimum and maximum, one intensity.
- The existing 17 types keep their numbers and behaviour. The new ones take 18 to 25.
- 0° is 12 o’clock and angles run clockwise.
- An entity that is `unavailable` or `unknown` never triggers anything and never draws anything.
- Out-of-range parameters are limited to the nearest valid value and logged as a warning.

## Release 3.0: saving and layers

1. Each ring has 10 layers per profile. The number of profiles (10) and of control layers (4) does not change.
2. Profiles saved with 2.2 load unchanged. Layers 1 to 6 keep their storage slots and layers 7 to 10 get new ones.
3. Saving no longer queues every layer in memory at once, and skips layers that have not changed.
4. Repeated saves no longer lose memory.
5. `layers_per_strip` accepts 1 to 10 and can no longer exceed the space reserved in the code.
6. The [ESPHome debug component](https://esphome.io/components/debug/) adds two diagnostic sensors: free memory and loop time.
7. The LED data rate stays at 1 MHz. The loop time measured with 10 layers decides whether to test a faster one.

## Release 3.1: first four primitives

### When (18)

Shows the next layers only while a condition is true, or for a set time after it becomes true.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: layers controlled | 1 to 9, counting empty ones | 1 |
| Parameter 1: condition | 0 on, 1 off, 2 above, 3 below, 4 any change | 0 |
| Parameter 2: threshold | Any number, for above and below | 0 |
| Parameter 3: seconds | 0 = as long as the condition is true, at most 86400 | 0 |
| Entity | Required | None |

- With a time set, the layers stay visible for the whole time even if the entity goes back. A new trigger restarts the time.
- “Any change” is for doorbells and other event entities. It needs a time, and uses 10 seconds if none is given.
- The first value received after a restart never starts a timed alert.
- The time keeps running if the profile is changed meanwhile.

### Mask (19)

Keeps an arc of what is below and turns off the rest.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: start angle | 0 to 360 | 0 |
| Parameter 1: end angle | 0 to 360 | 360 |
| Parameter 2: mode | 0 keep the arc, 1 turn off the arc | 0 |
| Entity | Optional, sets the arc length from the start angle | None |

An entity at its minimum leaves no arc. At its maximum the arc is the full ring.

### Rotate (20)

Turns everything below it.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: fixed angle | -360 to 360 | 0 |
| Parameter 1: speed | -60 to 60 turns per minute, negative is anticlockwise | 0 |
| Entity | Optional, adds 0 to 360° | None |

### Ticks (21)

Draws evenly spaced marks, starting at 12 o’clock.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: marks | 1 to 60 | 12 |
| Parameter 1: larger mark every | 0 to 60, 0 = none | 3 |
| Parameter 2: size of normal marks | 0 to 10 extra LEDs on each side | 0 |
| Parameter 3: size of larger marks | 0 to 10 extra LEDs on each side | 1 |
| Colour 1 and colour 2 | Normal marks and larger marks | White; colour 2 follows colour 1 if black |

### Data for the card

The text that `get_profile` returns leaves out empty strips and everything that has its default value. `get_profiles` also tells the highest primitive type, so a card offers only what the board knows. The format saved in flash does not change.

## Release 3.2: other four primitives

### Repeat (22)

Repeats what is below around the ring.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: copies | 2 to 12 | 2 |
| Parameter 1: mode | 0 whole drawing, 1 first slice, 2 first slice mirrored | 0 |

Mode 0 overlays turned copies of the whole ring, and the original wins where they meet, so a comet becomes several comets that are always visible. Modes 1 and 2 use only the slice that starts at 12 o’clock.

### Wave (23)

Changes the brightness of everything below it.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: mode | 0 breathe, 1 blink, 2 follow the entity | 0 |
| Parameter 1: cycles per minute | 1 to 300 | 30 |
| Parameter 2: minimum brightness | 0 to 1 | 0.1 |
| Parameter 3: maximum brightness | 0 to 1 | 1 |
| Entity | Required for mode 2 | None |

### Countdown (24)

Draws a ring that empties over a set time, measured by the board.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: seconds | 1 to 86400 | 60 |
| Parameter 1: start angle | 0 to 360 | 0 |
| Parameter 2: direction in which the dark part grows | 0 clockwise, 1 anticlockwise | 0 |
| Entity | Required: on (or `active`, for a timer) starts it, off cancels it | None |
| Thresholds | Optional, colour by percentage left | Off |

It keeps running if the profile is changed. A restart of the board cancels it.

### Series (25)

Colours equal sectors from a list of numbers in one entity, such as `0.12,0.15,0.31`.

| Setting | Values | Default |
| --- | --- | --- |
| Parameter 0: sectors | 0 = as many as the values, or 2 to 48 | 0 |
| Parameter 1: start angle | 0 to 360 | 0 |
| Entity | Required, comma-separated numbers | None |
| Thresholds | Two limits and three colours | Green, yellow, red |

Home Assistant limits a state to 255 characters. A missing or invalid value leaves its sector as drawn below.

## Release 3.3: Activate rule

### Activate (26)

A rule of the profile, like buzzer, light, radar and presence. It has its own slot (4), one per profile. It is watched for all ten profiles, whichever is shown.

| Setting | Meaning |
|---|---|
| Entity | Binary sensor of Home Assistant |
| `param0` above 0 | The profile is shown for this many seconds (at most 86400), then the previous one returns |
| `param0` = 0 | The profile stays |
| `param0` = -1 | The previous profile returns when the sensor turns off; no time is counted |

1. The rule starts when the sensor goes from off to on. If it turns on again while the time runs, the time restarts.
2. With several rules in progress, the last one started is shown. When it ends, the one before it returns if it is still in progress, otherwise the starting profile.
3. A profile chosen by hand, by touch or by an automation stays: the rules in progress are cancelled, and start again at the next turn-on.
4. After a restart the starting profile returns. A sensor that is already on does not start the rule.
5. While the sensor is unavailable or unknown nothing changes.
6. The light, radar and presence rules still apply to the profile that is activated.
7. Saving to flash keeps the starting profile as the current one, not the one shown by a rule.

The actions do not change: `configure_control_layer` with slot 4, type 26 and `param0`. Saved data of earlier releases stays valid: the new slot has its own keys. `get_profiles` reports `types: 26`; card 2.3 offers the rule only from that value on.

Acceptance: every point above is covered by `tests/test_layers.cpp`, and the saving by `tests/test_storage.cpp`.

## Release 3.4: trigger of the Activate rule

`param1` of Activate (26) says what starts the rule:

| `param1` | Starts when the entity | "Until it changes again" (`param0` = -1) |
|---|---|---|
| 0 | turns on; the default, and the value of rules saved by 3.3 | the previous profile returns when it turns off |
| 1 | turns off | the previous profile returns when it turns on |
| 2 | changes, either way | not available: only the seconds count, and -1 becomes 0 |

1. With `param1` = 2 each change restarts the time.
2. The first value after a restart, or for a new rule, starts nothing, whatever the trigger.
3. `unavailable` and `unknown` are no change: the state after them is compared with the last valid one.
4. New action `configure_activate_rule` with `profile`, `trigger`, `seconds` and `entity_id`. `configure_control_layer` keeps its fields, because Home Assistant requires every field of an action; with it the trigger is always 0.
5. `get_profiles` reports `triggers: 3`; card 2.4 offers the choice only if it is there.

Acceptance: every point above is covered by `tests/test_layers.cpp`.

## Release 3.5: two pads, block and sounds

Two pads, any two, pressed within 0.25 s:

1. With a ring on: all rings go off and the block is set. With all rings off, or blocked: the block is cleared and the last profile chosen comes back.
2. A single pad acts 0.25 s after the press, beep included, so that a pair does not change the profile. For one second after a pair, a third finger does nothing.

While blocked:

3. The rings are drawn black, and a light switched on by anyone goes off at once.
4. The Activate rules in progress end, and new triggers are lost, not postponed. Buzzer rules, network tunes and the start-up tune are silent. A single pad does nothing.
5. The block is written to flash at once and survives a restart.
6. The `Block` switch shows, sets and clears it. Clearing it from Home Assistant does not switch the rings on. A profile chosen meanwhile is kept for later.

Sounds:

7. Two pads: a scale of about half a second, down when the rings go off, up when they come back. It always plays, and only for the pads.
8. Start-up: when power is applied, not after an update or an automatic restart. Without WiFi, ESPHome restarts the board every 15 minutes (`reboot_timeout`).
9. Network connected: the first connection after a start, or the return after an announced loss. Network lost: once, after 10 s without WiFi. "Network" is WiFi, not Home Assistant.
10. The `System Sounds` switch turns off the sounds of points 8 and 9.

Acceptance: points 1 to 6 are covered by `tests/test_layers.cpp`, the lights and sounds are checked on the board.

## Example setups

| Setup | Layers, bottom to top |
| --- | --- |
| Finger-shadow clock | Hour dot, minute dot, Rotate 180° |
| Doorbell over the clock | Ticks, three hands, When (any change, 10 s, 1 layer), Strobe |
| Rainbow oven progress | Rainbow, Mask bound to the oven progress |
| Three chasing comets | Comet, Repeat 3 |
| Kitchen timer | Ticks, Countdown bound to a helper |
| Energy prices of the day | Series with 24 values, dot bound to the hour from 0 to 24 |

### Profiles in YAML

Since 3.2.1, `script.the_circle_load_profile` in `ha_package_the_circle.yaml` replaces a whole profile from a short description.

- Rings: `inner`, `outer`, `glow`, each a list of layers in drawing order. A missing `glow` is left as it is.
- Layer: `type`, `params`, `color` or `colors`, `entity`, `range`, `limits`, `limit_colors`, `brightness`. Missing values take the defaults of the component.
- Rules: `buzzer` (`sound`, `entity`), `max_lux`, `max_distance`, `presence`. Missing rules are removed.
- An unknown type or more than 10 layers on a ring stops the script before it changes anything, with an error in the log.

The examples of both README files use this description. Their data is in `tools/profiles.json` of the card repository, which also draws their pictures.

## Card and web page

- The card shows 10 layers and names each parameter, with a menu where the values are fixed choices.
- It adds fields for colour 2, thresholds and entity to the types that use them.
- The preview draws the new types. When is shown as active while it is being edited.
- The ESPHome web page offers 10 layers and the new types.
- Texts are in English, French, Italian, Spanish and German.

## Animations

- Every primitive has a short looping animation that shows what it does.
- The card shows them where a primitive is chosen, with a one-line description. It shows a still picture when the device asks for reduced motion.
- The README files on GitHub show the same animations, for the card and for the component.
- The format is animated SVG: sharp at any size, and small enough to be drawn by the card itself.
- Release 3.0 covers the 17 existing primitives. The eight new ones get theirs with 3.1 and 3.2.

## Logs

| Level | What is logged |
| --- | --- |
| Error | A save that failed, with the layer concerned |
| Warning | Corrected parameters, missing entity, unreadable Series values |
| Info | Layer configured, profiles saved with the number of layers written |
| Debug | When starts and ends, Countdown starts, ends or is cancelled |

## Delivery

- Commented code with references to this specification and to the official documentation.
- Component on GitHub in `dvbit/the-circle`, card in a format HACS can install from `dvbit/the-circle-card`.
- README in English and Italian with the examples above, an icon for each primitive, and this specification in the repository.
- Commit messages that list the changes.

## Acceptance tests

1. All profiles saved with 2.2 are identical after installing 3.0 and restarting.
2. A profile with 10 layers on both rings survives a restart.
3. After 20 saves in a row, free memory returns to within 2 KB of its starting value.
4. The clock and the finger-shadow profile look the same as before.
5. Every setup in the examples table works on The Circle.
6. The loop time with 10 layers per ring is measured and reported.

## Not included

- Colour blending, general brightness and more than 10 profiles.
- Changes to the existing profiles, the automations or the radar.
