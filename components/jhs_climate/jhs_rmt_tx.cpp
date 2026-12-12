#include "jhs_rmt_tx.h"

#include <esp_attr.h>
#include <soc/soc_caps.h>

#include "esphome/core/log.h"

namespace esphome {
namespace JHSClimate {

static const char *const TAG = "JHSClimate.tx";

bool IRAM_ATTR JHSRmtTx::on_trans_done(rmt_channel_handle_t channel, const rmt_tx_done_event_data_t *edata,
                                       void *user_ctx) {
  auto *self = static_cast<JHSRmtTx *>(user_ctx);
  self->completed_ = self->completed_ + 1;
  return false;
}

rmt_symbol_word_t JHSRmtTx::make_symbol_(uint16_t low_ticks, uint16_t high_ticks) const {
  rmt_symbol_word_t s{};
  s.level0 = this->inverted_ ? 1 : 0;
  s.duration0 = low_ticks;
  s.level1 = this->inverted_ ? 0 : 1;
  s.duration1 = high_ticks;
  return s;
}

bool JHSRmtTx::setup(InternalGPIOPin *pin) {
  this->inverted_ = pin->is_inverted();

  rmt_tx_channel_config_t cfg{};
  cfg.gpio_num = static_cast<gpio_num_t>(pin->get_pin());
  cfg.clk_src = RMT_CLK_SRC_DEFAULT;
  cfg.resolution_hz = JHS_RMT_RESOLUTION_HZ;
  cfg.mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;
  cfg.trans_queue_depth = SLOTS;
  cfg.intr_priority = 0;

  esp_err_t err = rmt_new_tx_channel(&cfg, &this->channel_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "rmt_new_tx_channel(GPIO%u) failed: %s", (unsigned) pin->get_pin(), esp_err_to_name(err));
    this->channel_ = nullptr;
    return false;
  }

  rmt_copy_encoder_config_t enc_cfg{};
  err = rmt_new_copy_encoder(&enc_cfg, &this->encoder_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "rmt_new_copy_encoder failed: %s", esp_err_to_name(err));
    return false;
  }

  rmt_tx_event_callbacks_t cbs{};
  cbs.on_trans_done = JHSRmtTx::on_trans_done;
  err = rmt_tx_register_event_callbacks(this->channel_, &cbs, this);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "rmt_tx_register_event_callbacks failed: %s", esp_err_to_name(err));
    return false;
  }

  err = rmt_enable(this->channel_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "rmt_enable failed: %s", esp_err_to_name(err));
    return false;
  }

  // Drive the line to its idle level (HIGH). Replaces the old RMT.conf_ch[i].conf1.idle_out_lv hack,
  // which forced the idle level of all 8 RMT channels.
  this->idle_symbol_.level0 = this->inverted_ ? 0 : 1;
  this->idle_symbol_.duration0 = 1;
  this->idle_symbol_.level1 = this->inverted_ ? 0 : 1;
  this->idle_symbol_.duration1 = 1;
  return this->transmit_(&this->idle_symbol_, 1);
}

bool JHSRmtTx::transmit_(const rmt_symbol_word_t *symbols, size_t count) {
  rmt_transmit_config_t tx_cfg{};
  tx_cfg.loop_count = 0;
  tx_cfg.flags.eot_level = this->inverted_ ? 0 : 1;
  esp_err_t err = rmt_transmit(this->channel_, this->encoder_, symbols, count * sizeof(rmt_symbol_word_t), &tx_cfg);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "rmt_transmit failed: %s", esp_err_to_name(err));
    return false;
  }
  this->submitted_++;
  return true;
}

bool JHSRmtTx::send(const uint8_t *data, size_t len) {
  if (this->channel_ == nullptr || this->encoder_ == nullptr)
    return false;
  const size_t count = len * 8 + 3;
  if (count > MAX_SYMBOLS) {
    ESP_LOGE(TAG, "Frame too long: %u bytes", (unsigned) len);
    return false;
  }
  if (this->submitted_ - this->completed_ >= SLOTS) {
    ESP_LOGW(TAG, "TX busy, frame dropped");
    return false;
  }

  rmt_symbol_word_t *buf = this->buffers_[this->submitted_ % SLOTS];
  size_t n = 0;
  // timings in ticks of 2.5 us (identical to the former Arduino implementation)
  buf[n++] = this->make_symbol_(1800, 900);  // lead-in: 4.5 ms low, 2.25 ms high
  for (size_t i = 0; i < len * 8; i++) {
    const bool bit = (data[i / 8] >> (7 - (i % 8))) & 1;
    buf[n++] = this->make_symbol_(100, bit ? 300 : 100);  // 250 us low, 750/250 us high
  }
  buf[n++] = this->make_symbol_(100, 100);  // lead-out
  buf[n++] = this->make_symbol_(200, 200);  // end
  return this->transmit_(buf, n);
}

}  // namespace JHSClimate
}  // namespace esphome
