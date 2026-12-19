import esphome.codegen as cg
import esphome.config_validation as cv

from esphome.components import ble_client, media_player, select, text_sensor
from esphome.const import CONF_ID


CONF_SERVICE_UUID = "service_uuid"
CONF_CHARACTERISTIC_UUID = "characteristic_uuid"

CONF_COMMAND_SERVICE_UUID = "command_service_uuid"
CONF_COMMAND_CHARACTERISTIC_UUID = "command_characteristic_uuid"

CONF_SOURCE = "source"
CONF_SOURCE_SELECT = "source_select"

SOURCE_OPTIONS = ["Optical", "Bluetooth", "AUX", "USB", "eARC"]


DEPENDENCIES = [
    "ble_client",
]

AUTO_LOAD = [
    "media_player",
    "text_sensor",
    "select",
]


aura_a50_pro_ns = cg.esphome_ns.namespace("aura_a50_pro")


AuraSourceSelect = aura_a50_pro_ns.class_(
    "AuraSourceSelect",
    select.Select,
)

AuraA50Pro = aura_a50_pro_ns.class_(
    "AuraA50Pro",
    cg.Component,
    ble_client.BLEClientNode,
    media_player.MediaPlayer,
)


CONFIG_SCHEMA = (
    media_player.media_player_schema(AuraA50Pro)
    .extend(
        {
            cv.Required(
                CONF_SERVICE_UUID
            ): cv.uuid,

            cv.Required(
                CONF_CHARACTERISTIC_UUID
            ): cv.uuid,

            cv.Optional(
                CONF_COMMAND_SERVICE_UUID,
                default="27758d11-bf3a-4ac6-bee5-6259ccb7c9b7",
            ): cv.uuid,

            cv.Optional(
                CONF_COMMAND_CHARACTERISTIC_UUID
            ): cv.uuid,

            cv.Optional(
                CONF_SOURCE
            ): text_sensor.text_sensor_schema(),

            cv.Optional(
                CONF_SOURCE_SELECT
            ): select.select_schema(AuraSourceSelect),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(ble_client.BLE_CLIENT_SCHEMA)
)


def uuid_to_array(value):
    uuid_hex = value.hex

    return [
        cg.RawExpression(
            f"0x{uuid_hex[i:i+2]}"
        )
        for i in range(0, 32, 2)
    ]


async def to_code(config):

    # ---------------------------------------------------------
    # Media player Aura
    # ---------------------------------------------------------

    var = await media_player.new_media_player(config)

    await cg.register_component(
        var,
        config
    )

    await ble_client.register_ble_node(
        var,
        config
    )


    # ---------------------------------------------------------
    # UUID characteristiche
    # ---------------------------------------------------------

    cg.add(
        var.set_service_uuid(
            uuid_to_array(
                config[CONF_SERVICE_UUID]
            )
        )
    )


    cg.add(
        var.set_command_service_uuid(
            uuid_to_array(
                config[CONF_COMMAND_SERVICE_UUID]
            )
        )
    )


    cg.add(
        var.set_characteristic_uuid(
            uuid_to_array(
                config[CONF_CHARACTERISTIC_UUID]
            )
        )
    )


    if CONF_COMMAND_CHARACTERISTIC_UUID in config:
        cg.add(
            var.set_command_characteristic_uuid(
                uuid_to_array(
                    config[
                        CONF_COMMAND_CHARACTERISTIC_UUID
                    ]
                )
            )
        )


    # ---------------------------------------------------------
    # Sensore Source
    # ---------------------------------------------------------

    if CONF_SOURCE in config:

        source = await text_sensor.new_text_sensor(
            config[CONF_SOURCE]
        )

        cg.add(
            var.set_source_sensor(
                source
            )
        )


    # ---------------------------------------------------------
    # Select Source (scrittura sorgente)
    # ---------------------------------------------------------

    if CONF_SOURCE_SELECT in config:

        source_select = await select.new_select(
            config[CONF_SOURCE_SELECT],
            options=SOURCE_OPTIONS,
        )

        cg.add(
            var.set_source_select(
                source_select
            )
        )
