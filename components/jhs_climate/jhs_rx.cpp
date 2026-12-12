#include "jhs_rx.h"

#include <esp_attr.h>
#include <esp_timer.h>

namespace esphome {
namespace JHSClimate {

bool JHSRxDecoder::init(size_t packet_size, size_t queue_depth) {
  if (packet_size == 0 || packet_size > sizeof(this->packet_))
    return false;
  this->packet_size_ = packet_size;
  this->queue_ = xQueueCreate(queue_depth, packet_size);
  return this->queue_ != nullptr;
}

bool JHSRxDecoder::receive(uint8_t *out) {
  if (this->queue_ == nullptr)
    return false;
  return xQueueReceive(this->queue_, out, 0) == pdTRUE;
}

void IRAM_ATTR JHSRxDecoder::gpio_intr(JHSRxDecoder *self) {
  const uint32_t now = (uint32_t) esp_timer_get_time();
  const uint32_t length = now - self->last_edge_us_;
  self->last_edge_us_ = now;

  if (length <= 20 || length >= 32 * 250)
    return;

  if (length < 2 * 250 + 280) {
    // zero bit
    self->bits_ = self->bits_ + 1;
  } else if (length < 4 * 250 + 250) {
    // one bit
    const size_t bit = self->bits_;
    self->packet_[bit / 8] = self->packet_[bit / 8] | (1 << (7 - bit % 8));
    self->bits_ = bit + 1;
  } else {
    // start pulse
    self->bits_ = 0;
    for (size_t i = 0; i < self->packet_size_; i++)
      self->packet_[i] = 0;
  }

  if (self->bits_ == self->packet_size_ * 8) {
    self->bits_ = 0;
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(self->queue_, (const void *) self->packet_, &woken);
    if (woken == pdTRUE)
      portYIELD_FROM_ISR();
  }
}

}  // namespace JHSClimate
}  // namespace esphome
