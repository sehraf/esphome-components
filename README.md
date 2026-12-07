# Custom components for ESPHome
My collection of custom components for ESPHome

## How to include these components in ESPHome
There are two common ways to use the components from this repository in your ESPHome project:

1) Pull the component directly from GitHub using external_components (recommended):

```yaml
external_components:
  - source: "github://sehraf/esphome-components@main"
    components: [ac101]
```

Replace `main` with a specific tag or commit SHA if you want to pin a release.

2) Copy files locally

If you prefer to keep the component files in your ESPHome configuration folder, copy the component directory (for example `ac101`) into a `my_components` subfolder next to your ESPHome YAML. The layout should look like:

```
/config
  /my_components
    /ac101
      __init__.py
      audio_dac.py
      select.py
      ac101.h
      ac101.cpp
      ac101_const.h
  your_esp_config.yaml
```

Then point `external_components` at the local folder instead of GitHub:

```yaml
external_components:
  - source:
      type: local
      path: my_components
    components: [ac101]
```

The rest of the configuration is the same as shown in the component's section below.

## AC101
Driver for the X-Powers AC101 audio codec, as found on the Ai-Thinker ESP32-A1S AudioKit. It is an
ESPHome `audio_dac` (volume, mute) and `audio_adc` (microphone gain) and works with the `i2s_audio`
speaker and microphone, the `speaker` media player and the voice assistant.

A complete example with media player, wake word and push to talk is
[`esp32-audiokit-voice-assistant.yaml`](esp32-audiokit-voice-assistant.yaml).

### Important note for ESP32 AudioKit users
The AudioKit comes in different flavours, please verify that it actually _has_ an AC101.
The AC101 uses I²C address `0x1A` while the ES8388 uses `0x10`, so the I²C bus scan should show
```
[I][i2c.idf:...]: Found device at address 0x1A
```
If you see address `0x10` instead, your board uses an ES8388. Also _different pins_ are used!

### Configuration
```yaml
external_components:
  - source: github://sehraf/esphome-components@main
    components: [ac101]

i2c:
  sda: GPIO33
  scl: GPIO32

i2s_audio:
  - id: i2s_bus
    i2s_lrclk_pin: GPIO26
    i2s_bclk_pin: GPIO27
    full_duplex: true

audio_dac:
  - platform: ac101
    id: codec
    sample_rate: 16000
    bits_per_sample: 16bit

microphone:
  - platform: i2s_audio
    id: mic
    i2s_audio_id: i2s_bus
    adc_type: external
    i2s_din_pin: GPIO35
    channel: right
    sample_rate: 16000
    bits_per_sample: 16bit

speaker:
  - platform: i2s_audio
    id: speaker_out
    i2s_audio_id: i2s_bus
    dac_type: external
    i2s_dout_pin: GPIO25
    channel: stereo
    sample_rate: 16000
    bits_per_sample: 16bit
    audio_dac: codec
```

The speaker amplifier of the AudioKit is enabled by GPIO21 (a `gpio` switch).

#### Options
- **sample_rate** (*Optional*, int): I²S sample rate. One of 8000, 11025, 12000, 16000, 22050,
  24000, 32000, 44100, 48000, 96000, 192000. Defaults to `16000`.
- **bits_per_sample** (*Optional*): I²S slot width, `16bit` or `32bit` (a 32 bit slot carries
  24 bit audio). Defaults to `16bit`.
- **use_mclk** (*Optional*, boolean): Clock the codec from MCLK instead of BCLK. Needs
  `i2s_mclk_pin: GPIO0` on the `i2s_audio` bus. Defaults to `false`.
- **mclk_multiple** (*Optional*, int): MCLK as multiple of the sample rate, must match the
  `i2s_audio` speaker. One of 128, 256, 384, 512. Defaults to `256`.
- **mic_gain** (*Optional*, dB): Microphone gain, 0dB to 60dB: an analog boost of 30dB to 48dB plus
  the digital ADC volume. Defaults to `39dB`.
- **mic_input** (*Optional*): Input routing to the left and right ADC channel. `separate` (MIC1 on
  the right, MIC2 on the left channel), `mic1`, `mic2`, `mixed` (both on both channels) or `line`.
  Defaults to `separate`.
- **output** (*Optional*): `speaker`, `headphone` or `both`. Defaults to `both`.
- **volume_min_db** / **volume_max_db** (*Optional*, dB): Range of the digital DAC volume the
  0 to 100 % volume maps to. Default to `-60dB` and `0dB`.
- **address** (*Optional*): I²C address. Defaults to `0x1A`.

`sample_rate` and `bits_per_sample` must be the same as on the `i2s_audio` speaker and microphone,
and the speaker must be `i2s_mode: primary` (the AC101 is the I²S secondary). The component checks
this when validating the configuration. Use `full_duplex: true` on the bus: otherwise the speaker
may switch the bus to the sample rate of the stream, while the codec stays at its configured rate.

The microphone gain can be changed at runtime with `audio_adc.set_mic_gain`, the volume with
`audio_dac.set_volume` or through the media player.

#### Selects
```yaml
select:
  - platform: ac101
    output:
      name: Audio output
    mic_input:
      name: Microphone input
```

#### Migrating from the top-level `ac101:` key
The old `ac101:` configuration still builds but is deprecated. Move it to `audio_dac:` with
`platform: ac101`, set `sample_rate` and `bits_per_sample` to the values of the `i2s_audio`
speaker and add `audio_dac: <id>` to the speaker.

Left and right output are no longer swapped: the old driver swapped them in the output mixer.

### Origin
Based on [Yveaux/AC101](https://github.com/Yveaux/AC101) (GPL-3.0), which was inspired by the
[esp-adf AC101 driver](https://github.com/donny681/esp-adf/tree/master/components/audio_hal/driver/AC101).
Register bit fields and the clock setup follow the *AC101 User Manual v1.1* by X-Powers and the
Seeed Linux driver ([respeaker/seeed-voicecard](https://github.com/respeaker/seeed-voicecard),
`ac101.c` / `ac101_regs.h`).
