"""
The Circle – ESPHome external component
========================================
Composable LED-ring notification system with HA entity binding.

Architecture:
  - 3 concentric circular LED strips (Inner Aura, Outer Aura, Inner Glow)
  - Up to 10 profiles, each with up to 10 layers (primitives) per strip
  - Painter's algorithm compositing (last layer wins)
  - Runtime HA entity binding via CustomAPIDevice

Ref: ESPHome external_components docs
  https://esphome.io/components/external_components.html
  https://developers.esphome.io/contributing/code/
"""

from esphome import automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components.light import LightState
from esphome.components import sensor, output

# ---------------------------------------------------------------------------
# Namespace & class registration
# ---------------------------------------------------------------------------
the_circle_ns = cg.esphome_ns.namespace("the_circle")
TheCircleComponent = the_circle_ns.class_(
    "TheCircleComponent", cg.Component
)

# Ensure light component is loaded before us
DEPENDENCIES = ["light", "api"]

# ---------------------------------------------------------------------------
# Config keys
# ---------------------------------------------------------------------------
CONF_STRIPS = "strips"
CONF_LIGHT_ID = "light_id"
CONF_NUM_PROFILES = "num_profiles"
CONF_LAYERS_PER_STRIP = "layers_per_strip"
CONF_LUX_SENSOR_ID = "lux_sensor_id"
CONF_PRESENCE_DISTANCE_ID = "presence_distance_id"
CONF_BUZZER_ID = "buzzer_id"
CONF_ON_PAD = "on_pad"
CONF_ON_PADS_OFF = "on_pads_off"
CONF_ON_PADS_ON = "on_pads_on"

# ---------------------------------------------------------------------------
# Config schema
# Ref: ESPHome config_validation patterns
# Ref: cv.use_id(LightState) as used in esphome/components/light/automation.py
# ---------------------------------------------------------------------------
STRIP_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_LIGHT_ID): cv.use_id(LightState),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(TheCircleComponent),
        cv.Required(CONF_STRIPS): cv.All(
            cv.ensure_list(STRIP_SCHEMA),
            cv.Length(min=1, max=3),
        ),
        cv.Optional(CONF_NUM_PROFILES, default=10): cv.int_range(min=1, max=10),
        # At most MAX_LAYERS_DEFAULT in profile.h, the room reserved in the code
        cv.Optional(CONF_LAYERS_PER_STRIP, default=10): cv.int_range(min=1, max=10),
        # Optional local sensor references for control primitives
        cv.Optional(CONF_LUX_SENSOR_ID): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_PRESENCE_DISTANCE_ID): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_BUZZER_ID): cv.use_id(output.FloatOutput),
        # Feedback for the touch pads. Ref: docs/SPEC.md – "Release 3.5"
        cv.Optional(CONF_ON_PAD): automation.validate_automation(single=True),
        cv.Optional(CONF_ON_PADS_OFF): automation.validate_automation(single=True),
        cv.Optional(CONF_ON_PADS_ON): automation.validate_automation(single=True),
    }
).extend(cv.COMPONENT_SCHEMA)


# ---------------------------------------------------------------------------
# Code generation
# Ref: ESPHome codegen patterns – to_code is async since ESPHome 2023.x
# ---------------------------------------------------------------------------
async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    # Pass strip light IDs to C++ via set_strip()
    for i, strip_conf in enumerate(config[CONF_STRIPS]):
        light = await cg.get_variable(strip_conf[CONF_LIGHT_ID])
        cg.add(var.set_strip(i, light))

    # Pass profile/layer counts
    cg.add(var.set_num_profiles(config[CONF_NUM_PROFILES]))
    cg.add(var.set_layers_per_strip(config[CONF_LAYERS_PER_STRIP]))

    # Optional local sensor references
    if CONF_LUX_SENSOR_ID in config:
        lux = await cg.get_variable(config[CONF_LUX_SENSOR_ID])
        cg.add(var.set_lux_sensor(lux))

    if CONF_PRESENCE_DISTANCE_ID in config:
        dist = await cg.get_variable(config[CONF_PRESENCE_DISTANCE_ID])
        cg.add(var.set_presence_distance_sensor(dist))

    if CONF_BUZZER_ID in config:
        buzzer = await cg.get_variable(config[CONF_BUZZER_ID])
        cg.add(var.set_buzzer_output(buzzer))

    # Touch pads: one alone, two together (rings off, rings on)
    for key, trigger in (
        (CONF_ON_PAD, var.get_on_pad_trigger()),
        (CONF_ON_PADS_OFF, var.get_on_pads_off_trigger()),
        (CONF_ON_PADS_ON, var.get_on_pads_on_trigger()),
    ):
        if key in config:
            await automation.build_automation(trigger, [], config[key])
