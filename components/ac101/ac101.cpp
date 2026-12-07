/*
  AC101 audio codec driver for ESPHome.

  Originally based on AC101 - An AC101 Codec driver library for Arduino
  Copyright (C) 2019, Ivo Pullens, Emmission (https://github.com/Yveaux/AC101)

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

#include "ac101.h"
#include "ac101_const.h"

#include <cinttypes>
#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::ac101 {

ESPHOME_LOG_TAG(TAG, "ac101");

// Mark the component as failed; use only in setup
#define AC101_ERROR_FAILED(func) \
  if (!(func)) { \
    this->mark_failed(LOG_STR("Failed to initialize")); \
    return; \
  }
// Return false; use outside of setup
#define AC101_ERROR_CHECK(func) \
  if (!(func)) { \
    return false; \
  }

// SYSCLK must be 512 * 48 kHz for the 48 kHz family and 512 * 44.1 kHz for the 44.1 kHz family
static constexpr uint32_t SYSCLK_48K_FAMILY = 24576000;
static constexpr uint32_t SYSCLK_44K1_FAMILY = 22579200;
// PLL input range from the manual
static constexpr uint32_t PLL_INPUT_MIN_HZ = 128000;
static constexpr uint32_t PLL_INPUT_MAX_HZ = 24000000;
// Highest f_in / M in the manual's PLL examples (19.2 MHz / 25)
static constexpr uint32_t PLL_REFERENCE_MAX_HZ = 768000;
// How long the PLL may take to lock after the audio clocks started, before (and after) a restart. The manual gives
// no lock time; a low loop bandwidth and the 512 kHz BCLK reference at 16 kHz lock slowly.
static constexpr uint32_t PLL_LOCK_TIMEOUT_MS = 100;
static constexpr const char *PLL_LOCK_TIMEOUT_NAME = "pll_lock";

struct SampleRateCode {
  uint32_t rate;
  uint8_t code;  // ADDA_FS_I2S1, I2S_SR_CTRL bits 15:12
};
static constexpr SampleRateCode SAMPLE_RATE_CODES[] = {
    {8000, 0x0},  {11025, 0x1}, {12000, 0x2}, {16000, 0x3}, {22050, 0x4},  {24000, 0x5},
    {32000, 0x6}, {44100, 0x7}, {48000, 0x8}, {96000, 0x9}, {192000, 0xA},
};

// I2S1_BCLK_DIV: I2S1CLK / BCLK1 ratio per register code (only used in master mode)
static constexpr uint8_t BCLK_DIVIDERS[] = {1, 2, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192};

static const char *const OUTPUT_NAMES[] = {"Speaker", "Headphone", "Both"};
static const char *const MIC_INPUT_NAMES[] = {"Separate (MIC1 right, MIC2 left)", "MIC1", "MIC2", "Mixed", "Line in"};

struct PllSetting {
  uint8_t m;
  uint16_t n_i;
  uint8_t n_f;  // fractional part of N in steps of 0.2
  uint32_t f_out;
};

/// @brief Finds M, N_i and N_f for f_out = f_in * N / (M * (2K + 1)), K = 1, N = N_i + 0.2 * N_f
///
/// The exact result wins. Among equally exact ones, the smallest M that keeps f_in / M at or below
/// PLL_REFERENCE_MAX_HZ wins: every example in the manual stays there (19.2 MHz uses M = 25, although M = 5 is
/// exact as well).
/// @return true if a setting was found; best holds the one closest to f_out
static bool find_pll_setting(uint32_t f_in, uint32_t f_out, PllSetting &best) {
  bool found = false;
  bool best_reference_ok = false;
  uint64_t best_error = UINT64_MAX;
  // In units of 0.2: f_out = f_in * n5 / (15 * M), n5 = 5 * N
  for (uint32_t m = 1; m <= 63; m++) {
    const uint64_t n5 = ((uint64_t) f_out * 15 * m + f_in / 2) / f_in;
    const uint64_t n_i = n5 / 5;
    if (n_i < 1 || n_i > AC101_PLL_NI_MAX)
      continue;
    const uint64_t actual = (uint64_t) f_in * n5 / (15 * m);
    const uint64_t error = actual > f_out ? actual - f_out : f_out - actual;
    const bool reference_ok = f_in <= PLL_REFERENCE_MAX_HZ * m;
    if (error < best_error || (error == best_error && reference_ok && !best_reference_ok)) {
      best_error = error;
      best_reference_ok = reference_ok;
      best = PllSetting{static_cast<uint8_t>(m), static_cast<uint16_t>(n_i), static_cast<uint8_t>(n5 % 5),
                        static_cast<uint32_t>(actual)};
      found = true;
      if (error == 0 && reference_ok)
        break;
    }
  }
  return found;
}

bool AC101::write_reg_(uint8_t reg, uint16_t value) { return this->write_bytes_16(reg, &value, 1); }

bool AC101::read_reg_(uint8_t reg, uint16_t *value) { return this->read_byte_16(reg, value); }

bool AC101::update_reg_(uint8_t reg, uint16_t mask, uint16_t value) {
  uint16_t current;
  AC101_ERROR_CHECK(this->read_reg_(reg, &current));
  return this->write_reg_(reg, (current & ~mask) | (value & mask));
}

void AC101::setup() {
  // Any write resets all registers; read back the chip ID as sanity check
  AC101_ERROR_FAILED(this->write_reg_(AC101_CHIP_AUDIO_RS, 0x0123));
  delay(100);
  uint16_t chip_id;
  AC101_ERROR_FAILED(this->read_reg_(AC101_CHIP_AUDIO_RS, &chip_id));
  if (chip_id != AC101_CHIP_ID) {
    ESP_LOGE(TAG, "Unexpected chip ID 0x%04X (expected 0x%04X)", chip_id, AC101_CHIP_ID);
    this->mark_failed(LOG_STR("Chip ID mismatch"));
    return;
  }

  AC101_ERROR_FAILED(this->configure_clock_());
  AC101_ERROR_FAILED(this->configure_format_());
  AC101_ERROR_FAILED(this->configure_adc_());
  AC101_ERROR_FAILED(this->configure_dac_());

  this->setup_complete_ = true;

#ifdef USE_AC101_SELECT
  if (this->output_select_ != nullptr)
    this->output_select_->publish_state(static_cast<size_t>(this->output_));
  if (this->mic_input_select_ != nullptr)
    this->mic_input_select_->publish_state(static_cast<size_t>(this->mic_input_));
#endif
}

void AC101::dump_config() {
  ESP_LOGCONFIG(TAG, "AC101 Audio Codec:");
  LOG_I2C_DEVICE(this);
  if (this->is_failed()) {
    ESP_LOGE(TAG, "  Setup failed");
    return;
  }
  ESP_LOGCONFIG(TAG,
                "  Sample rate: %" PRIu32 " Hz\n"
                "  Bits per sample: %u (word size %u)\n"
                "  Clock source: %s\n"
                "  Volume range: %.2f dB to %.2f dB\n"
                "  Mic gain: %.2f dB\n"
                "  Output: %s\n"
                "  Mic input: %s",
                this->sample_rate_, this->bits_per_sample_, this->bits_per_sample_ == 16 ? 16 : 24,
                this->use_mclk_ ? "MCLK" : "BCLK", this->volume_min_db_, this->volume_max_db_, this->mic_gain_,
                OUTPUT_NAMES[this->output_], MIC_INPUT_NAMES[this->mic_input_]);
  if (this->pll_used_) {
    ESP_LOGCONFIG(TAG,
                  "  PLL: %" PRIu32 " Hz -> %" PRIu32 " Hz (M=%u, N=%u.%u)\n"
                  "  PLL locked: %s (only once the I2S clocks run)",
                  this->pll_input_hz_, this->pll_output_hz_, this->pll_m_, this->pll_n_i_, this->pll_n_f_ * 2,
                  YESNO(this->is_pll_locked()));
  } else {
    ESP_LOGCONFIG(TAG, "  PLL: bypassed, SYSCLK from MCLK");
  }
#ifdef USE_AC101_SELECT
  LOG_SELECT("  ", "Output", this->output_select_);
  LOG_SELECT("  ", "Mic Input", this->mic_input_select_);
#endif

#ifdef ESPHOME_LOG_HAS_VERBOSE
  ESP_LOGV(TAG, "  Register values:");
  for (const uint8_t reg : AC101_REGS) {
    uint16_t value;
    if (this->read_reg_(reg, &value)) {
      ESP_LOGV(TAG, "    0x%02X = 0x%04X", reg, value);
    } else {
      ESP_LOGV(TAG, "    0x%02X = read failed", reg);
    }
  }
#endif
}

bool AC101::configure_clock_() {
  uint8_t fs_code = 0xFF;
  for (const auto &entry : SAMPLE_RATE_CODES) {
    if (entry.rate == this->sample_rate_) {
      fs_code = entry.code;
      break;
    }
  }
  if (fs_code == 0xFF) {
    ESP_LOGE(TAG, "Unsupported sample rate %" PRIu32 " Hz", this->sample_rate_);
    return false;
  }

  const uint32_t sysclk = (this->sample_rate_ % 11025 == 0) ? SYSCLK_44K1_FAMILY : SYSCLK_48K_FAMILY;
  // The ESP32 always sends two slots per frame (I2S Philips format, also for mono)
  const uint32_t bclk = this->sample_rate_ * 2 * this->bits_per_sample_;
  const uint32_t mclk = this->sample_rate_ * this->mclk_multiple_;

  uint16_t sysclk_ctrl = AC101_I2S1CLK_ENA | AC101_SYSCLK_ENA;

  if (this->use_mclk_ && mclk == sysclk) {
    // MCLK already has the required frequency: feed it to I2S1CLK/SYSCLK directly, PLL off
    this->pll_used_ = false;
    sysclk_ctrl |= AC101_I2S1CLK_SRC_MCLK1;
    AC101_ERROR_CHECK(this->write_reg_(AC101_PLL_CTRL2, 0));
  } else {
    const uint32_t f_in = this->use_mclk_ ? mclk : bclk;
    if (f_in < PLL_INPUT_MIN_HZ || f_in > PLL_INPUT_MAX_HZ) {
      ESP_LOGE(TAG, "PLL input %" PRIu32 " Hz outside of 128 kHz .. 24 MHz", f_in);
      return false;
    }
    PllSetting pll{};
    if (!find_pll_setting(f_in, sysclk, pll)) {
      ESP_LOGE(TAG, "No PLL setting for %" PRIu32 " Hz -> %" PRIu32 " Hz", f_in, sysclk);
      return false;
    }
    if (pll.f_out != sysclk) {
      ESP_LOGW(TAG, "PLL output %" PRIu32 " Hz differs from %" PRIu32 " Hz", pll.f_out, sysclk);
    }

    this->pll_used_ = true;
    this->pll_input_hz_ = f_in;
    this->pll_output_hz_ = pll.f_out;
    this->pll_m_ = pll.m;
    this->pll_n_i_ = pll.n_i;
    this->pll_n_f_ = pll.n_f;

    AC101_ERROR_CHECK(this->write_reg_(AC101_PLL_CTRL1, (static_cast<uint16_t>(pll.m) << AC101_PLL_M_SHIFT) |
                                                            AC101_PLL_CLOSE_LOOP | AC101_PLL_LOOP_BW));
    AC101_ERROR_CHECK(this->write_reg_(
        AC101_PLL_CTRL2, AC101_PLL_EN | (static_cast<uint16_t>(pll.n_i) << AC101_PLL_NI_SHIFT) | pll.n_f));
    sysclk_ctrl |= AC101_PLLCLK_ENA | AC101_I2S1CLK_SRC_PLL |
                   (this->use_mclk_ ? AC101_PLLCLK_SRC_MCLK1 : AC101_PLLCLK_SRC_BCLK1);
  }

  AC101_ERROR_CHECK(this->write_reg_(AC101_SYSCLK_CTRL, sysclk_ctrl));
  const uint16_t modules = AC101_MOD_I2S1 | AC101_MOD_ADC_DIGITAL | AC101_MOD_DAC_DIGITAL;
  AC101_ERROR_CHECK(this->write_reg_(AC101_MOD_CLK_ENA, modules));
  AC101_ERROR_CHECK(this->write_reg_(AC101_MOD_RST_CTRL, modules));
  return this->write_reg_(AC101_I2S_SR_CTRL, static_cast<uint16_t>(fs_code) << AC101_ADDA_FS_SHIFT);
}

bool AC101::configure_format_() {
  // BCLK per LRCK period: two slots of bits_per_sample each. Only 16 and 32 bit slots map onto LRCK_DIV.
  const uint16_t lrck_div = this->bits_per_sample_ == 32 ? 2 /* 64 */ : 1 /* 32 */;
  // The AC101 has no 32 bit word size; in a 32 bit slot it uses the upper 24 bits (MSB first)
  const uint16_t word_size = this->bits_per_sample_ == 32 ? AC101_I2S1_WORD_SIZ_24 : AC101_I2S1_WORD_SIZ_16;

  // The BCLK divider only matters in master mode; set the matching ratio anyway
  const uint32_t sysclk = (this->sample_rate_ % 11025 == 0) ? SYSCLK_44K1_FAMILY : SYSCLK_48K_FAMILY;
  const uint32_t ratio = sysclk / (this->sample_rate_ * 2 * this->bits_per_sample_);
  uint16_t bclk_div = 0;
  for (uint16_t code = 0; code < sizeof(BCLK_DIVIDERS); code++) {
    if (BCLK_DIVIDERS[code] == ratio) {
      bclk_div = code;
      break;
    }
  }

  const uint16_t i2s1lck = AC101_I2S1_SLAVE | (bclk_div << AC101_I2S1_BCLK_DIV_SHIFT) |
                           (lrck_div << AC101_I2S1_LRCK_DIV_SHIFT) | (word_size << AC101_I2S1_WORD_SIZ_SHIFT) |
                           AC101_I2S1_DATA_FMT_I2S;
  AC101_ERROR_CHECK(this->write_reg_(AC101_I2S1LCK_CTRL, i2s1lck));

  // Timeslot 0 left/right on SDOUT (ADC) and SDIN (DAC), ADC data into the timeslot 0 mixers
  AC101_ERROR_CHECK(this->write_reg_(AC101_I2S1_SDOUT_CTRL, AC101_I2S1_SLOT0_LR_ENA));
  AC101_ERROR_CHECK(this->write_reg_(AC101_I2S1_SDIN_CTRL, AC101_I2S1_SLOT0_LR_ENA));
  return this->write_reg_(AC101_I2S1_MXR_SRC, AC101_I2S1_MXR_ADC);
}

bool AC101::configure_adc_() {
  AC101_ERROR_CHECK(this->write_mic_gain_());
  AC101_ERROR_CHECK(this->write_mic_input_());
  AC101_ERROR_CHECK(this->write_reg_(AC101_ADC_DIG_CTRL, AC101_ADC_ENAD));
  return this->write_reg_(AC101_ADC_APC_CTRL, AC101_ADC_APC_DEFAULT);
}

bool AC101::configure_dac_() {
  AC101_ERROR_CHECK(this->write_volume_());
  AC101_ERROR_CHECK(this->write_reg_(AC101_DAC_MXR_SRC, AC101_DAC_MXR_I2S1_DA0));
  AC101_ERROR_CHECK(this->write_reg_(AC101_DAC_DIG_CTRL, AC101_DAC_ENDA));
  AC101_ERROR_CHECK(this->write_reg_(AC101_OMIXER_SR, AC101_OMIXER_SR_DAC));
  // Headphone DC offset removal must be on before the headphone PA is enabled
  AC101_ERROR_CHECK(this->write_reg_(AC101_OMIXER_DACA_CTRL, AC101_OMIXER_DACA_ENABLE));
  delay(100);
  return this->write_output_();
}

bool AC101::set_volume(float volume) {
  this->volume_ = clamp(volume, 0.0f, 1.0f);
  if (this->is_failed())
    return false;
  if (!this->setup_complete_)
    return true;  // applied by setup()
  return this->write_volume_();
}

bool AC101::set_mute_state_(bool mute_state) {
  this->is_muted_ = mute_state;
  if (this->is_failed())
    return false;
  if (!this->setup_complete_)
    return true;
  return this->write_volume_();
}

bool AC101::write_volume_() {
  // Mute through the digital DAC volume (0x00): it covers headphone and speaker alike
  uint8_t code = 0;
  if (!this->is_muted_ && this->volume_ > 0.0f) {
    const float db = this->volume_min_db_ + (this->volume_max_db_ - this->volume_min_db_) * this->volume_;
    const long value = AC101_DIG_VOL_0DB + lroundf(db / AC101_DIG_VOL_STEP_DB);
    code = static_cast<uint8_t>(clamp<long>(value, 1, 255));
  }
  ESP_LOGV(TAG, "DAC volume code 0x%02X (volume %.3f, muted %s)", code, this->volume_, YESNO(this->is_muted_));
  return this->write_reg_(AC101_DAC_VOL_CTRL, (static_cast<uint16_t>(code) << 8) | code);
}

bool AC101::set_mic_gain(float mic_gain) {
  this->mic_gain_ = clamp(mic_gain, 0.0f, 60.0f);
  if (this->is_failed())
    return false;
  if (!this->setup_complete_)
    return true;
  return this->write_mic_gain_();
}

bool AC101::write_mic_gain_() {
  // Analog boost first (0 dB, or 30..48 dB in 3 dB steps), the remainder through the digital ADC volume
  uint8_t boost_code = 0;
  float boost_db = 0.0f;
  if (this->mic_gain_ >= AC101_MIC_BOOST_MIN_DB) {
    const int steps = static_cast<int>((this->mic_gain_ - AC101_MIC_BOOST_MIN_DB) / AC101_MIC_BOOST_STEP_DB);
    boost_code = static_cast<uint8_t>(std::min<int>(AC101_MIC_BOOST_MAX_CODE, 1 + steps));
    boost_db = AC101_MIC_BOOST_MIN_DB + AC101_MIC_BOOST_STEP_DB * (boost_code - 1);
  }
  const float digital_db = this->mic_gain_ - boost_db;
  const long value = AC101_DIG_VOL_0DB + lroundf(digital_db / AC101_DIG_VOL_STEP_DB);
  const uint8_t digital_code = static_cast<uint8_t>(clamp<long>(value, 1, 255));

  ESP_LOGV(TAG, "Mic gain %.2f dB: boost %.0f dB (code %u), digital %.2f dB (code 0x%02X)", this->mic_gain_,
           boost_db, boost_code, digital_db, digital_code);

  const uint16_t srcbst = AC101_MIC1AMPEN | (static_cast<uint16_t>(boost_code) << AC101_MIC1BOOST_SHIFT) |
                          AC101_MIC2AMPEN | (static_cast<uint16_t>(boost_code) << AC101_MIC2BOOST_SHIFT) |
                          AC101_MIC2PEN | AC101_LINEIN_DIFF_PREG_0DB | AC101_SRCBST_RESERVED;
  AC101_ERROR_CHECK(this->write_reg_(AC101_ADC_SRCBST_CTRL, srcbst));
  return this->write_reg_(AC101_ADC_VOL_CTRL, (static_cast<uint16_t>(digital_code) << 8) | digital_code);
}

bool AC101::set_output(AC101Output output) {
  if (output > AC101_OUTPUT_BOTH) {
    ESP_LOGE(TAG, "Unknown output %u", output);
    return false;
  }
  this->output_ = output;
  if (this->is_failed())
    return false;
  if (!this->setup_complete_)
    return true;
  return this->write_output_();
}

bool AC101::write_output_() {
  const bool headphone = this->output_ != AC101_OUTPUT_SPEAKER;
  const bool speaker = this->output_ != AC101_OUTPUT_HEADPHONE;

  // The headphone PA stays powered (avoids pops); an unused headphone output is muted instead
  uint16_t hpout = AC101_HP_SRC_MIXER | AC101_HPPA_EN | (AC101_HP_VOL_0DB << AC101_HP_VOL_SHIFT);
  if (headphone)
    hpout |= AC101_HP_UNMUTE;
  uint16_t spkout = AC101_SPK_RESERVED | AC101_SPK_INV_EN | AC101_SPK_VOL_0DB;
  if (speaker)
    spkout |= AC101_SPK_EN;

  AC101_ERROR_CHECK(this->write_reg_(AC101_HPOUT_CTRL, hpout));
  return this->write_reg_(AC101_SPKOUT_CTRL, spkout);
}

bool AC101::set_mic_input(AC101MicInput mic_input) {
  if (mic_input > AC101_MIC_INPUT_LINE) {
    ESP_LOGE(TAG, "Unknown mic input %u", mic_input);
    return false;
  }
  this->mic_input_ = mic_input;
  if (this->is_failed())
    return false;
  if (!this->setup_complete_)
    return true;
  return this->write_mic_input_();
}

bool AC101::write_mic_input_() {
  uint16_t adc_src = 0;
  switch (this->mic_input_) {
    case AC101_MIC_INPUT_SEPARATE:
      adc_src = AC101_ADC_SRC_R_MIC1 | AC101_ADC_SRC_L_MIC2;
      break;
    case AC101_MIC_INPUT_MIC1:
      adc_src = AC101_ADC_SRC_R_MIC1 | AC101_ADC_SRC_L_MIC1;
      break;
    case AC101_MIC_INPUT_MIC2:
      adc_src = AC101_ADC_SRC_R_MIC2 | AC101_ADC_SRC_L_MIC2;
      break;
    case AC101_MIC_INPUT_MIXED:
      adc_src = AC101_ADC_SRC_R_MIC1 | AC101_ADC_SRC_R_MIC2 | AC101_ADC_SRC_L_MIC1 | AC101_ADC_SRC_L_MIC2;
      break;
    case AC101_MIC_INPUT_LINE:
      adc_src = AC101_ADC_SRC_R_LINEINR | AC101_ADC_SRC_L_LINEINL;
      break;
  }
  return this->write_reg_(AC101_ADC_SRC, adc_src);
}

bool AC101::is_pll_locked() {
  if (!this->pll_used_)
    return false;
  uint16_t pll_ctrl2;
  if (!this->read_reg_(AC101_PLL_CTRL2, &pll_ctrl2))
    return false;
  return (pll_ctrl2 & AC101_PLL_LOCKED) != 0;
}

bool AC101::restart_pll_() {
  AC101_ERROR_CHECK(this->update_reg_(AC101_PLL_CTRL2, AC101_PLL_EN, 0));
  delay(1);
  AC101_ERROR_CHECK(this->update_reg_(AC101_PLL_CTRL2, AC101_PLL_EN, AC101_PLL_EN));
  return true;
}

void AC101::on_audio_started() {
  // With BCLK as PLL source there is no reference clock before the I2S clocks start. The PLL locks on its own once
  // they run; only restart it if it still has not locked after a generous delay, without blocking the main loop.
  if (!this->setup_complete_ || !this->pll_used_ || this->is_pll_locked())
    return;
  this->set_timeout(PLL_LOCK_TIMEOUT_NAME, PLL_LOCK_TIMEOUT_MS, [this]() {
    if (this->is_pll_locked())
      return;
    ESP_LOGD(TAG, "PLL not locked after the audio clocks started, restarting it");
    if (!this->restart_pll_())
      return;
    this->set_timeout(PLL_LOCK_TIMEOUT_NAME, PLL_LOCK_TIMEOUT_MS, [this]() {
      if (this->is_pll_locked()) {
        ESP_LOGD(TAG, "PLL locked after restart");
      } else {
        ESP_LOGW(TAG, "PLL did not lock; is %s running at %" PRIu32 " Hz?", this->use_mclk_ ? "MCLK" : "BCLK",
                 this->pll_input_hz_);
      }
    });
  });
}

}  // namespace esphome::ac101
