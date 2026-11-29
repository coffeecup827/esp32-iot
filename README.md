# ESP32-C3 LED Control Firmware

Firmware for the **ESP32-C3-DevKitM-1** (PlatformIO env `esp32-c3-devkitm-1`, ESP-IDF framework, NimBLE via `h2zero/esp-nimble-cpp`).

## Hardware

| Pin | Function | Power-on state |
|-----|----------|----------------|
| GPIO 3 | LED 1 | Off |
| GPIO 4 | LED 2 | Off |

Each LED is independently controlled through its own command queue and consumer task.

## BLE GATT Service

**Service UUID:** `303e4d0a-820b-439b-9db4-83a1a63bd0a4`

### Characteristic UUIDs

| LED | Command (Write) | Status (Read / Notify) |
|-----|-----------------|------------------------|
| LED 1 | `303e4d0a-820b-439b-9db4-83a1a63bd0a5` | `303e4d0a-820b-439b-9db4-83a1a63bd0a6` |
| LED 2 | `303e4d0a-820b-439b-9db4-83a1a63bd0a9` | `303e4d0a-820b-439b-9db4-83a1a63bd0aa` |

> **Note:** Existing clients that used the `...d0a5` / `...d0a6` pair now operate **LED 1 only**. Clients that need LED 2 must use the new `...d0a9` / `...d0aa` pair.

### Command / Status Values

- **Command (write):** exactly **1 byte** - `0x00` = off, `0x01` = on. Any other length or value is rejected and logged.
- **Status (read / notify):** exactly **1 byte** - `0x00` = off, `0x01` = on. This reflects the firmware's commanded GPIO output state, not a measurement of physical light.

### Security & Usage

- Command writes require **encryption** (`WRITE_ENC`).
- Status reads require **encryption** (`READ_ENC`).
- Subscribe to status **notifications** separately to receive real-time state changes.
- **Read the status characteristic** for the authoritative current firmware state.

### Write Semantics

A successful BLE write acknowledgment does **not** guarantee the command was queued or applied. Invalid command bytes (wrong length, value other than 0x00/0x01) and full command queues are logged by the firmware and the command is dropped. The status characteristic (updated by the consumer-task callback after the GPIO operation) is the source of truth.

## Build & Flash (PlatformIO)

This environment targets a board with 4 MB flash, matching its ESP-IDF sdkconfig. Check the physical flash capacity of your hardware before flashing; if it differs, adjust both the PlatformIO board flash size and the ESP-IDF `CONFIG_ESPTOOLPY_FLASHSIZE` setting accordingly.

```bash
# Build
pio run -e esp32-c3-devkitm-1

# Upload
pio run -e esp32-c3-devkitm-1 --target upload

# Serial monitor (115200 baud)
pio device monitor -e esp32-c3-devkitm-1
```

## Host Unit Tests

```bash
mkdir -p .pio && g++ -std=c++20 -Itest/host/mocks -Iinclude src/dispatcher/LedCommandDispatcher.cpp src/ble/LedBluetoothService.cpp test/host/test_led_control.cpp -o .pio/led-control-host-test && .pio/led-control-host-test
```

These tests exercise the dispatcher, BLE service registration, command validation, queue isolation, and status notification logic on the host. **Hardware testing is recommended** to verify real BLE connectivity and GPIO behaviour.

## Further Reading

See [ARCHITECTURE.md](ARCHITECTURE.md) for task/queue topology, BLE peripheral details, and design rationale.
