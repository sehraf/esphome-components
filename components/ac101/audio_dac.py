from esphome.types import ConfigType

from . import AC101_SCHEMA, final_validate_ac101, new_ac101

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["audio_adc"]

CONFIG_SCHEMA = AC101_SCHEMA
FINAL_VALIDATE_SCHEMA = final_validate_ac101


async def to_code(config: ConfigType) -> None:
    await new_ac101(config)
