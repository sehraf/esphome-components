import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv
from esphome.const import CONF_OUTPUT, ENTITY_CATEGORY_CONFIG
from esphome.types import ConfigType

from . import AC101, CONF_AC101_ID, CONF_MIC_INPUT

# Same order as the AC101Output / AC101MicInput enums
OUTPUT_OPTION_NAMES = ["Speaker", "Headphone", "Both"]
MIC_INPUT_OPTION_NAMES = ["Separate", "MIC1", "MIC2", "Mixed", "Line"]

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_AC101_ID): cv.use_id(AC101),
        cv.Optional(CONF_OUTPUT): select.select_schema(
            select.ApplySelect,
            entity_category=ENTITY_CATEGORY_CONFIG,
            icon="mdi:speaker",
        ),
        cv.Optional(CONF_MIC_INPUT): select.select_schema(
            select.ApplySelect,
            entity_category=ENTITY_CATEGORY_CONFIG,
            icon="mdi:microphone",
        ),
    }
)


async def to_code(config: ConfigType) -> None:
    cg.add_define("USE_AC101_SELECT")
    hub = await cg.get_variable(config[CONF_AC101_ID])
    selects = select.sub_selects(config, parent=hub)
    # The initial value comes from the codec's own `output` / `mic_input` option; setup() publishes it
    await selects(
        CONF_OUTPUT,
        hub.set_output_select,
        options=OUTPUT_OPTION_NAMES,
        apply="set_output(static_cast<ac101::AC101Output>(index))",
        publish="on_success",
    )
    await selects(
        CONF_MIC_INPUT,
        hub.set_mic_input_select,
        options=MIC_INPUT_OPTION_NAMES,
        apply="set_mic_input(static_cast<ac101::AC101MicInput>(index))",
        publish="on_success",
    )
