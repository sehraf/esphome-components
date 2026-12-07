#pragma once

#include <cstdint>

namespace esphome::ac101 {

// Register addresses. The register list in chapter 12 of the AC101 User Manual v1.1 has wrong offsets;
// these follow the individual register descriptions and the Seeed Linux driver (ac101_regs.h).
static constexpr uint8_t AC101_CHIP_AUDIO_RS = 0x00;
static constexpr uint8_t AC101_PLL_CTRL1 = 0x01;
static constexpr uint8_t AC101_PLL_CTRL2 = 0x02;
static constexpr uint8_t AC101_SYSCLK_CTRL = 0x03;
static constexpr uint8_t AC101_MOD_CLK_ENA = 0x04;
static constexpr uint8_t AC101_MOD_RST_CTRL = 0x05;
static constexpr uint8_t AC101_I2S_SR_CTRL = 0x06;
static constexpr uint8_t AC101_I2S1LCK_CTRL = 0x10;
static constexpr uint8_t AC101_I2S1_SDOUT_CTRL = 0x11;
static constexpr uint8_t AC101_I2S1_SDIN_CTRL = 0x12;
static constexpr uint8_t AC101_I2S1_MXR_SRC = 0x13;
static constexpr uint8_t AC101_I2S1_VOL_CTRL1 = 0x14;
static constexpr uint8_t AC101_I2S1_VOL_CTRL2 = 0x15;
static constexpr uint8_t AC101_I2S1_VOL_CTRL3 = 0x16;
static constexpr uint8_t AC101_I2S1_VOL_CTRL4 = 0x17;
static constexpr uint8_t AC101_I2S1_MXR_GAIN = 0x18;
static constexpr uint8_t AC101_ADC_DIG_CTRL = 0x40;
static constexpr uint8_t AC101_ADC_VOL_CTRL = 0x41;
static constexpr uint8_t AC101_HMIC_CTRL1 = 0x44;
static constexpr uint8_t AC101_HMIC_CTRL2 = 0x45;
static constexpr uint8_t AC101_HMIC_STATUS = 0x46;
static constexpr uint8_t AC101_DAC_DIG_CTRL = 0x48;
static constexpr uint8_t AC101_DAC_VOL_CTRL = 0x49;
static constexpr uint8_t AC101_DAC_MXR_SRC = 0x4C;
static constexpr uint8_t AC101_DAC_MXR_GAIN = 0x4D;
static constexpr uint8_t AC101_ADC_APC_CTRL = 0x50;
static constexpr uint8_t AC101_ADC_SRC = 0x51;
static constexpr uint8_t AC101_ADC_SRCBST_CTRL = 0x52;
static constexpr uint8_t AC101_OMIXER_DACA_CTRL = 0x53;
static constexpr uint8_t AC101_OMIXER_SR = 0x54;
static constexpr uint8_t AC101_OMIXER_BST1_CTRL = 0x55;
static constexpr uint8_t AC101_HPOUT_CTRL = 0x56;
static constexpr uint8_t AC101_SPKOUT_CTRL = 0x58;
static constexpr uint8_t AC101_AC_DAC_DAPCTRL = 0xA0;
static constexpr uint8_t AC101_AC_DAC_DAPHHPFC = 0xA1;
static constexpr uint8_t AC101_AC_DAC_DAPLHPFC = 0xA2;
static constexpr uint8_t AC101_AC_DAC_DAPLHAVC = 0xA3;
static constexpr uint8_t AC101_AC_DAC_DAPLLAVC = 0xA4;
static constexpr uint8_t AC101_AC_DAC_DAPRHAVC = 0xA5;
static constexpr uint8_t AC101_AC_DAC_DAPRLAVC = 0xA6;
static constexpr uint8_t AC101_AC_DAC_DAPHGDEC = 0xA7;
static constexpr uint8_t AC101_AC_DAC_DAPLGDEC = 0xA8;
static constexpr uint8_t AC101_AC_DAC_DAPHGATC = 0xA9;
static constexpr uint8_t AC101_AC_DAC_DAPLGATC = 0xAA;
static constexpr uint8_t AC101_AC_DAC_DAPHETHD = 0xAB;
static constexpr uint8_t AC101_AC_DAC_DAPLETHD = 0xAC;
static constexpr uint8_t AC101_AC_DAC_DAPHGKPA = 0xAD;
static constexpr uint8_t AC101_AC_DAC_DAPLGKPA = 0xAE;
static constexpr uint8_t AC101_AC_DAC_DAPHGOPA = 0xAF;
static constexpr uint8_t AC101_AC_DAC_DAPLGOPA = 0xB0;
static constexpr uint8_t AC101_AC_DAC_DAPOPT = 0xB1;
static constexpr uint8_t AC101_DAC_DAP_ENA = 0xB5;

// CHIP_AUDIO_RS: any write resets the chip, a read returns the chip ID
static constexpr uint16_t AC101_CHIP_ID = 0x0101;

// PLL_CTRL1 (0x01)
static constexpr uint8_t AC101_PLL_M_SHIFT = 8;  // PLL_POSTDIV_M, bits 13:8 (0 means 64)
static constexpr uint16_t AC101_PLL_CLOSE_LOOP = 1 << 6;
static constexpr uint16_t AC101_PLL_LOOP_BW = 0x0F;  // INT[5:0], the value the known-good init used

// PLL_CTRL2 (0x02)
static constexpr uint16_t AC101_PLL_EN = 1 << 15;
static constexpr uint16_t AC101_PLL_LOCKED = 1 << 14;  // read-only
static constexpr uint8_t AC101_PLL_NI_SHIFT = 4;       // N_i, bits 13:4
static constexpr uint16_t AC101_PLL_NI_MAX = 1023;

// SYSCLK_CTRL (0x03)
static constexpr uint16_t AC101_PLLCLK_ENA = 1 << 15;
static constexpr uint16_t AC101_PLLCLK_SRC_MCLK1 = 0 << 12;
static constexpr uint16_t AC101_PLLCLK_SRC_BCLK1 = 2 << 12;
static constexpr uint16_t AC101_I2S1CLK_ENA = 1 << 11;
static constexpr uint16_t AC101_I2S1CLK_SRC_MCLK1 = 0 << 8;
static constexpr uint16_t AC101_I2S1CLK_SRC_PLL = 3 << 8;
static constexpr uint16_t AC101_SYSCLK_ENA = 1 << 3;

// MOD_CLK_ENA (0x04) and MOD_RST_CTRL (0x05)
static constexpr uint16_t AC101_MOD_I2S1 = 1 << 15;
static constexpr uint16_t AC101_MOD_ADC_DIGITAL = 1 << 3;
static constexpr uint16_t AC101_MOD_DAC_DIGITAL = 1 << 2;

// I2S_SR_CTRL (0x06)
static constexpr uint8_t AC101_ADDA_FS_SHIFT = 12;

// I2S1LCK_CTRL (0x10)
static constexpr uint16_t AC101_I2S1_SLAVE = 1 << 15;
static constexpr uint8_t AC101_I2S1_BCLK_DIV_SHIFT = 9;
static constexpr uint8_t AC101_I2S1_LRCK_DIV_SHIFT = 6;
static constexpr uint8_t AC101_I2S1_WORD_SIZ_SHIFT = 4;
static constexpr uint8_t AC101_I2S1_WORD_SIZ_16 = 1;
static constexpr uint8_t AC101_I2S1_WORD_SIZ_24 = 3;
static constexpr uint16_t AC101_I2S1_DATA_FMT_I2S = 0 << 2;

// I2S1_SDOUT_CTRL (0x11) / I2S1_SDIN_CTRL (0x12): timeslot 0 left and right enabled, default sources
static constexpr uint16_t AC101_I2S1_SLOT0_LR_ENA = 0xC000;
// I2S1_MXR_SRC (0x13): ADCL data to the timeslot 0 left mixer, ADCR data to the right one
static constexpr uint16_t AC101_I2S1_MXR_ADC = (1 << 13) | (1 << 9);

// ADC_DIG_CTRL (0x40)
static constexpr uint16_t AC101_ADC_ENAD = 1 << 15;

// Digital volumes (0x14..0x17, 0x41, 0x49): 0x00 mute, 0xA0 = 0 dB, 0.75 dB per step
static constexpr uint8_t AC101_DIG_VOL_0DB = 0xA0;
static constexpr float AC101_DIG_VOL_STEP_DB = 0.75f;

// DAC_DIG_CTRL (0x48)
static constexpr uint16_t AC101_DAC_ENDA = 1 << 15;

// DAC_MXR_SRC (0x4C): I2S1 timeslot 0 left to DACL, timeslot 0 right to DACR
static constexpr uint16_t AC101_DAC_MXR_I2S1_DA0 = (1 << 15) | (1 << 11);

// ADC_APC_CTRL (0x50): both ADC channels on at 0 dB, MBIAS on with chopper, HBIAS and its current sense on
static constexpr uint16_t AC101_ADC_APC_DEFAULT = 0xBBC3;

// ADC_SRC (0x51): right ADC mixer bits 13:7, left ADC mixer bits 6:0
static constexpr uint16_t AC101_ADC_SRC_R_MIC1 = 1 << 13;
static constexpr uint16_t AC101_ADC_SRC_R_MIC2 = 1 << 12;
static constexpr uint16_t AC101_ADC_SRC_R_LINEINR = 1 << 10;
static constexpr uint16_t AC101_ADC_SRC_L_MIC1 = 1 << 6;
static constexpr uint16_t AC101_ADC_SRC_L_MIC2 = 1 << 5;
static constexpr uint16_t AC101_ADC_SRC_L_LINEINL = 1 << 3;

// ADC_SRCBST_CTRL (0x52)
static constexpr uint16_t AC101_MIC1AMPEN = 1 << 15;
static constexpr uint8_t AC101_MIC1BOOST_SHIFT = 12;
static constexpr uint16_t AC101_MIC2AMPEN = 1 << 11;
static constexpr uint8_t AC101_MIC2BOOST_SHIFT = 8;
static constexpr uint16_t AC101_MIC2PEN = 1 << 7;
static constexpr uint16_t AC101_LINEIN_DIFF_PREG_0DB = 4 << 4;
static constexpr uint16_t AC101_SRCBST_RESERVED = 0x0004;  // reserved bits 2:0, kept at their default
// MICxBOOST: 0 = 0 dB, 1..7 = 30..48 dB in 3 dB steps
static constexpr float AC101_MIC_BOOST_MIN_DB = 30.0f;
static constexpr float AC101_MIC_BOOST_STEP_DB = 3.0f;
static constexpr uint8_t AC101_MIC_BOOST_MAX_CODE = 7;

// OMIXER_DACA_CTRL (0x53): DAC analog L/R on, output mixers L/R on, headphone DC offset removal on
static constexpr uint16_t AC101_OMIXER_DACA_ENABLE = 0xFF80;

// OMIXER_SR (0x54): DACL into the left output mixer, DACR into the right one
static constexpr uint16_t AC101_OMIXER_SR_DAC = (1 << 8) | (1 << 1);

// HPOUT_CTRL (0x56)
static constexpr uint16_t AC101_HP_SRC_MIXER = (1 << 15) | (1 << 14);  // PA input from the analog output mixers
static constexpr uint16_t AC101_HP_UNMUTE = (1 << 13) | (1 << 12);     // inverted logic: 0 = mute, 1 = on
static constexpr uint16_t AC101_HPPA_EN = 1 << 11;
static constexpr uint8_t AC101_HP_VOL_SHIFT = 4;
static constexpr uint16_t AC101_HP_VOL_0DB = 0x3F;  // 1..63 = -62..0 dB, 0 = mute

// SPKOUT_CTRL (0x58)
static constexpr uint16_t AC101_SPK_RESERVED = 0xE000;  // reserved bits 15:13, as written by the known-good init
static constexpr uint16_t AC101_SPK_INV_EN = (1 << 11) | (1 << 7);  // differential (negative) outputs on
static constexpr uint16_t AC101_SPK_EN = (1 << 9) | (1 << 5);       // right and left speaker on
static constexpr uint16_t AC101_SPK_VOL_0DB = 0x1F;                  // 2..31 = -43.5..0 dB, 0 and 1 = mute

static constexpr uint8_t AC101_REGS[] = {
    AC101_CHIP_AUDIO_RS,    AC101_PLL_CTRL1,       AC101_PLL_CTRL2,        AC101_SYSCLK_CTRL,
    AC101_MOD_CLK_ENA,      AC101_MOD_RST_CTRL,    AC101_I2S_SR_CTRL,      AC101_I2S1LCK_CTRL,
    AC101_I2S1_SDOUT_CTRL,  AC101_I2S1_SDIN_CTRL,  AC101_I2S1_MXR_SRC,     AC101_I2S1_VOL_CTRL1,
    AC101_I2S1_VOL_CTRL2,   AC101_I2S1_VOL_CTRL3,  AC101_I2S1_VOL_CTRL4,   AC101_I2S1_MXR_GAIN,
    AC101_ADC_DIG_CTRL,     AC101_ADC_VOL_CTRL,    AC101_HMIC_CTRL1,       AC101_HMIC_CTRL2,
    AC101_HMIC_STATUS,      AC101_DAC_DIG_CTRL,    AC101_DAC_VOL_CTRL,     AC101_DAC_MXR_SRC,
    AC101_DAC_MXR_GAIN,     AC101_ADC_APC_CTRL,    AC101_ADC_SRC,          AC101_ADC_SRCBST_CTRL,
    AC101_OMIXER_DACA_CTRL, AC101_OMIXER_SR,       AC101_OMIXER_BST1_CTRL, AC101_HPOUT_CTRL,
    AC101_SPKOUT_CTRL,      AC101_AC_DAC_DAPCTRL,  AC101_AC_DAC_DAPHHPFC,  AC101_AC_DAC_DAPLHPFC,
    AC101_AC_DAC_DAPLHAVC,  AC101_AC_DAC_DAPLLAVC, AC101_AC_DAC_DAPRHAVC,  AC101_AC_DAC_DAPRLAVC,
    AC101_AC_DAC_DAPHGDEC,  AC101_AC_DAC_DAPLGDEC, AC101_AC_DAC_DAPHGATC,  AC101_AC_DAC_DAPLGATC,
    AC101_AC_DAC_DAPHETHD,  AC101_AC_DAC_DAPLETHD, AC101_AC_DAC_DAPHGKPA,  AC101_AC_DAC_DAPLGKPA,
    AC101_AC_DAC_DAPHGOPA,  AC101_AC_DAC_DAPLGOPA, AC101_AC_DAC_DAPOPT,    AC101_DAC_DAP_ENA,
};

}  // namespace esphome::ac101
