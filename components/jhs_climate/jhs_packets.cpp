#include "jhs_packets.h"

#include <cstdio>
#include <sstream>

#include "esphome/core/log.h"

namespace esphome {
namespace JHSClimate {

static const char *const TAG = "JHSClimate";

static char seven_segment_to_char(uint8_t s7)
{
    switch (s7)
    {
    case 0x3F:
        return '0';
    case 0x06:
        return '1';
    case 0x5B:
        return '2';
    case 0x4F:
        return '3';
    case 0x66:
        return '4';
    case 0x6D:
        return '5';
    case 0x7D:
        return '6';
    case 0x07:
        return '7';
    case 0x7F:
        return '8';
    case 0x6F:
        return '9';
    case 0x77:
        return 'A';
    case 0x7C:
        return 'B';
    case 0x39:
        return 'C';
    case 0x5E:
        return 'D';
    case 0x79:
        return 'E';
    case 0x71:
        return 'F';
    case 0x74:
        return 'h';
    case 0x76:
        return 'H';
    default:
        return '?';
    }
}
static uint8_t char_to_seven_segment(char c)
{
    switch (c)
    {
    case '0':
        return 0x3F;
    case '1':
        return 0x06;
    case '2':
        return 0x5B;
    case '3':
        return 0x4F;
    case '4':
        return 0x66;
    case '5':
        return 0x6D;
    case '6':
        return 0x7D; 
    case '7':
        return 0x07;
    case '8':
        return 0x7F;
    case '9':
        return 0x6F;
    case 'A':
        return 0x77;
    case 'B':
        return 0x7C;
    case 'C':
        return 0x39;
    case 'D':
        return 0x5E;
    case 'E':
        return 0x79;
    case 'F':
        return 0x71;
    case 'd':
        return 0x5e;
    case 'h':
        return 0x74;
    case 'H':
        return 0x76;
    default:
        return 0x00;
    }
}

static std::string bytes_to_hex(const uint8_t *data, size_t len) {
  std::string out;
  out.reserve(len * 2);
  char buf[3];
  for (size_t i = 0; i < len; i++) {
    snprintf(buf, sizeof(buf), "%02x", data[i]);
    out += buf;
  }
  return out;
}

static uint8_t calc_checksum(const uint8_t *data, size_t len) {
  uint8_t checksum = 90;
  for (size_t i = 0; i < len; i++)
    checksum += data[i];
  return checksum;
}

std::string JHSAcPacket::to_string() const {
  std::stringstream ss;
  ss << "DISP:";
  ss << seven_segment_to_char(first_digit);
  ss << seven_segment_to_char(second_digit);
  if (this->power)
    ss << " POWER";
  if (this->cool)
    ss << " COOL";
  if (this->dehum)
    ss << " DEHUM";
  if (this->heat)
    ss << " HEAT";
  if (this->fan)
    ss << " FANONLY";
  if (this->fan_low)
    ss << " FANLOW";
  if (this->fan_high)
    ss << " FANHIGH";
  if (this->water_full)
    ss << " WATERFULL";
  if (this->sleep)
    ss << " SLEEP";
  if (this->timer)
    ss << " TIMER";
  if (this->beep_amount > 0 && this->beep_length > 0) {
    ss << " BEEP " << (int) this->beep_amount << " times, " << (int) this->beep_length;
  }
  return ss.str();
}

int JHSAcPacket::get_temp() const {
  char d1 = seven_segment_to_char(first_digit);
  char d2 = seven_segment_to_char(second_digit);
  if (d1 > '9' || d2 > '9' || d1 < '0' || d2 < '0')
    return -1;
  return (d1 - '0') * 10 + (d2 - '0');
}

void JHSAcPacket::set_temp(int temp) {
  if (temp < 0 || temp > 99)
    return;
  first_digit = char_to_seven_segment(temp / 10 + '0');
  second_digit = char_to_seven_segment(temp % 10 + '0');
}

void JHSAcPacket::set_display(const std::string &text) {
  if (text.size() != 2)
    return;
  first_digit = char_to_seven_segment(text[0]);
  second_digit = char_to_seven_segment(text[1]);
}

std::optional<JHSAcPacket> JHSAcPacket::parse(const uint8_t *data, size_t len) {
  if (len != JHS_AC_PACKET_SIZE) {
    ESP_LOGE(TAG, "Invalid packet size: %u, should be %u", (unsigned) len, (unsigned) JHS_AC_PACKET_SIZE);
    return std::nullopt;
  }
  const uint8_t checksum = data[len - 1];
  const uint8_t checksum_calculated = calc_checksum(data, len - 1);
  if (checksum != checksum_calculated) {
    ESP_LOGV(TAG, "JHS AC packet checksum mismatch: %u != %u in packet: %s", checksum, checksum_calculated,
             bytes_to_hex(data, len).c_str());
    return std::nullopt;
  }
  JHSAcPacket packet;
  std::memcpy(static_cast<void *>(&packet), data, sizeof(JHSAcPacket));
  return packet;
}

std::vector<uint8_t> JHSAcPacket::to_wire_format() const {
  std::vector<uint8_t> data(JHS_AC_PACKET_SIZE);
  std::memcpy(data.data(), static_cast<const void *>(this), sizeof(JHSAcPacket));
  data.back() = calc_checksum(data.data(), sizeof(JHSAcPacket));
  return data;
}

}  // namespace JHSClimate
}  // namespace esphome
