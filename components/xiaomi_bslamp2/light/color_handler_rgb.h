#pragma once

#include <algorithm>
#include <cmath>
#include "../common.h"
#include "../light_hal.h"
#include "color_handler.h"

namespace esphome {
namespace xiaomi {
namespace bslamp2 {

/**
 * RGB mode: turns a requested RGB colour + brightness into PWM duty cycles
 * for the red, green and blue LED channels.
 *
 * This replaces upstream's measured lookup table (7 rings x 24 hues x 2
 * brightness levels) with a small model fitted to that same table:
 *
 *   1. Linearise the requested colour:          c' = c ^ GAMMA
 *   2. Balance the LEDs with a 3x3 matrix:      drive = M * c'
 *      (the matrix also adds a little of the neighbouring LEDs, as the
 *      original firmware does). A channel the colour does not ask for at
 *      all stays off, so pure red, green and blue stay pure.
 *   3. Scale so the strongest channel is fully on at 100% brightness.
 *   4. At 1% brightness each channel is a fixed fraction of its 100% drive
 *      plus a small floor (the LEDs need that to light at all). Brightness
 *      in between is a straight line between the two, as in upstream.
 *   5. The LED outputs are inverted: duty = 1 - drive.
 *
 * Fit quality against upstream's table (in drive units, 0..1): about 1%
 * mean error, 4% at the 95th percentile. White and the primaries are exact.
 * Secondary colours (yellow, cyan, magenta) lack the small third-LED tint
 * the original firmware adds. One ring of the upstream table (ring 5) was
 * left out of the fit: it peaks at 56% drive where its neighbours reach
 * 100%, which looks like a measurement glitch.
 */

static const float RGB_GAMMA = 2.2994f;

// Rows: red, green, blue LED drive. Columns: linearised requested R, G, B.
static const float RGB_MATRIX[3][3] = {
    {0.3028f, 0.1760f, 0.0081f},
    {0.0538f, 1.0000f, 0.0261f},
    {0.0119f, 0.0397f, 0.3196f},
};

// Drive at 1% brightness = LOW_SCALE * drive at 100% + LOW_FLOOR.
static const float RGB_LOW_SCALE[3] = {0.0939f, 0.0920f, 0.0967f};
static const float RGB_LOW_FLOOR[3] = {0.0331f, 0.0428f, 0.0307f};

// Upstream never drove an "off" channel fully off (duty 0.9997).
static const float RGB_MIN_DRIVE = 0.0003f;

class ColorHandlerRGB : public ColorHandler {
 public:
  bool set_light_color_values(light::LightColorValues v) {
    light_mode = LIGHT_MODE_RGB;

    if (v.get_color_mode() != light::ColorMode::RGB) {
      return false;
    }

    const float requested[3] = {v.get_red(), v.get_green(), v.get_blue()};

    // Steps 1 and 2: linearise and balance.
    float linear[3];
    for (int i = 0; i < 3; i++)
      linear[i] = std::pow(std::max(requested[i], 0.0f), RGB_GAMMA);

    float high[3];
    for (int ch = 0; ch < 3; ch++) {
      high[ch] = 0.0f;
      if (requested[ch] <= 0.0f)
        continue;
      for (int i = 0; i < 3; i++)
        high[ch] += RGB_MATRIX[ch][i] * linear[i];
    }

    // Step 3: strongest channel fully on.
    const float peak = std::max({high[0], high[1], high[2]});
    for (float &h : high)
      h = peak > 0.0f ? h / peak : 0.0f;

    // Step 4: brightness, between the 1% and 100% drive levels.
    const float brightness = std::clamp(v.get_brightness(), 0.01f, 1.0f);
    float duty[3];
    for (int ch = 0; ch < 3; ch++) {
      const float low = high[ch] > 0.01f ? RGB_LOW_SCALE[ch] * high[ch] + RGB_LOW_FLOOR[ch] : high[ch];
      const float drive = std::max(std::lerp(low, high[ch], brightness - 0.01f), RGB_MIN_DRIVE);
      duty[ch] = 1.0f - drive;  // Step 5: inverted outputs.
    }

    red = duty[0];
    green = duty[1];
    blue = duty[2];
    white = 0.0f;  // The white LED is not used in RGB mode.

    return true;
  }
};

}  // namespace bslamp2
}  // namespace xiaomi
}  // namespace esphome
