/*
  AC101 audio codec driver for ESPHome.

  Originally based on AC101 - An AC101 Codec driver library for Arduino
  Copyright (C) 2019, Ivo Pullens, Emmission (https://github.com/Yveaux/AC101),
  inspired by https://github.com/donny681/esp-adf/tree/master/components/audio_hal/driver/AC101

  Register bit fields and clock source selection follow the AC101 User Manual v1.1 (X-Powers) and the
  Seeed Linux driver (https://github.com/respeaker/seeed-voicecard, ac101.c / ac101_regs.h).

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "esphome/components/audio_adc/audio_adc.h"
#include "esphome/components/audio_dac/audio_dac.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#ifdef USE_AC101_SELECT
#include "esphome/components/select/select.h"
#endif

namespace esphome::ac101 {

/// Analog outputs that carry the DAC signal. The order matches the select options.
enum AC101Output : uint8_t {
  AC101_OUTPUT_SPEAKER = 0,
  AC101_OUTPUT_HEADPHONE,
  AC101_OUTPUT_BOTH,
};

/// Routing of the analog inputs into the left and right ADC. The order matches the select options.
enum AC101MicInput : uint8_t {
  AC101_MIC_INPUT_SEPARATE = 0,  // MIC1 -> right ADC, MIC2 -> left ADC
  AC101_MIC_INPUT_MIC1,          // MIC1 -> both ADCs
  AC101_MIC_INPUT_MIC2,          // MIC2 -> both ADCs
  AC101_MIC_INPUT_MIXED,         // MIC1 + MIC2 -> both ADCs
  AC101_MIC_INPUT_LINE,          // LINEINL -> left ADC, LINEINR -> right ADC
};

class AC101 final : public audio_dac::AudioDac,
                    public audio_adc::AudioAdc,
                    public Component,
                    public i2c::I2CDevice {
#ifdef USE_AC101_SELECT
  SUB_SELECT(output)
  SUB_SELECT(mic_input)
#endif

 public:
  /////////////////////////
  // Component overrides //
  /////////////////////////

  void setup() override;
  void dump_config() override;

  ////////////////////////
  // AudioDac overrides //
  ////////////////////////

  /// @brief Sets the digital DAC volume, mapped linearly in dB onto [volume_min_db, volume_max_db]
  /// @param volume 0.0 (silent) to 1.0
  /// @return True if successful (or stored for setup) and false otherwise
  bool set_volume(float volume) override;
  float volume() override { return this->volume_; }

  bool set_mute_off() override { return this->set_mute_state_(false); }
  bool set_mute_on() override { return this->set_mute_state_(true); }
  bool is_muted() override { return this->is_muted_; }

  /// @brief Called by the speaker once the I2S clocks run; makes sure the PLL locked onto BCLK/MCLK
  void on_audio_started() override;

  ////////////////////////
  // AudioAdc overrides //
  ////////////////////////

  /// @brief Sets the microphone gain: analog boost (0 or 30..48 dB) plus digital ADC volume for the rest
  /// @param mic_gain gain in dB, 0 to 60
  /// @return True if successful (or stored for setup) and false otherwise
  bool set_mic_gain(float mic_gain) override;
  float mic_gain() override { return this->mic_gain_; }

  ///////////////////////////
  // Routing and diagnosis //
  ///////////////////////////

  bool set_output(AC101Output output);
  AC101Output get_output() const { return this->output_; }
  bool set_mic_input(AC101MicInput mic_input);
  AC101MicInput get_mic_input() const { return this->mic_input_; }

  /// @brief Reads the PLL lock bit; false while no input clock runs or the PLL is not used
  bool is_pll_locked();

  /////////////////////////////////
  // AC101 configuration setters //
  /////////////////////////////////

  void set_sample_rate(uint32_t sample_rate) { this->sample_rate_ = sample_rate; }
  void set_bits_per_sample(uint8_t bits_per_sample) { this->bits_per_sample_ = bits_per_sample; }
  void set_use_mclk(bool use_mclk) { this->use_mclk_ = use_mclk; }
  void set_mclk_multiple(uint16_t mclk_multiple) { this->mclk_multiple_ = mclk_multiple; }
  void set_volume_range_db(float min_db, float max_db) {
    this->volume_min_db_ = min_db;
    this->volume_max_db_ = max_db;
  }

 protected:
  bool configure_clock_();
  bool configure_format_();
  bool configure_adc_();
  bool configure_dac_();

  bool set_mute_state_(bool mute_state);
  bool write_volume_();
  bool write_mic_gain_();
  bool write_output_();
  bool write_mic_input_();

  /// Restarts the PLL and waits up to timeout_ms for it to lock
  bool restart_pll_(uint32_t timeout_ms);
  bool wait_for_pll_lock_(uint32_t timeout_ms);

  bool write_reg_(uint8_t reg, uint16_t value);
  bool read_reg_(uint8_t reg, uint16_t *value);
  bool update_reg_(uint8_t reg, uint16_t mask, uint16_t value);

  // Configuration
  uint32_t sample_rate_{16000};
  uint8_t bits_per_sample_{16};  // I2S slot width, as configured in i2s_audio
  bool use_mclk_{false};         // false: the PLL runs from BCLK1, true: from MCLK1 (or MCLK1 is SYSCLK directly)
  uint16_t mclk_multiple_{256};
  float volume_min_db_{-60.0f};
  float volume_max_db_{0.0f};

  // State, kept so that values set before setup() are applied by it
  float volume_{1.0f};
  float mic_gain_{39.0f};
  AC101Output output_{AC101_OUTPUT_BOTH};
  AC101MicInput mic_input_{AC101_MIC_INPUT_SEPARATE};
  bool setup_complete_{false};

  // Clock tree as configured by configure_clock_(), for dump_config()
  bool pll_used_{false};
  uint32_t pll_input_hz_{0};
  uint32_t pll_output_hz_{0};
  uint8_t pll_m_{0};
  uint16_t pll_n_i_{0};
  uint8_t pll_n_f_{0};
};

}  // namespace esphome::ac101
