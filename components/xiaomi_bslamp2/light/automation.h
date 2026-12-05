#pragma once

#include "esphome/core/automation.h"
#include "esphome/components/light/light_state.h"
#include "light_output.h"
#include <cmath>

namespace esphome {
namespace xiaomi {
namespace bslamp2 {

/**
 * Fires with the target brightness (0 when off, rounded to 1%) whenever it
 * changes. Uses the target rather than the mid-transition value, so the
 * front panel level can jump straight to where the slider was touched.
 */
class BrightnessTrigger : public Trigger<float> {
 public:
  explicit BrightnessTrigger(XiaomiBslamp2LightOutput *parent) {
    parent->add_on_state_callback([this](light::LightColorValues values) {
      auto new_brightness = values.get_state() == 0 ? 0.0f : values.get_brightness();
      new_brightness = roundf(new_brightness * 100.0f) / 100.0f;
      if (last_brightness_ != new_brightness) {
        last_brightness_ = new_brightness;
        this->trigger(new_brightness);
      }
    });
  }

 protected:
  float last_brightness_ = -1.0f;
};

/**
 * xiaomi_bslamp2.night_light.calibrate: change the night light tint at
 * runtime. Values that are not given keep their current setting.
 */
template<typename... Ts> class NightLightCalibrateAction : public Action<Ts...> {
 public:
  explicit NightLightCalibrateAction(light::LightState *state) : state_(state) {}

  TEMPLATABLE_VALUE(float, tint)
  TEMPLATABLE_VALUE(float, warmth)
  TEMPLATABLE_VALUE(float, level)

  void play(const Ts &...x) override {
    auto *out = static_cast<XiaomiBslamp2LightOutput *>(this->state_->get_output());
    out->set_night_light_calibration(this->tint_.has_value() ? this->tint_.value(x...) : out->get_night_light_tint(),
                                     this->warmth_.has_value() ? this->warmth_.value(x...) : out->get_night_light_warmth(),
                                     this->level_.has_value() ? this->level_.value(x...) : out->get_night_light_level());
  }

 protected:
  light::LightState *state_;
};

template<typename... Ts> class ShowDirectAction : public Action<Ts...> {
 public:
  explicit ShowDirectAction(light::LightState *state) : state_(state) {}

  TEMPLATABLE_VALUE(float, red)
  TEMPLATABLE_VALUE(float, green)
  TEMPLATABLE_VALUE(float, blue)
  TEMPLATABLE_VALUE(float, brightness)

  void play(const Ts &...x) override {
    static_cast<XiaomiBslamp2LightOutput *>(this->state_->get_output())
        ->show_direct(this->red_.value_or(x..., 0.0f), this->green_.value_or(x..., 0.0f),
                      this->blue_.value_or(x..., 0.0f), this->brightness_.value_or(x..., 1.0f));
  }

 protected:
  light::LightState *state_;
};

template<typename... Ts> class RestoreStateAction : public Action<Ts...> {
 public:
  explicit RestoreStateAction(light::LightState *state) : state_(state) {}
  void play(const Ts &...x) override {
    static_cast<XiaomiBslamp2LightOutput *>(this->state_->get_output())->restore_state();
  }

 protected:
  light::LightState *state_;
};

}  // namespace bslamp2
}  // namespace xiaomi
}  // namespace esphome
