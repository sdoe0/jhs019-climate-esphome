#pragma once

#include <cstddef>
#include <cstdint>

#include <driver/rmt_tx.h>

#include "esphome/core/gpio.h"
#include "jhs_packets.h"

namespace esphome {
namespace JHSClimate {

/// RMT tick: 2.5 us (400 kHz), same timing as the former rmtSetTick(rmt, 2500).
static constexpr uint32_t JHS_RMT_RESOLUTION_HZ = 400000;

/// Non-blocking transmitter for the JHS bus based on the ESP-IDF 5.x RMT TX driver.
/// Line is idle HIGH, each bit starts with a LOW pulse.
class JHSRmtTx {
 public:
  bool setup(InternalGPIOPin *pin);
  /// Queues a frame (lead-in, data MSB first, lead-out). Returns false if busy or on error.
  bool send(const uint8_t *data, size_t len);

 protected:
  static bool on_trans_done(rmt_channel_handle_t channel, const rmt_tx_done_event_data_t *edata, void *user_ctx);
  rmt_symbol_word_t make_symbol_(uint16_t low_ticks, uint16_t high_ticks) const;
  bool transmit_(const rmt_symbol_word_t *symbols, size_t count);

  static constexpr size_t SLOTS = 4;
  static constexpr size_t MAX_SYMBOLS = JHS_AC_PACKET_SIZE * 8 + 3;

  rmt_channel_handle_t channel_{nullptr};
  rmt_encoder_handle_t encoder_{nullptr};
  bool inverted_{false};
  rmt_symbol_word_t idle_symbol_{};
  // Symbol buffers must stay valid until the RMT transaction has finished -> ring of SLOTS buffers.
  rmt_symbol_word_t buffers_[SLOTS][MAX_SYMBOLS]{};
  uint32_t submitted_{0};
  volatile uint32_t completed_{0};
};

}  // namespace JHSClimate
}  // namespace esphome
