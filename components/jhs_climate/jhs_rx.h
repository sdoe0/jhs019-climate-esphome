#pragma once

#include <cstddef>
#include <cstdint>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "jhs_packets.h"

namespace esphome {
namespace JHSClimate {

/// Pulse-distance decoder for the JHS bus (unit 250 us), fed by falling edges from a GPIO interrupt.
/// Complete packets are pushed into a FreeRTOS queue and read in loop().
class JHSRxDecoder {
 public:
  bool init(size_t packet_size, size_t queue_depth);
  /// Non-blocking; returns true if a complete packet was copied to `out` (packet_size bytes).
  bool receive(uint8_t *out);

  static void gpio_intr(JHSRxDecoder *self);

 protected:
  QueueHandle_t queue_{nullptr};
  size_t packet_size_{0};
  volatile uint32_t last_edge_us_{0};
  volatile size_t bits_{0};
  volatile uint8_t packet_[JHS_AC_PACKET_SIZE]{};
};

}  // namespace JHSClimate
}  // namespace esphome
