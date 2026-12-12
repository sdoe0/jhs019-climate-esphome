import esphome.codegen as cg
from esphome import pins
from esphome.components import binary_sensor, climate, esp32
import esphome.config_validation as cv

AUTO_LOAD = ["binary_sensor", "climate"]
MULTI_CONF = True

jhs_climate_ns = cg.esphome_ns.namespace("JHSClimate")
JHSClimate = jhs_climate_ns.class_("JHSClimate", cg.Component, climate.Climate)

# YAML keys are named from the AC/panel point of view (unchanged for compatibility):
# "ac_rx_pin" is the AC's RX line -> our TX output, etc.
CONF_AC_TX_PIN = "ac_rx_pin"
CONF_AC_RX_PIN = "ac_tx_pin"
CONF_PANEL_TX_PIN = "panel_rx_pin"
CONF_PANEL_RX_PIN = "panel_tx_pin"
CONF_WATER_FULL_SENSOR = "water_full_sensor"

CONFIG_SCHEMA = cv.All(
    climate.climate_schema(JHSClimate)
    .extend(
        {
            cv.Required(CONF_AC_TX_PIN): pins.internal_gpio_output_pin_schema,
            cv.Required(CONF_AC_RX_PIN): pins.internal_gpio_input_pin_schema,
            cv.Required(CONF_PANEL_TX_PIN): pins.internal_gpio_output_pin_schema,
            cv.Required(CONF_PANEL_RX_PIN): pins.internal_gpio_input_pin_schema,
            cv.Required(
                CONF_WATER_FULL_SENSOR
            ): binary_sensor.binary_sensor_schema(),
        }
    )
    .extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
)


async def to_code(config):
    # ESPHome excludes the ESP-IDF RMT driver by default -> re-enable it
    if hasattr(esp32, "include_builtin_idf_component"):
        esp32.include_builtin_idf_component("esp_driver_rmt")

    var = await climate.new_climate(config)
    await cg.register_component(var, config)

    water_full_sensor = await binary_sensor.new_binary_sensor(
        config[CONF_WATER_FULL_SENSOR]
    )
    cg.add(var.set_water_full_sensor(water_full_sensor))

    ac_tx_pin = await cg.gpio_pin_expression(config[CONF_AC_TX_PIN])
    ac_rx_pin = await cg.gpio_pin_expression(config[CONF_AC_RX_PIN])
    panel_tx_pin = await cg.gpio_pin_expression(config[CONF_PANEL_TX_PIN])
    panel_rx_pin = await cg.gpio_pin_expression(config[CONF_PANEL_RX_PIN])
    cg.add(var.set_ac_tx_pin(ac_tx_pin))
    cg.add(var.set_ac_rx_pin(ac_rx_pin))
    cg.add(var.set_panel_tx_pin(panel_tx_pin))
    cg.add(var.set_panel_rx_pin(panel_rx_pin))
