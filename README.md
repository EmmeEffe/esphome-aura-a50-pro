# ESPHome ULTIMEA Aura A50 Pro

ESPHome external component for controlling and monitoring the **ULTIMEA Aura A50 Pro** soundbar over Bluetooth Low Energy (BLE).

The component exposes the soundbar to Home Assistant as a `media_player` and can optionally expose the currently selected input source as a separate `text_sensor`.

> [!NOTE]
> This is an unofficial community project and is not affiliated with or endorsed by ULTIMEA.

## Requirements

* ESPHome
* ESP32 with Bluetooth Low Energy support
* ULTIMEA Aura A50 Pro
* `esp32_ble_tracker`
* `ble_client`

The component has been developed and tested with ESPHome 2025.12.x.

## Installation

### GitHub

Add this repository as an ESPHome external component:

```yaml
external_components:
  - source: github://EmmeEffe/esphome-aura-a50-pro@main
    components:
      - aura_a50_pro
```

The expanded Git syntax is also supported:

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/EmmeEffe/esphome-aura-a50-pro
      ref: main
    components:
      - aura_a50_pro
```

### Local development

When working from a cloned copy of this repository:

```yaml
external_components:
  - source:
      type: local
      path: ./components
```

## Example

```yaml
esp32_ble_tracker:

ble_client:
  - mac_address: F8:1B:DA:BA:15:C9
    id: aura_ble

external_components:
  - source: github://EmmeEffe/esphome-aura-a50-pro@main
    components:
      - aura_a50_pro

aura_a50_pro:
  ble_client_id: aura_ble

  name: "Aura A50 Pro"

  service_uuid: "27758daa-bf3a-4ac6-bee5-6259ccb7c9b7"
  characteristic_uuid: "27758d22-bf3a-4ac6-bee5-6259ccb7c9b7"

  command_service_uuid: "27758daa-bf3a-4ac6-bee5-6259ccb7c9b7"
  command_characteristic_uuid: "27758d11-bf3a-4ac6-bee5-6259ccb7c9b7"

  source:
    name: "Aura A50 Pro Source"
```

The repository also includes `example.yaml`, configured for local development using:

```yaml
path: ./components
```

### Command characteristic discovery

If `command_characteristic_uuid` is omitted, the component attempts to use the first writable characteristic found inside `command_service_uuid`.

For a known device configuration, explicitly specifying the command characteristic is recommended:

```yaml
aura_a50_pro:
  command_characteristic_uuid: "27758d11-bf3a-4ac6-bee5-6259ccb7c9b7"
```

## Home Assistant integration

The soundbar is exposed primarily as a Home Assistant `media_player`.

Currently supported state information includes:

* power state
* volume
* mute state
* playback state

The current input source can optionally be exposed as a separate `text_sensor`.

The input source can also be changed with an optional `select` (`source_select`), which writes property `0x02`:

```yaml
aura_a50_pro:
  # ...
  source_select:
    name: "Aura A50 Pro Source Select"
```

Options: `Optical`, `Bluetooth`, `AUX`, `USB`, `eARC`. The select state follows the source reported by the soundbar, so it updates only once the soundbar confirms the change. `set_source(uint8_t)` / `set_source(const std::string &)` are also available from lambdas.

Example entities:

```text
media_player.aura_a50_pro
text_sensor.aura_a50_pro_source
```

## Supported commands

The media player currently supports:

* `turn_on`
* `turn_off`
* `play`
* `pause`
* `stop`
* volume set
* volume up
* volume down
* mute
* unmute

Commands are transmitted over the BLE command characteristic.

## Protocol

The Aura A50 Pro uses a proprietary BLE protocol.

### Frame direction

Frames sent by the soundbar start with:

```text
0xBB
```

Commands sent to the soundbar start with:

```text
0xAA
```

### One-byte payload

```text
AA 01 00 02 PP VV CC
```

Where:

```text
AA    TX frame header
01    payload length
00    reserved / unknown
02    message type
PP    property ID
VV    property value
CC    checksum
```

### Two-byte payload

```text
AA 02 00 02 PP VV1 VV2 CC
```

### Checksum

The checksum is calculated as:

```text
checksum = 0xAA + sum(byte[2] ... byte[n-2])
```

using natural 8-bit overflow.

For example:

```text
AA 01 00 02 09 01 B6
```

has:

```text
0xAA + 0x00 + 0x02 + 0x09 + 0x01 = 0xB6
```

## Confirmed properties

The following mappings have been identified from BLE traffic and device testing:

| Property | Meaning        | Values                        |
| -------- | -------------- | ----------------------------- |
| `0x09`   | Power          | `0x00` off, `0x01` on         |
| `0x03`   | Volume         | `0..100`                      |
| `0x0A`   | Mute           | `0x00` muted, `0x01` unmuted  |
| `0x02`   | Input source   | See source table              |
| `0x17`   | Playback state | `02 01` playing, `02 02` idle |

### Input sources

| Value  | Source    |
| ------ | --------- |
| `0x01` | Optical   |
| `0x02` | Bluetooth |
| `0x03` | AUX       |
| `0x04` | USB       |
| `0x10` | eARC      |

## Example power commands

Power on:

```text
AA 01 00 02 09 01 B6
```

Power off:

```text
AA 01 00 02 09 00 B5
```

The corresponding status notifications are:

```text
BB 01 00 02 09 01 B6
BB 01 00 02 09 00 B5
```

## ESPHome 2025.12 source limitation

With ESPHome 2025.12, the soundbar input source is not exposed by this component as a native media player source attribute.

Configure:

```yaml
source:
  name: "Aura A50 Pro Source"
```

to expose it as a Home Assistant `text_sensor`.

## Compatibility

Currently tested with:

* ULTIMEA Aura A50 Pro
* ESP32
* ESPHome 2025.12.x

Other ULTIMEA soundbars may use a similar BLE protocol, but compatibility has not been verified.

If you test another model, please open an issue with:

* exact soundbar model
* BLE service UUIDs
* characteristic UUIDs
* observed notification frames

## Development status

This component is under active development and the proprietary BLE protocol is still being reverse engineered.

Known protocol mappings listed above have been experimentally identified, but additional commands and device variants may exist.
