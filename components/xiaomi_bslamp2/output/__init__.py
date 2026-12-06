import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import output
from esphome.const import CONF_ID
from .. import bslamp2_ns, CODEOWNERS, CONF_FRONT_PANEL_HAL_ID, FrontPanelHAL, FrontPanelLEDs

__all__ = ["CODEOWNERS"]

DEPENDENCIES = ["xiaomi_bslamp2"]

CONF_LED = "led"

FrontPanelLevelOutput = bslamp2_ns.class_("FrontPanelLevelOutput", output.FloatOutput, cg.Component)
FrontPanelLEDOutput = bslamp2_ns.class_("FrontPanelLEDOutput", output.BinaryOutput, cg.Component)

# Front panel outputs, controlled with the standard output.* actions:
#   led: LEVEL  float output, slider illumination (default)
#   led: POWER  binary output, power button LED
#   led: COLOR  binary output, colour button LED
CONFIG_SCHEMA = cv.typed_schema(
    {
        "LEVEL": output.FLOAT_OUTPUT_SCHEMA.extend(
            {
                cv.GenerateID(): cv.declare_id(FrontPanelLevelOutput),
                cv.GenerateID(CONF_FRONT_PANEL_HAL_ID): cv.use_id(FrontPanelHAL),
            }
        ).extend(cv.COMPONENT_SCHEMA),
        "POWER": output.BINARY_OUTPUT_SCHEMA.extend(
            {
                cv.GenerateID(): cv.declare_id(FrontPanelLEDOutput),
                cv.GenerateID(CONF_FRONT_PANEL_HAL_ID): cv.use_id(FrontPanelHAL),
            }
        ).extend(cv.COMPONENT_SCHEMA),
        "COLOR": output.BINARY_OUTPUT_SCHEMA.extend(
            {
                cv.GenerateID(): cv.declare_id(FrontPanelLEDOutput),
                cv.GenerateID(CONF_FRONT_PANEL_HAL_ID): cv.use_id(FrontPanelHAL),
            }
        ).extend(cv.COMPONENT_SCHEMA),
    },
    key=CONF_LED,
    default_type="LEVEL",
    upper=True,
)

LED_BITS = {"POWER": FrontPanelLEDs.LED_POWER, "COLOR": FrontPanelLEDs.LED_COLOR}


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await output.register_output(var, config)
    cg.add(var.set_parent(await cg.get_variable(config[CONF_FRONT_PANEL_HAL_ID])))
    if config[CONF_LED] in LED_BITS:
        cg.add(var.set_led(LED_BITS[config[CONF_LED]]))
