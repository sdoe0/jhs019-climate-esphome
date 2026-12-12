#include "jhs_climate.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "esphome/core/log.h"

#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif

namespace esphome {
namespace JHSClimate {

static const char *const TAG = "JHSClimate";

static std::string bytes_to_hex2(const uint8_t *data, size_t len) {
  std::string out;
  out.reserve(len * 2);
  char buf[3];
  for (size_t i = 0; i < len; i++) {
    snprintf(buf, sizeof(buf), "%02x", data[i]);
    out += buf;
  }
  return out;
}

static bool packet_equals(const uint8_t *packet, const std::array<uint8_t, JHS_PANEL_PACKET_SIZE> &ref) {
  return std::memcmp(packet, ref.data(), JHS_PANEL_PACKET_SIZE) == 0;
}

void JHSClimate::setup() {
  ESP_LOGI(TAG, "Setting up JHSClimate...");

  if (!this->panel_tx_.setup(this->panel_tx_pin_) || !this->ac_tx_.setup(this->ac_tx_pin_)) {
    this->mark_failed();
    return;
  }

  if (!this->ac_rx_.init(JHS_AC_PACKET_SIZE, 32) || !this->panel_rx_.init(JHS_PANEL_PACKET_SIZE, 32)) {
    ESP_LOGE(TAG, "Could not create RX queues");
    this->mark_failed();
    return;
  }

  // RX pins: AC line as plain input, panel line with pull-down (as in the original implementation)
  this->ac_rx_pin_->setup();
  this->ac_rx_pin_->pin_mode(gpio::FLAG_INPUT);
  this->panel_rx_pin_->setup();
  this->panel_rx_pin_->pin_mode(gpio::FLAG_INPUT | gpio::FLAG_PULLDOWN);
  this->ac_rx_pin_->attach_interrupt(&JHSRxDecoder::gpio_intr, &this->ac_rx_, gpio::INTERRUPT_FALLING_EDGE);
  this->panel_rx_pin_->attach_interrupt(&JHSRxDecoder::gpio_intr, &this->panel_rx_, gpio::INTERRUPT_FALLING_EDGE);

  this->water_full_sensor_->publish_state(false);

  // send hello packet to panel
  JHSAcPacket hello_packet;
  hello_packet.beep_amount = 0;
  hello_packet.beep_length = 0;
  hello_packet.power = 0;
  hello_packet.cool = 1;
  hello_packet.water_full = 1;
  hello_packet.set_display("HA");
  auto wire = hello_packet.to_wire_format();
  this->send_to_panel(wire.data(), wire.size());

  ESP_LOGI(TAG, "JHSClimate setup complete");
}

void JHSClimate::control(const climate::ClimateCall &call) {
  if (call.get_target_temperature().has_value()) {
    this->target_temperature = *call.get_target_temperature();
    this->steps_left_to_adjust_temp_ = 24;
  }
  if (call.get_mode().has_value()) {
    this->mode = *call.get_mode();
    this->steps_left_to_adjust_mode_ = 8;
  }
  if (call.get_fan_mode().has_value()) {
    this->fan_mode = *call.get_fan_mode();
    this->steps_left_to_adjust_fan_ = 1;
  }
  if (call.get_preset().has_value()) {
    this->preset = *call.get_preset();
    this->adjust_preset_ = true;
  }
  this->publish_state();
}

climate::ClimateTraits JHSClimate::traits() {
  auto traits = climate::ClimateTraits();
  traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  traits.set_supported_modes({climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_DRY, climate::CLIMATE_MODE_COOL,
                              climate::CLIMATE_MODE_FAN_ONLY});
  traits.set_supported_fan_modes({climate::CLIMATE_FAN_LOW, climate::CLIMATE_FAN_HIGH});
  traits.set_supported_presets({climate::CLIMATE_PRESET_NONE, climate::CLIMATE_PRESET_SLEEP});
  traits.set_visual_min_temperature(16);
  traits.set_visual_max_temperature(31);
  traits.set_visual_temperature_step(1);
  return traits;
}

void JHSClimate::dump_config() {
  ESP_LOGCONFIG(TAG, "JHSClimate:");
  LOG_PIN("  AC TX Pin: ", this->ac_tx_pin_);
  LOG_PIN("  AC RX Pin: ", this->ac_rx_pin_);
  LOG_PIN("  Panel TX Pin: ", this->panel_tx_pin_);
  LOG_PIN("  Panel RX Pin: ", this->panel_rx_pin_);
  ESP_LOGCONFIG(TAG, "  RMT resolution: %u Hz", (unsigned) JHS_RMT_RESOLUTION_HZ);
}

void JHSClimate::loop() {
  this->recv_from_ac();
  this->recv_from_panel();
}

void JHSClimate::send_to_ac(const uint8_t *data, size_t len) {
  ESP_LOGVV(TAG, "Sending to AC: %s", bytes_to_hex2(data, len).c_str());
  this->ac_tx_.send(data, len);
}

void JHSClimate::send_to_panel(const uint8_t *data, size_t len) {
  ESP_LOGVV(TAG, "Sending to panel: %s", bytes_to_hex2(data, len).c_str());
  this->panel_tx_.send(data, len);
}

void JHSClimate::recv_from_panel() {
  uint8_t packet[JHS_PANEL_PACKET_SIZE];
  while (this->panel_rx_.receive(packet)) {
    if (packet_equals(packet, KEEPALIVE_PACKET)) {
      ESP_LOGVV(TAG, "Received keepalive packet from panel");
    } else if (packet_equals(packet, BUTTON_ON)) {
      ESP_LOGI(TAG, "Received BUTTON_ON from panel");
    } else if (packet_equals(packet, BUTTON_LOWER_TEMP)) {
      ESP_LOGI(TAG, "Received BUTTON_LOWER_TEMP from panel");
    } else if (packet_equals(packet, BUTTON_HIGHER_TEMP)) {
      ESP_LOGI(TAG, "Received BUTTON_HIGHER_TEMP from panel");
    } else if (packet_equals(packet, BUTTON_MODE)) {
      ESP_LOGI(TAG, "Received BUTTON_MODE from panel");
    } else if (packet_equals(packet, BUTTON_FAN)) {
      ESP_LOGI(TAG, "Received BUTTON_FAN from panel");
    } else if (packet_equals(packet, BUTTON_SLEEP)) {
      ESP_LOGI(TAG, "Received BUTTON_SLEEP from panel");
    } else if (packet_equals(packet, BUTTON_TIMER)) {
      ESP_LOGI(TAG, "Received BUTTON_TIMER from panel");
    } else if (packet_equals(packet, BUTTON_UNIT_CHANGE)) {
      ESP_LOGI(TAG, "Received BUTTON_UNIT_CHANGE from panel, ignoring");
      JHSAcPacket reply;
      reply.set_display("00");
      auto wire = reply.to_wire_format();
      this->send_to_panel(wire.data(), wire.size());
      continue;
    } else {
      ESP_LOGI(TAG, "Received unknown packet from panel: %s", bytes_to_hex2(packet, JHS_PANEL_PACKET_SIZE).c_str());
    }
    // forward panel packet to the AC
    this->send_to_ac(packet, JHS_PANEL_PACKET_SIZE);
  }
}

bool JHSClimate::is_adjusting() const {
  return this->steps_left_to_adjust_fan_ > 0 || this->steps_left_to_adjust_temp_ > 0 ||
         this->steps_left_to_adjust_mode_ > 0 || this->adjust_preset_;
}

void JHSClimate::recv_from_ac() {
  uint8_t raw[JHS_AC_PACKET_SIZE];

  while (this->ac_rx_.receive(raw)) {
    auto parsed = JHSAcPacket::parse(raw, JHS_AC_PACKET_SIZE);
    if (!parsed.has_value()) {
      ESP_LOGV(TAG, "Received invalid packet from AC");
      continue;
    }
    JHSAcPacket packet = *parsed;
    ESP_LOGVV(TAG, "Received new packet from AC: %s", packet.to_string().c_str());

    // Modify the packet
#ifdef USE_WIFI
    packet.wifi = !wifi::global_wifi_component->is_connected();
#endif
    if (this->is_adjusting()) {
      packet.beep_amount = 0;
      packet.beep_length = 0;
      packet.power = 0;
    }

    climate::ClimateMode mode_from_packet = climate::CLIMATE_MODE_OFF;
    if (packet.cool) {
      mode_from_packet = climate::CLIMATE_MODE_COOL;
    } else if (packet.heat) {
      mode_from_packet = climate::CLIMATE_MODE_HEAT;
    } else if (packet.fan) {
      mode_from_packet = climate::CLIMATE_MODE_FAN_ONLY;
    } else if (packet.dehum) {
      mode_from_packet = climate::CLIMATE_MODE_DRY;
    }

    climate::ClimateFanMode fan_from_packet = climate::CLIMATE_FAN_LOW;
    if (packet.fan_high)
      fan_from_packet = climate::CLIMATE_FAN_HIGH;
    if (packet.fan_low)
      fan_from_packet = climate::CLIMATE_FAN_LOW;

    climate::ClimatePreset preset_from_packet =
        packet.sleep ? climate::CLIMATE_PRESET_SLEEP : climate::CLIMATE_PRESET_NONE;

    if (!this->is_adjusting()) {
      // not adjusting -> mirror the AC state into the climate entity
      bool did_change = false;
      const int temp = packet.get_temp();
      if (temp > 0 && this->target_temperature != temp && packet.cool) {
        this->target_temperature = temp;
        did_change = true;
      }
      if (this->current_temperature != temp) {
        this->current_temperature = temp;  // fake current temperature (display value)
        did_change = true;
      }
      if (this->mode != mode_from_packet) {
        this->mode = mode_from_packet;
        did_change = true;
      }
      if (this->fan_mode != fan_from_packet) {
        this->fan_mode = fan_from_packet;
        did_change = true;
      }
      if (this->preset != preset_from_packet) {
        this->preset = preset_from_packet;
        did_change = true;
      }
      if (did_change)
        this->publish_state();

      if (this->water_full_ != (bool) packet.water_full) {
        const uint32_t now = millis();
        if (packet.water_full) {
          this->water_full_ = true;
        } else {
          // only clear after the flag has been gone for WATER_FULL_INTERVAL (display blinks)
          this->water_full_ = (now - this->last_water_full_) <= WATER_FULL_INTERVAL;
        }
        this->last_water_full_ = now;
        this->water_full_sensor_->publish_state(this->water_full_);
      }
    } else {
      const uint32_t now = millis();
      if (now - this->last_adjustment_ < ADJUSTMENT_INTERVAL)
        continue;
      this->last_adjustment_ = now;

      if (this->steps_left_to_adjust_temp_ > 0) {
        if (this->target_temperature != packet.get_temp()) {
          if (this->target_temperature > packet.get_temp()) {
            ESP_LOGD(TAG, "Sending BUTTON_HIGHER_TEMP packet to AC");
            this->send_to_ac(BUTTON_HIGHER_TEMP.data(), BUTTON_HIGHER_TEMP.size());
          } else {
            ESP_LOGD(TAG, "Sending BUTTON_LOWER_TEMP packet to AC");
            this->send_to_ac(BUTTON_LOWER_TEMP.data(), BUTTON_LOWER_TEMP.size());
          }
          this->steps_left_to_adjust_temp_--;
        } else {
          this->steps_left_to_adjust_temp_ = 0;
        }
      }
      if (this->steps_left_to_adjust_fan_ > 0) {
        if (this->fan_mode != fan_from_packet) {
          ESP_LOGD(TAG, "Sending BUTTON_FAN packet to AC");
          this->send_to_ac(BUTTON_FAN.data(), BUTTON_FAN.size());
          this->steps_left_to_adjust_fan_--;
        } else {
          this->steps_left_to_adjust_fan_ = 0;
        }
      }
      if (this->adjust_preset_) {
        if (this->preset != preset_from_packet) {
          ESP_LOGD(TAG, "Sending BUTTON_SLEEP packet to AC");
          this->send_to_ac(BUTTON_SLEEP.data(), BUTTON_SLEEP.size());
        }
        this->adjust_preset_ = false;
      }
      if (this->steps_left_to_adjust_mode_ > 0) {
        if (this->mode != mode_from_packet) {
          if (this->mode == climate::CLIMATE_MODE_OFF || mode_from_packet == climate::CLIMATE_MODE_OFF) {
            ESP_LOGD(TAG, "Sending BUTTON_ON packet to AC");
            this->send_to_ac(BUTTON_ON.data(), BUTTON_ON.size());
          } else {
            ESP_LOGD(TAG, "Sending BUTTON_MODE packet to AC");
            this->send_to_ac(BUTTON_MODE.data(), BUTTON_MODE.size());
          }
          this->steps_left_to_adjust_mode_--;
        } else {
          this->steps_left_to_adjust_mode_ = 0;
        }
      }
    }

    // forward (modified) AC packet to the panel
    auto wire = packet.to_wire_format();
    this->send_to_panel(wire.data(), wire.size());
  }
}

}  // namespace JHSClimate
}  // namespace esphome
