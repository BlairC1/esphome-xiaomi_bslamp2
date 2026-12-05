#pragma once

#include "../common.h"
#include "../light_hal.h"
#include "color_handler_chain.h"
#include "light_transformer.h"
#include "esphome/core/component.h"
#include "esphome/components/ledc/ledc_output.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome {
namespace xiaomi {
namespace bslamp2 {

/**
 * A LightOutput class for the Xiaomi Mijia Bedside Lamp 2.
 *
 * The function of this class is to translate a required light state
 * into actual physicial GPIO output signals to drive the device's LED
 * circuitry. It forms the glue between the physical device and the
 * logical light color input.
 */
class XiaomiBslamp2LightOutput : public Component, public light::LightOutput {
 public:
  void set_parent(LightHAL *light) { light_ = light; }

  /**
   * Night light (white) tint calibration. All zero gives the factory look.
   * Works in "drive" space (1 - PWM level, larger = brighter channel):
   *   tint    -10..10  negative = greener, positive = more magenta
   *   warmth  -10..20  positive = warmer (more red, less blue)
   *   level   -10..20  positive = brighter
   */
  void set_night_light_calibration(float tint, float warmth, float level) {
    static const float BASE_DRIVE = 1.0f - 0.968f;
    const float l = std::exp(level * 0.027f);
    const float w = warmth * 0.027f;
    const float t = tint * 0.035f;
    auto level_for = [&](float drive) { return clamp(1.0f - drive, 0.920f, 0.980f); };
    night_light_calibration_ = {
        level_for(BASE_DRIVE * l * std::exp(w * 0.5f) * std::exp(t * 0.5f)),
        level_for(BASE_DRIVE * l * std::exp(w * 0.25f) * std::exp(-t)),
        level_for(BASE_DRIVE * l * std::exp(-w * 0.75f) * std::exp(t * 0.5f)),
    };
    tint_ = tint;
    warmth_ = warmth;
    level_ = level;
    color_handler_chain.set_night_light_color_temperature_calibration(night_light_calibration_);
    apply_current_state();
  }
  float get_night_light_tint() const { return tint_; }
  float get_night_light_warmth() const { return warmth_; }
  float get_night_light_level() const { return level_; }

  void dump_config() override {
    ESP_LOGCONFIG(TAG, "Bedside Lamp 2 light output:");
    ESP_LOGCONFIG(TAG, "  Night light tint/warmth/level: %.1f / %.1f / %.1f", tint_, warmth_, level_);
    ESP_LOGCONFIG(TAG, "  Night light RGB levels: %.3f / %.3f / %.3f", night_light_calibration_.red,
                  night_light_calibration_.green, night_light_calibration_.blue);
  }

  /**
   * Returns a LightTraits object, which is used to explain to the outside
   * world (e.g. Home Assistant) what features are supported by this device.
   */
  light::LightTraits get_traits() override {
    auto traits = light::LightTraits();
    traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLOR_TEMPERATURE});
    traits.set_min_mireds(MIRED_MIN);
    traits.set_max_mireds(MIRED_MAX);
    return traits;
  }

  std::unique_ptr<light::LightTransformer> create_default_transition() override {
    return make_unique<XiaomiBslamp2LightTransitionTransformer>(
      light_,
      &light_mode_callback_,
      &state_callback_,
      night_light_calibration_);
  }

  void add_on_light_mode_callback(std::function<void(std::string)> &&callback) {
    light_mode_callback_.add(std::move(callback));
  }

  void add_on_state_callback(std::function<void(light::LightColorValues)> &&callback) {
    state_callback_.add(std::move(callback));
  }

  /**
   * Applies a requested light state to the physicial GPIO outputs.
   */
  void write_state(light::LightState *state) override {
    state_ = state;
    auto values = state->current_values;

    color_handler_chain.set_light_color_values(values);
    light_mode_callback_.call(color_handler_chain.light_mode);
    state_callback_.call(values);

    // Note: one might think that it is more logical to turn on the LED
    // circuitry master switch after setting the individual channels,
    // but this is the order that was used by the original firmware. I
    // tried to stay as close as possible to the original behavior, so
    // that's why these GPIOs are turned on at this point.
    if (values.get_state() != 0)
      light_->turn_on();

    // Apply the GPIO output levels as defined by the color handler.
    light_->set_state(&color_handler_chain);

    if (values.get_state() == 0)
      light_->turn_off();
  }

  void apply_current_state() {
    if (state_ != nullptr)
      write_state(state_);
  }

  /**
   * Show an RGB colour on the LEDs right now, bypassing the light state:
   * nothing is saved, published or restored after a reboot. Meant for
   * status feedback (e.g. during OTA, when the main loop is blocked).
   * Call restore_state() to go back to the real light state.
   */
  void show_direct(float red, float green, float blue, float brightness) {
    light::LightColorValues v;
    v.set_color_mode(light::ColorMode::RGB);
    v.set_state(1.0f);
    v.set_brightness(brightness);
    v.set_red(red);
    v.set_green(green);
    v.set_blue(blue);
    ColorHandlerChain chain;
    chain.set_night_light_color_temperature_calibration(night_light_calibration_);
    chain.set_light_color_values(v);
    light_->turn_on();
    light_->set_state(&chain);
  }

  void restore_state() {
    if (state_ != nullptr) {
      write_state(state_);
    } else {
      light_->turn_off();
    }
  }

 protected:
  LightHAL *light_;
  light::LightState *state_{nullptr};
  ColorHandlerChain color_handler_chain;
  CallbackManager<void(std::string)> light_mode_callback_{};
  CallbackManager<void(light::LightColorValues)> state_callback_{};
  NightLightCalibration night_light_calibration_{DEFAULT_NIGHT_LIGHT_CALIBRATION};
  float tint_{0.0f};
  float warmth_{0.0f};
  float level_{0.0f};
};

}  // namespace bslamp2
}  // namespace xiaomi
}  // namespace esphome
