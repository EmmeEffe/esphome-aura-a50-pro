#include "aura_a50_pro.h"

#include "esphome/core/log.h"
#include "esphome/core/helpers.h"

#include <cstring>
#include <vector>

namespace esphome {
namespace aura_a50_pro {

static const char *const TAG = "aura_a50_pro";

// Compat con ESPHome recenti: to_string()/format_hex_pretty() sono stati rimossi.
static std::string uuid_str(const esp32_ble_tracker::ESPBTUUID &uuid) {
  char buf[40];  // >= UUID_STR_LEN (37)
  return uuid.to_str(buf);
}

static std::string hex_str(const uint8_t *data, size_t length) {
  std::string out(format_hex_pretty_size(length), '\0');
  format_hex_pretty_to(&out[0], out.size(), data, length);
  out.resize(strlen(out.c_str()));
  return out;
}

void AuraA50Pro::dump_config() {
  ESP_LOGCONFIG(TAG, "Aura A50 Pro");
  ESP_LOGCONFIG(TAG, "  Service UUID: %s",
                uuid_str(this->service_uuid_).c_str());
  ESP_LOGCONFIG(TAG, "  Characteristic UUID: %s",
                uuid_str(this->characteristic_uuid_).c_str());
  ESP_LOGCONFIG(TAG, "  Command Service UUID: %s",
                uuid_str(this->command_service_uuid_).c_str());
  if (this->has_command_characteristic_uuid_) {
    ESP_LOGCONFIG(TAG, "  Command Characteristic UUID: %s",
                  uuid_str(this->command_characteristic_uuid_).c_str());
  } else {
    ESP_LOGCONFIG(TAG, "  Command Characteristic UUID: auto");
  }
}

media_player::MediaPlayerTraits AuraA50Pro::get_traits() {
  auto traits = media_player::MediaPlayerTraits();
  traits.set_supports_pause(true);
  traits.set_supports_turn_off_on(true);
  return traits;
}

void AuraA50Pro::control(const media_player::MediaPlayerCall &call) {
  if (call.get_volume().has_value())
    this->send_volume_command_(call.get_volume().value());

  if (call.get_command().has_value()) {
    switch (call.get_command().value()) {
      case media_player::MEDIA_PLAYER_COMMAND_TURN_ON:
        this->send_power_command_(true);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_TURN_OFF:
        this->send_power_command_(false);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_PLAY:
        this->send_playback_command_(true);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_PAUSE:
      case media_player::MEDIA_PLAYER_COMMAND_STOP:
        this->send_playback_command_(false);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_MUTE:
        this->send_mute_command_(true);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_UNMUTE:
        this->send_mute_command_(false);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_VOLUME_UP:
        this->send_volume_command_(this->volume + 0.05f);
        break;
      case media_player::MEDIA_PLAYER_COMMAND_VOLUME_DOWN:
        this->send_volume_command_(this->volume - 0.05f);
        break;
      default:
        ESP_LOGW(
            TAG,
            "Media player command %s is not supported yet",
            media_player::media_player_command_to_string(
                call.get_command().value()));
        break;
    }
  }
}

void AuraA50Pro::gattc_event_handler(
    esp_gattc_cb_event_t event,
    esp_gatt_if_t gattc_if,
    esp_ble_gattc_cb_param_t *param) {

  switch (event) {

    case ESP_GATTC_SEARCH_CMPL_EVT: {
      auto *chr = this->parent()->get_characteristic(
          this->service_uuid_,
          this->characteristic_uuid_);

      if (chr == nullptr) {
        ESP_LOGE(TAG, "Notification characteristic not found");
        return;
      }

      this->notify_handle_ = chr->handle;
      this->resolve_command_characteristic_();

      ESP_LOGD(
          TAG,
          "Notification characteristic found, handle=0x%04X",
          this->notify_handle_);

      auto status = esp_ble_gattc_register_for_notify(
          this->parent()->get_gattc_if(),
          this->parent()->get_remote_bda(),
          chr->handle);

      if (status != ESP_OK) {
        ESP_LOGE(
            TAG,
            "Failed to register for notifications, status=%d",
            status);
      }

      break;
    }

    case ESP_GATTC_REG_FOR_NOTIFY_EVT: {
      if (param->reg_for_notify.handle != this->notify_handle_)
        break;

      if (param->reg_for_notify.status != ESP_GATT_OK) {
        ESP_LOGE(
            TAG,
            "Notification registration failed, status=%d",
            param->reg_for_notify.status);
        break;
      }

      ESP_LOGI(TAG, "Notifications enabled");

      this->node_state =
          esp32_ble_tracker::ClientState::ESTABLISHED;

      break;
    }

    case ESP_GATTC_NOTIFY_EVT: {
      if (param->notify.handle != this->notify_handle_)
        break;

      ESP_LOGD(
          TAG,
          "RX: %s",
          hex_str(
              param->notify.value,
              param->notify.value_len)
              .c_str());

      this->parse_payload_(
          param->notify.value,
          param->notify.value_len);

      break;
    }

    case ESP_GATTC_DISCONNECT_EVT: {
      this->notify_handle_ = 0;
      this->command_handle_ = 0;
      this->node_state =
          esp32_ble_tracker::ClientState::IDLE;
      this->state =
          media_player::MediaPlayerState::MEDIA_PLAYER_STATE_NONE;
      this->publish_state();

      ESP_LOGW(TAG, "Disconnected");
      break;
    }

    default:
      break;
  }
}

void AuraA50Pro::parse_payload_(
    const uint8_t *data,
    uint16_t length) {

  if (length < 7)
    return;

  if (data[0] != 0xBB) {
    ESP_LOGW(
        TAG,
        "Unknown packet: %s",
        hex_str(data, length).c_str());
    return;
  }

  const uint8_t type = data[4];

  bool power, mute;
  uint8_t volume;

  switch (type) {

    case e_power:
      ESP_LOGI(
          TAG,
          "Property 0x09 = %u",
          data[5]);
      power = data[5] != 0;

      ESP_LOGI(
          TAG,
          "Power: %s",
          power ? "ON" : "OFF");

      this->publish_power_(power);

      break;

    case e_volume:
      volume = data[5];
      this->publish_volume_(volume);

      ESP_LOGI(
          TAG,
          "Property 0x03 = %u",
          data[5]);
      ESP_LOGI(
          TAG,
          "Volume = %d",
          volume);
      break;

    case e_mute:
      ESP_LOGI(
          TAG,
          "Property 0x0a = %u",
          data[5]);
      mute = data[5] == 0;
      ESP_LOGI(
          TAG,
          "Mute: %s",
          mute ? "MUTE" : "NON MUTE");
      this->publish_mute_(mute);
      break;

    case e_source:
        ESP_LOGI(
          TAG,
          "Property 0x02 = %u",
          data[5]);
        this->publish_source_(data[5]);
        break;

    case 0x16:
      ESP_LOGI(
          TAG,
          "Property 0x16 = %u",
          data[5]);
      break;

    case e_playback_state:
      if (length >= 8) {
        ESP_LOGI(
            TAG,
            "Property 0x17 = %u %u",
            data[5],
            data[6]);

        if (data[5] == 0x02) {
          if (data[6] == e_playback_playing) {
            this->state =
                media_player::MediaPlayerState::MEDIA_PLAYER_STATE_PLAYING;
            this->publish_state();
          } else if (data[6] == e_playback_idle) {
            this->state =
                media_player::MediaPlayerState::MEDIA_PLAYER_STATE_IDLE;
            this->publish_state();
          } else {
            ESP_LOGW(TAG, "Unknown playback state 0x%02X", data[6]);
          }
        }
      }
      break;
      
    default:
      ESP_LOGI(
          TAG,
          "Unknown property 0x%02X: %s",
          type,
          hex_str(data, length).c_str());
      break;
  }
}

void AuraA50Pro::publish_power_(bool power) {
  this->state = power
                    ? media_player::MediaPlayerState::MEDIA_PLAYER_STATE_ON
                    : media_player::MediaPlayerState::MEDIA_PLAYER_STATE_OFF;
  this->publish_state();
}

void AuraA50Pro::publish_volume_(uint8_t volume) {
  this->volume = clamp(volume / 100.0f, 0.0f, 1.0f);
  this->publish_state();
}

void AuraA50Pro::publish_mute_(bool muted) {
  this->muted_ = muted;
  this->publish_state();
}

bool AuraA50Pro::resolve_command_characteristic_() {
  esp32_ble_client::BLECharacteristic *chr = nullptr;

  if (this->has_command_characteristic_uuid_) {
    chr = this->parent()->get_characteristic(
        this->command_service_uuid_,
        this->command_characteristic_uuid_);

    if (chr == nullptr) {
      ESP_LOGW(
          TAG,
          "Command characteristic %s not found in service %s",
          uuid_str(this->command_characteristic_uuid_).c_str(),
          uuid_str(this->command_service_uuid_).c_str());
      return false;
    }
  } else {
    auto *service = this->parent()->get_service(this->command_service_uuid_);
    if (service == nullptr) {
      ESP_LOGW(
          TAG,
          "Command service %s not found",
          uuid_str(this->command_service_uuid_).c_str());
      return false;
    }

    if (!service->parsed)
      service->parse_characteristics();

    for (auto *candidate : service->characteristics) {
      if ((candidate->properties & ESP_GATT_CHAR_PROP_BIT_WRITE) ||
          (candidate->properties & ESP_GATT_CHAR_PROP_BIT_WRITE_NR)) {
        chr = candidate;
        break;
      }
    }

    if (chr == nullptr) {
      ESP_LOGW(
          TAG,
          "No writable characteristic found in command service %s",
          uuid_str(this->command_service_uuid_).c_str());
      return false;
    }
  }

  this->command_handle_ = chr->handle;
  if (chr->properties & ESP_GATT_CHAR_PROP_BIT_WRITE) {
    this->command_write_type_ = ESP_GATT_WRITE_TYPE_RSP;
  } else {
    this->command_write_type_ = ESP_GATT_WRITE_TYPE_NO_RSP;
  }

  ESP_LOGI(
      TAG,
      "Command characteristic ready, uuid=%s handle=0x%04X write_type=%s",
      uuid_str(chr->uuid).c_str(),
      this->command_handle_,
      this->command_write_type_ == ESP_GATT_WRITE_TYPE_RSP
          ? "response"
          : "no_response");
  return true;
}

bool AuraA50Pro::send_command_(uint8_t property_id, const uint8_t *payload, size_t payload_length) {
  if (this->node_state != esp32_ble_tracker::ClientState::ESTABLISHED) {
    ESP_LOGW(TAG, "Cannot send command, BLE client is not connected");
    return false;
  }

  if (this->command_handle_ == 0 && !this->resolve_command_characteristic_())
    return false;

  if (payload_length == 0 || payload_length > 0xFF) {
    ESP_LOGE(TAG, "Invalid command payload length: %zu", payload_length);
    return false;
  }

  std::vector<uint8_t> frame(6 + payload_length);
  frame[0] = 0xAA;
  frame[1] = static_cast<uint8_t>(payload_length);
  frame[2] = 0x00;
  frame[3] = 0x02;
  frame[4] = property_id;
  for (size_t i = 0; i < payload_length; i++)
    frame[5 + i] = payload[i];
  frame[5 + payload_length] =
      this->command_checksum_(frame.data(), frame.size());

  ESP_LOGD(
      TAG,
      "TX: %s",
      hex_str(frame.data(), frame.size()).c_str());

  esp_err_t err = esp_ble_gattc_write_char(
      this->parent()->get_gattc_if(),
      this->parent()->get_conn_id(),
      this->command_handle_,
      frame.size(),
      frame.data(),
      this->command_write_type_,
      ESP_GATT_AUTH_REQ_NONE);

  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Error writing command: %s", esp_err_to_name(err));
    return false;
  }

  return true;
}

bool AuraA50Pro::send_command_(uint8_t property_id, uint8_t property_value) {
  return this->send_command_(property_id, &property_value, 1);
}

bool AuraA50Pro::set_source(uint8_t source) {
  if (strcmp(this->source_type_to_string_(source), "unknown") == 0) {
    ESP_LOGW(TAG, "Invalid source value: 0x%02X", source);
    return false;
  }

  ESP_LOGI(TAG, "Sending source command: 0x%02X = %s", source,
           this->source_type_to_string_(source));
  return this->send_command_(e_source, source);
}

bool AuraA50Pro::set_source(const std::string &source) {
  static const struct {
    const char *name;
    uint8_t value;
  } kSources[] = {
      {"Optical", e_source_opt},   {"Bluetooth", e_source_bluetooth},
      {"AUX", e_source_aux},       {"USB", e_source_usb},
      {"eARC", e_source_eARC},
  };
  for (const auto &s : kSources) {
    if (source == s.name)
      return this->set_source(s.value);
  }
  ESP_LOGW(TAG, "Unknown source name: %s", source.c_str());
  return false;
}

void AuraSourceSelect::control(const std::string &value) {
  // Lo stato del select si aggiorna solo quando la cassa conferma la sorgente.
  this->parent_->set_source(value);
}

bool AuraA50Pro::send_power_command_(bool power) {
  ESP_LOGI(TAG, "Sending power command: %s", power ? "ON" : "OFF");
  return this->send_command_(e_power, power ? 0x01 : 0x00);
}

bool AuraA50Pro::send_volume_command_(float volume) {
  const float clamped_volume = clamp(volume, 0.0f, 1.0f);
  const auto volume_percent =
      static_cast<uint8_t>((clamped_volume * 100.0f) + 0.5f);

  ESP_LOGI(TAG, "Sending volume command: %u", volume_percent);
  return this->send_command_(e_volume, volume_percent);
}

bool AuraA50Pro::send_mute_command_(bool muted) {
  ESP_LOGI(TAG, "Sending mute command: %s", muted ? "MUTE" : "UNMUTE");
  return this->send_command_(e_mute, muted ? 0x00 : 0x01);
}

bool AuraA50Pro::send_playback_command_(bool playing) {
  const uint8_t payload[2] = {
      0x02,
      playing ? e_playback_playing : e_playback_idle,
  };

  ESP_LOGI(TAG, "Sending playback command: %s", playing ? "PLAYING" : "IDLE");
  return this->send_command_(e_playback_state, payload, sizeof(payload));
}

uint8_t AuraA50Pro::command_checksum_(const uint8_t *frame, size_t length) const {
  uint8_t checksum = 0xAA;
  for (size_t i = 2; i + 1 < length; i++)
    checksum += frame[i];
  return checksum;
}

void AuraA50Pro::publish_source_(const std::string &source_type) {
  this->source_type_ = source_type;
  if (this->source_sensor_ != nullptr)
    this->source_sensor_->publish_state(this->source_type_);
  if (this->source_select_ != nullptr && this->source_type_ != "unknown")
    this->source_select_->publish_state(this->source_type_);
  ESP_LOGI(TAG, "Source type: %s", this->source_type_.c_str());
  this->publish_state();
}

void AuraA50Pro::publish_source_(uint8_t source_type) {
  const char *source_type_text = this->source_type_to_string_(source_type);
  ESP_LOGI(TAG, "Source type 0x%02X = %s", source_type, source_type_text);
  this->publish_source_(source_type_text);
}

const char *AuraA50Pro::source_type_to_string_(uint8_t source_type) const {
  switch (source_type) {
    case e_source_bluetooth:
      return "Bluetooth";
    case e_source_eARC:
      return "eARC";
    case e_source_opt:
      return "Optical";
    case e_source_aux:
      return "AUX";
    case e_source_usb:
      return "USB";
    default:
      return "unknown";
  }
}

}  // namespace aura_a50_pro
}  // namespace esphome
