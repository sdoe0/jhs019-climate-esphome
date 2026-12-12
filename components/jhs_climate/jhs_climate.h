#pragma once

#include <cstddef>
#include <cstdint>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/climate/climate.h"
#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/core/hal.h"

#include "jhs_packets.h"
#include "jhs_rmt_tx.h"
#include "jhs_rx.h"

namespace esphome {
namespace JHSClimate {

class JHSClimate : public Component, public climate::Climate {
 public:
  // pin setters
  void set_ac_tx_pin(InternalGPIOPin *pin) { this->ac_tx_pin_ = pin; }
  void set_ac_rx_pin(InternalGPIOPin *pin) { this->ac_rx_pin_ = pin; }
  void set_panel_tx_pin(InternalGPIOPin *pin) { this->panel_tx_pin_ = pin; }
  void set_panel_rx_pin(InternalGPIOPin *pin) { this->panel_rx_pin_ = pin; }

  void set_water_full_sensor(binary_sensor::BinarySensor *sensor) { this->water_full_sensor_ = sensor; }

  // esphome handlers
  void setup() override;
  void dump_config() override;
  void loop() override;

 protected:
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;

  // true while a change requested externally (e.g. Home Assistant) is being applied by simulated button presses
  bool is_adjusting() const;

  void recv_from_panel();
  void recv_from_ac();
  void send_to_ac(const uint8_t *data, size_t len);
  void send_to_panel(const uint8_t *data, size_t len);

  InternalGPIOPin *ac_tx_pin_{nullptr};
  InternalGPIOPin *ac_rx_pin_{nullptr};
  InternalGPIOPin *panel_tx_pin_{nullptr};
  InternalGPIOPin *panel_rx_pin_{nullptr};
  binary_sensor::BinarySensor *water_full_sensor_{nullptr};

  JHSRmtTx ac_tx_;
  JHSRmtTx panel_tx_;
  JHSRxDecoder ac_rx_;
  JHSRxDecoder panel_rx_;

  uint32_t last_adjustment_{0};
  static constexpr uint32_t ADJUSTMENT_INTERVAL = 100;
  int steps_left_to_adjust_mode_{0};
  int steps_left_to_adjust_temp_{0};
  int steps_left_to_adjust_fan_{0};
  bool adjust_preset_{false};
  bool water_full_{false};
  uint32_t last_water_full_{0};
  static constexpr uint32_t WATER_FULL_INTERVAL = 3000;
};

}  // namespace JHSClimate
}  // namespace esphome
