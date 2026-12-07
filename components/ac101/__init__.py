"""AC101 audio codec (X-Powers), e.g. on the Ai-Thinker ESP32-A1S AudioKit (I2C address 0x1A).

Use it as an audio DAC platform:

    audio_dac:
      - platform: ac101
        id: codec

The same object is also an audio ADC (`audio_adc.set_mic_gain`). The old top-level `ac101:` key
still works but is deprecated.
"""

import logging

import esphome.codegen as cg
from esphome.components import i2c
from esphome.components.audio_adc import AudioAdc
from esphome.components.audio_dac import AudioDac
import esphome.config_validation as cv
from esphome.const import (
    CONF_AUDIO_DAC,
    CONF_BITS_PER_SAMPLE,
    CONF_ID,
    CONF_MIC_GAIN,
    CONF_OUTPUT,
    CONF_PLATFORM,
    CONF_SAMPLE_RATE,
)
import esphome.final_validate as fv
from esphome.types import ConfigType

_LOGGER = logging.getLogger(__name__)

CODEOWNERS = ["@sehraf"]
DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["audio_dac", "audio_adc"]

CONF_AC101_ID = "ac101_id"
CONF_FULL_DUPLEX = "full_duplex"
CONF_I2S_AUDIO_ID = "i2s_audio_id"
CONF_I2S_MCLK_PIN = "i2s_mclk_pin"
CONF_I2S_MODE = "i2s_mode"
CONF_MCLK_MULTIPLE = "mclk_multiple"
CONF_MIC_INPUT = "mic_input"
CONF_USE_MCLK = "use_mclk"
CONF_VOLUME_MAX_DB = "volume_max_db"
CONF_VOLUME_MIN_DB = "volume_min_db"

ac101_ns = cg.esphome_ns.namespace("ac101")
AC101 = ac101_ns.class_("AC101", AudioDac, AudioAdc, cg.Component, i2c.I2CDevice)

AC101Output = ac101_ns.enum("AC101Output")
OUTPUT_OPTIONS = {
    "speaker": AC101Output.AC101_OUTPUT_SPEAKER,
    "headphone": AC101Output.AC101_OUTPUT_HEADPHONE,
    "both": AC101Output.AC101_OUTPUT_BOTH,
}

AC101MicInput = ac101_ns.enum("AC101MicInput")
MIC_INPUT_OPTIONS = {
    "separate": AC101MicInput.AC101_MIC_INPUT_SEPARATE,
    "mic1": AC101MicInput.AC101_MIC_INPUT_MIC1,
    "mic2": AC101MicInput.AC101_MIC_INPUT_MIC2,
    "mixed": AC101MicInput.AC101_MIC_INPUT_MIXED,
    "line": AC101MicInput.AC101_MIC_INPUT_LINE,
}

# ADDA_FS_I2S1 (register 0x06) knows these rates only
SAMPLE_RATES = [
    8000,
    11025,
    12000,
    16000,
    22050,
    24000,
    32000,
    44100,
    48000,
    96000,
    192000,
]
# LRCK_DIV only offers 16/32/64/128/256 BCLK per frame, so a frame of two 24 bit slots (48) is impossible
BITS_PER_SAMPLE = [16, 32]
MCLK_MULTIPLES = [128, 256, 384, 512]

# Digital volume range of DAC_VOL_CTRL / ADC_VOL_CTRL
DIGITAL_VOLUME_MIN_DB = -119.25
DIGITAL_VOLUME_MAX_DB = 71.25

_validate_bits = cv.float_with_unit("bits", "bit")


def _validate_bits_per_sample(value):
    value = cv.int_(_validate_bits(value))
    if value not in BITS_PER_SAMPLE:
        raise cv.Invalid(
            "The AC101 supports 16bit or 32bit I2S slots (a 32 bit slot carries 24 bit audio); "
            f"got {value}bit"
        )
    return value


_validate_volume_db = cv.All(
    cv.decibel,
    cv.float_range(min=DIGITAL_VOLUME_MIN_DB, max=DIGITAL_VOLUME_MAX_DB),
)


def _validate_config(config: ConfigType) -> ConfigType:
    if config[CONF_VOLUME_MIN_DB] >= config[CONF_VOLUME_MAX_DB]:
        raise cv.Invalid(
            f"{CONF_VOLUME_MIN_DB} must be lower than {CONF_VOLUME_MAX_DB}",
            path=[CONF_VOLUME_MIN_DB],
        )
    sample_rate = config[CONF_SAMPLE_RATE]
    # SYSCLK must be 512 * 48 kHz or 512 * 44.1 kHz; the PLL takes 128 kHz to 24 MHz
    sysclk = 22579200 if sample_rate % 11025 == 0 else 24576000
    pll_input = sample_rate * 2 * config[CONF_BITS_PER_SAMPLE]
    if config[CONF_USE_MCLK]:
        pll_input = sample_rate * config[CONF_MCLK_MULTIPLE]
        if pll_input == sysclk:
            return config  # MCLK feeds SYSCLK directly
    if not 128000 <= pll_input <= 24000000:
        source = "MCLK" if config[CONF_USE_MCLK] else "BCLK"
        raise cv.Invalid(
            f"{source} of {pll_input} Hz is outside the PLL input range of 128 kHz to 24 MHz",
            path=[CONF_SAMPLE_RATE],
        )
    return config


AC101_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(AC101),
            cv.Optional(CONF_SAMPLE_RATE, default=16000): cv.All(
                cv.int_, cv.one_of(*SAMPLE_RATES)
            ),
            cv.Optional(
                CONF_BITS_PER_SAMPLE, default="16bit"
            ): _validate_bits_per_sample,
            cv.Optional(CONF_USE_MCLK, default=False): cv.boolean,
            cv.Optional(CONF_MCLK_MULTIPLE, default=256): cv.All(
                cv.int_, cv.one_of(*MCLK_MULTIPLES)
            ),
            cv.Optional(CONF_MIC_GAIN, default="39dB"): cv.All(
                cv.decibel, cv.float_range(min=0, max=60)
            ),
            cv.Optional(CONF_MIC_INPUT, default="separate"): cv.enum(
                MIC_INPUT_OPTIONS, lower=True
            ),
            cv.Optional(CONF_OUTPUT, default="both"): cv.enum(
                OUTPUT_OPTIONS, lower=True
            ),
            cv.Optional(CONF_VOLUME_MIN_DB, default="-60dB"): _validate_volume_db,
            cv.Optional(CONF_VOLUME_MAX_DB, default="0dB"): _validate_volume_db,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x1A)),
    _validate_config,
)


def _as_list(value) -> list:
    if value is None:
        return []
    return value if isinstance(value, list) else [value]


def final_validate_ac101(config: ConfigType) -> None:
    """Check that the i2s_audio speaker and microphone clock the bus the way the AC101 expects.

    A mismatch here caused the wrong speed and mono/stereo problems of the old fixed register values.
    """
    full_config = fv.full_config.get()
    my_id = str(config[CONF_ID])

    speakers = [
        entry
        for entry in full_config.get("speaker", [])
        if entry.get(CONF_PLATFORM) == "i2s_audio"
        and my_id in (str(dac) for dac in _as_list(entry.get(CONF_AUDIO_DAC)))
    ]
    buses = {str(bus[CONF_ID]): bus for bus in full_config.get("i2s_audio", [])}
    if speakers:
        bus_ids = {str(speaker[CONF_I2S_AUDIO_ID]) for speaker in speakers}
    elif len(buses) == 1:
        # Without a speaker the bus of the codec is only known when there is a single one
        bus_ids = set(buses)
    else:
        bus_ids = set()
    if not speakers:
        _LOGGER.warning(
            "AC101 '%s' is not the 'audio_dac' of any i2s_audio speaker: volume and mute do not "
            "reach the codec%s",
            my_id,
            "" if bus_ids else ", and sample rate and bits per sample are not checked",
        )
    microphones = [
        entry
        for entry in full_config.get("microphone", [])
        if entry.get(CONF_PLATFORM) == "i2s_audio"
        and str(entry.get(CONF_I2S_AUDIO_ID)) in bus_ids
        and entry.get("adc_type") == "external"
    ]

    for entry in speakers + microphones:
        entry_id = entry[CONF_ID]
        for key in (CONF_SAMPLE_RATE, CONF_BITS_PER_SAMPLE):
            if int(entry[key]) != config[key]:
                raise cv.Invalid(
                    f"AC101 '{my_id}' is configured for {key} {config[key]}, but '{entry_id}' "
                    f"uses {entry[key]}; both sides of the I2S bus must match",
                    path=[key],
                )
        if entry.get(CONF_I2S_MODE, "primary") != "primary":
            raise cv.Invalid(
                f"The AC101 runs as I2S secondary; '{entry_id}' must use 'i2s_mode: primary'"
            )
        if (
            config[CONF_USE_MCLK]
            and entry[CONF_MCLK_MULTIPLE] != config[CONF_MCLK_MULTIPLE]
        ):
            raise cv.Invalid(
                f"AC101 '{my_id}' expects mclk_multiple {config[CONF_MCLK_MULTIPLE]}, "
                f"but '{entry_id}' uses {entry[CONF_MCLK_MULTIPLE]}",
                path=[CONF_MCLK_MULTIPLE],
            )

    for bus_id in bus_ids:
        bus = buses.get(bus_id, {})
        if config[CONF_USE_MCLK] and CONF_I2S_MCLK_PIN not in bus:
            raise cv.Invalid(
                f"'{CONF_USE_MCLK}: true' needs 'i2s_mclk_pin' on i2s_audio bus '{bus_id}' "
                "(GPIO0 on the ESP32 AudioKit)",
                path=[CONF_USE_MCLK],
            )
        if speakers and not bus.get(CONF_FULL_DUPLEX, False):
            _LOGGER.warning(
                "i2s_audio bus '%s' is not 'full_duplex: true': a primary speaker may switch the "
                "bus to the sample rate of the stream, while AC101 '%s' stays at %s Hz",
                bus_id,
                my_id,
                config[CONF_SAMPLE_RATE],
            )


async def new_ac101(config: ConfigType) -> cg.MockObj:
    var = await i2c.new_i2c_component(config)

    cg.add(var.set_sample_rate(config[CONF_SAMPLE_RATE]))
    cg.add(var.set_bits_per_sample(config[CONF_BITS_PER_SAMPLE]))
    cg.add(var.set_use_mclk(config[CONF_USE_MCLK]))
    cg.add(var.set_mclk_multiple(config[CONF_MCLK_MULTIPLE]))
    cg.add(var.set_mic_gain(config[CONF_MIC_GAIN]))
    cg.add(var.set_mic_input(config[CONF_MIC_INPUT]))
    cg.add(var.set_output(config[CONF_OUTPUT]))
    cg.add(
        var.set_volume_range_db(config[CONF_VOLUME_MIN_DB], config[CONF_VOLUME_MAX_DB])
    )
    return var


# Deprecated top-level `ac101:` configuration, kept so existing configs still build
CONFIG_SCHEMA = AC101_SCHEMA
FINAL_VALIDATE_SCHEMA = final_validate_ac101


async def to_code(config: ConfigType) -> None:
    _LOGGER.warning(
        "The top-level 'ac101:' configuration is deprecated; "
        "use 'audio_dac: - platform: ac101' instead"
    )
    await new_ac101(config)
