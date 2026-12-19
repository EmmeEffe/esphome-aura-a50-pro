#pragma once

#include <array>
#include <string>

#include "esphome/core/component.h"
#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/media_player/media_player.h"
#include "esphome/components/select/select.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome {
namespace aura_a50_pro {

enum PropertyCode {
  e_power = 0x09,
  e_volume = 0x03,
  e_mute = 0x0a,
  e_source = 0x02,
  e_playback_state = 0x17
};

enum PlaybackState : uint8_t {
  e_playback_playing = 0x01,
  e_playback_idle = 0x02
};

enum SourceType : uint8_t {
  e_source_bluetooth = 0x02,
  e_source_eARC = 0x10,
  e_source_opt = 0x01,
  e_source_aux = 0x03,
  e_source_usb = 0x04
};

class AuraA50Pro;

// Select per la sorgente: scrive la proprietà 0x02 della cassa.
class AuraSourceSelect : public select::Select, public Parented<AuraA50Pro> {
 protected:
  void control(const std::string &value) override;
};

class AuraA50Pro : public Component,
                   public ble_client::BLEClientNode,
                   public media_player::MediaPlayer {
 public:
  void dump_config() override;

  void gattc_event_handler(
      esp_gattc_cb_event_t event,
      esp_gatt_if_t gattc_if,
      esp_ble_gattc_cb_param_t *param) override;

  media_player::MediaPlayerTraits get_traits() override;
  bool is_muted() const override { return this->muted_; }
  const std::string &get_source_type() const { return this->source_type_; }
  void set_source_type(const std::string &source_type) {
    this->publish_source_(source_type);
  }

  // Scrive la proprietà 0x02 (sorgente). Valori: 1 Optical, 2 Bluetooth,
  // 3 AUX, 4 USB, 0x10 eARC. Ritorna false se il valore non è valido o
  // l'invio fallisce. Il text sensor si aggiorna solo se la cassa conferma.
  bool set_source(uint8_t source);

  void set_service_uuid(std::array<uint8_t, 16> uuid) {
    this->service_uuid_ =
        esp32_ble_tracker::ESPBTUUID::from_raw_reversed(uuid.data());
  }

  void set_command_service_uuid(std::array<uint8_t, 16> uuid) {
    this->command_service_uuid_ =
        esp32_ble_tracker::ESPBTUUID::from_raw_reversed(uuid.data());
  }

  void set_characteristic_uuid(std::array<uint8_t, 16> uuid) {
    this->characteristic_uuid_ =
        esp32_ble_tracker::ESPBTUUID::from_raw_reversed(uuid.data());
  }

  void set_command_characteristic_uuid(std::array<uint8_t, 16> uuid) {
    this->command_characteristic_uuid_ =
        esp32_ble_tracker::ESPBTUUID::from_raw_reversed(uuid.data());
    this->has_command_characteristic_uuid_ = true;
  }

  void set_source_sensor(text_sensor::TextSensor *sensor) {
    this->source_sensor_ = sensor;
  }

  void set_source_select(AuraSourceSelect *select) {
    this->source_select_ = select;
    select->set_parent(this);
  }

  // Come set_source(uint8_t), ma con il nome (Optical, Bluetooth, AUX, USB, eARC).
  bool set_source(const std::string &source);

 protected:
  void control(const media_player::MediaPlayerCall &call) override;
  void parse_payload_(const uint8_t *data, uint16_t length);
  void publish_power_(bool power);
  void publish_volume_(uint8_t volume);
  void publish_mute_(bool muted);
  void publish_source_(const std::string &source_type);
  void publish_source_(uint8_t source_type);
  const char *source_type_to_string_(uint8_t source_type) const;
  bool resolve_command_characteristic_();
  bool send_command_(uint8_t property_id, const uint8_t *payload, size_t payload_length);
  bool send_command_(uint8_t property_id, uint8_t property_value);
  bool send_power_command_(bool power);
  bool send_volume_command_(float volume);
  bool send_mute_command_(bool muted);
  bool send_playback_command_(bool playing);
  uint8_t command_checksum_(const uint8_t *frame, size_t length) const;

  esp32_ble_tracker::ESPBTUUID service_uuid_;
  esp32_ble_tracker::ESPBTUUID characteristic_uuid_;
  esp32_ble_tracker::ESPBTUUID command_service_uuid_;
  esp32_ble_tracker::ESPBTUUID command_characteristic_uuid_;

  uint16_t notify_handle_{0};
  uint16_t command_handle_{0};
  esp_gatt_write_type_t command_write_type_{ESP_GATT_WRITE_TYPE_NO_RSP};
  bool has_command_characteristic_uuid_{false};
  bool muted_{false};
  std::string source_type_{"unknown"};
  text_sensor::TextSensor *source_sensor_{nullptr};
  AuraSourceSelect *source_select_{nullptr};
};

}  // namespace aura_a50_pro
}  // namespace esphome
