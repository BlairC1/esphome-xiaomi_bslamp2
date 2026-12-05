import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome.components import light
from esphome.const import CONF_ID, CONF_OUTPUT_ID, CONF_TRIGGER_ID, CONF_RED, CONF_GREEN, CONF_BLUE, CONF_BRIGHTNESS
from .. import bslamp2_ns, CODEOWNERS, CONF_LIGHT_HAL_ID, LightHAL

__all__ = ["CODEOWNERS"]

DEPENDENCIES = ["xiaomi_bslamp2"]

CONF_ON_BRIGHTNESS = "on_brightness"
CONF_NIGHT_LIGHT = "night_light"
CONF_TINT = "tint"
CONF_WARMTH = "warmth"
CONF_LEVEL = "level"

XiaomiBslamp2LightOutput = bslamp2_ns.class_("XiaomiBslamp2LightOutput", light.LightOutput, cg.Component)
BrightnessTrigger = bslamp2_ns.class_("BrightnessTrigger", automation.Trigger.template(cg.float_))
NightLightCalibrateAction = bslamp2_ns.class_("NightLightCalibrateAction", automation.Action)
ShowDirectAction = bslamp2_ns.class_("ShowDirectAction", automation.Action)
RestoreStateAction = bslamp2_ns.class_("RestoreStateAction", automation.Action)

# Night light tint calibration. 0 = factory look. Same scale as the upstream
# night_light_calibration package (tint -10..10, warmth/level -10..20).
NIGHT_LIGHT_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_TINT, default=0.0): cv.float_range(min=-10.0, max=10.0),
        cv.Optional(CONF_WARMTH, default=0.0): cv.float_range(min=-10.0, max=20.0),
        cv.Optional(CONF_LEVEL, default=0.0): cv.float_range(min=-10.0, max=20.0),
    }
)

CONFIG_SCHEMA = light.light_schema(
    XiaomiBslamp2LightOutput, light.LightType.RGB, default_restore_mode="RESTORE_DEFAULT_OFF"
).extend(
    {
        cv.GenerateID(CONF_LIGHT_HAL_ID): cv.use_id(LightHAL),
        cv.Optional(CONF_NIGHT_LIGHT, default={}): NIGHT_LIGHT_SCHEMA,
        cv.Optional(CONF_ON_BRIGHTNESS): automation.validate_automation(
            {cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(BrightnessTrigger)}
        ),
    }
)


async def to_code(config):
    output_var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await cg.register_component(output_var, config)
    await light.register_light(output_var, config)
    cg.add(output_var.set_parent(await cg.get_variable(config[CONF_LIGHT_HAL_ID])))

    nl = config[CONF_NIGHT_LIGHT]
    cg.add(output_var.set_night_light_calibration(nl[CONF_TINT], nl[CONF_WARMTH], nl[CONF_LEVEL]))

    for conf in config.get(CONF_ON_BRIGHTNESS, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], output_var)
        await automation.build_automation(trigger, [(float, "x")], conf)


# xiaomi_bslamp2.night_light.calibrate:
#   id: my_light
#   tint: !lambda return id(tint_number).state;
@automation.register_action(
    "xiaomi_bslamp2.night_light.calibrate",
    NightLightCalibrateAction,
    cv.Schema(
        {
            cv.Required(CONF_ID): cv.use_id(light.LightState),
            cv.Optional(CONF_TINT): cv.templatable(cv.float_range(min=-10.0, max=10.0)),
            cv.Optional(CONF_WARMTH): cv.templatable(cv.float_range(min=-10.0, max=20.0)),
            cv.Optional(CONF_LEVEL): cv.templatable(cv.float_range(min=-10.0, max=20.0)),
        }
    ),
    synchronous=True,
)
async def night_light_calibrate_to_code(config, action_id, template_arg, args):
    light_var = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, light_var)
    for key, setter in ((CONF_TINT, "set_tint"), (CONF_WARMTH, "set_warmth"), (CONF_LEVEL, "set_level")):
        if key in config:
            tmpl = await cg.templatable(config[key], args, float)
            cg.add(getattr(var, setter)(tmpl))
    return var


# Direct colour for status feedback (OTA etc.): not saved, not published.
# xiaomi_bslamp2.light.show_direct: {id: my_light, blue: 100%, brightness: 2%}
# xiaomi_bslamp2.light.restore: my_light
@automation.register_action(
    "xiaomi_bslamp2.light.show_direct",
    ShowDirectAction,
    cv.Schema(
        {
            cv.Required(CONF_ID): cv.use_id(light.LightState),
            cv.Optional(CONF_RED): cv.templatable(cv.percentage),
            cv.Optional(CONF_GREEN): cv.templatable(cv.percentage),
            cv.Optional(CONF_BLUE): cv.templatable(cv.percentage),
            cv.Optional(CONF_BRIGHTNESS): cv.templatable(cv.percentage),
        }
    ),
    synchronous=True,
)
async def show_direct_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg, await cg.get_variable(config[CONF_ID]))
    for key in (CONF_RED, CONF_GREEN, CONF_BLUE, CONF_BRIGHTNESS):
        if key in config:
            tmpl = await cg.templatable(config[key], args, float)
            cg.add(getattr(var, f"set_{key}")(tmpl))
    return var


@automation.register_action(
    "xiaomi_bslamp2.light.restore",
    RestoreStateAction,
    automation.maybe_simple_id({cv.Required(CONF_ID): cv.use_id(light.LightState)}),
    synchronous=True,
)
async def restore_state_to_code(config, action_id, template_arg, args):
    return cg.new_Pvariable(action_id, template_arg, await cg.get_variable(config[CONF_ID]))
