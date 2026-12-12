#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace esphome {
namespace JHSClimate {

static constexpr std::array<uint8_t, 3> KEEPALIVE_PACKET{0x30, 0x00, 0x8a};
static constexpr std::array<uint8_t, 3> BUTTON_MODE{0x30, 0x02, 0x8c};
static constexpr std::array<uint8_t, 3> BUTTON_LOWER_TEMP{0x30, 0x0c, 0x96};
static constexpr std::array<uint8_t, 3> BUTTON_ON{0x30, 0x01, 0x8b};
static constexpr std::array<uint8_t, 3> BUTTON_TIMER{0x30, 0x00, 0x11};
static constexpr std::array<uint8_t, 3> BUTTON_FAN{0x30, 0x07, 0x91};
// static constexpr std::array<uint8_t, 3> BUTTON_SWING{0x30, 0x06, 0x90};
static constexpr std::array<uint8_t, 3> BUTTON_SLEEP{0x30, 0x11, 0x9b};
static constexpr std::array<uint8_t, 3> BUTTON_HIGHER_TEMP{0x30, 0x0b, 0x95};
static constexpr std::array<uint8_t, 3> BUTTON_UNIT_CHANGE{0x30, 0x00, 0x92};

/// @brief Packet sent from the AC to the panel.
struct JHSAcPacket {
  uint8_t addr;  // always 0x90
  uint8_t first_digit;
  uint8_t second_digit;
  uint8_t zero0;
  uint8_t zero1;

  uint8_t heat : 1;
  uint8_t dehum : 1;
  uint8_t fan_high : 1;
  uint8_t cool : 1;
  uint8_t fan_unused : 1;
  uint8_t fan : 1;
  uint8_t timer : 1;
  uint8_t unused4 : 1;

  uint8_t fan_low : 1;
  uint8_t sleep : 1;
  uint8_t unused_above_timer : 1;
  uint8_t swing : 1;

  uint8_t power : 1;
  uint8_t water_full : 1;
  uint8_t unused5 : 1;
  uint8_t beep_length : 4;
  uint8_t beep_amount : 4;
  uint8_t wifi : 1;

  /// All fields zero (bit fields were previously left uninitialised), addr = 0x90.
  JHSAcPacket() {
    std::memset(static_cast<void *>(this), 0, sizeof(*this));
    this->addr = 0x90;
  }

  std::string to_string() const;

  void set_temp(int temp);
  int get_temp() const;
  void set_display(const std::string &text);

  /// @brief Parses the packet and checks the checksum.
  static std::optional<JHSAcPacket> parse(const uint8_t *data, size_t len);

  std::vector<uint8_t> to_wire_format() const;
} __attribute__((packed));

static_assert(sizeof(JHSAcPacket) == 8, "JHSAcPacket layout changed");

static constexpr size_t JHS_AC_PACKET_SIZE = sizeof(JHSAcPacket) + 1;  // + checksum
static constexpr size_t JHS_PANEL_PACKET_SIZE = 3;

}  // namespace JHSClimate
}  // namespace esphome
