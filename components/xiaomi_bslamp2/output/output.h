#pragma once

#include "../common.h"
#include "../front_panel_hal.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/output/float_output.h"

namespace esphome {
namespace xiaomi {
namespace bslamp2 {

/**
 * Front panel slider illumination as a standard float output: 0 = all
 * slider LEDs off, otherwise one of the 10 steps (same steps as the original
 * firmware). Sent to the panel straight away, so it also works while the
 * main loop is blocked (e.g. during an OTA update).
 */
class FrontPanelLevelOutput : public output::FloatOutput, public Component {
 public:
  void set_parent(FrontPanelHAL *front_panel) { front_panel_ = front_panel; }

 protected:
  void write_state(float level) override {
    front_panel_->set_slider_level(level);
    front_panel_->update_leds();
  }

  FrontPanelHAL *front_panel_;
};

/**
 * One front panel button LED (power or colour) as a standard binary output.
 * The panel is updated from the front panel's main loop, so several changes
 * in one script go out as a single update.
 */
class FrontPanelLEDOutput : public output::BinaryOutput, public Component {
 public:
  void set_parent(FrontPanelHAL *front_panel) { front_panel_ = front_panel; }
  void set_led(uint16_t led) { led_ = led; }

 protected:
  void write_state(bool state) override {
    if (state) {
      front_panel_->turn_on_leds(led_);
    } else {
      front_panel_->turn_off_leds(led_);
    }
  }

  FrontPanelHAL *front_panel_;
  uint16_t led_{0};
};

}  // namespace bslamp2
}  // namespace xiaomi
}  // namespace esphome
