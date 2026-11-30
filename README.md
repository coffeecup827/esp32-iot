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

- **Command (write):** exactly **1 byte** - `0x00` = stop/off, `0x01` = start/on, `0x02` = calibrate. Any other length or value is rejected and logged.
- **Status (read / notify):** exactly **1 byte** - `0x00` = off, `0x01` = on, `0x02` = calibrating (LED commanded on). This reflects the firmware's commanded GPIO output state, not a measurement of physical light.
- **Notifications:** the status characteristic sends a notification when calibration starts (status → `0x02`) and when it ends or is stopped (status → `0x00`). Clients must handle the new `0x02` status value.

### Security & Usage

- Command writes require **encryption** (`WRITE_ENC`).
- Status reads require **encryption** (`READ_ENC`).
- Subscribe to status **notifications** separately to receive real-time state changes.
- **Read the status characteristic** for the authoritative current firmware state.

### Write Semantics

A successful BLE write acknowledgment does **not** confirm execution. Invalid command bytes (wrong length, value other than `0x00`/`0x01`/`0x02`) and full command queues are logged by the firmware and the command is dropped. The status characteristic (updated by the consumer-task callback after the GPIO operation) is the source of truth.

### Per-LED Calibration

Each LED supports an independent calibration mode triggered by writing `0x02` to its command characteristic.

- **Duration:** calibration uses a monotonic 10-second deadline (based on `esp_timer_get_time()`) and then automatically turns the LED off.
- **Independence:** calibration operates independently per LED. A BLE disconnect does not cancel an in-progress calibration; the consumer task continues and the LED turns off at the deadline.
- **Starting while already on:** if the LED is already on when `0x02` is received, the 10-second timer starts from the calibration start without an off/on pulse.
- **During calibration:** `0x01` (ON) and `0x02` (CALIBRATE) requests are ignored and logged. `0x00` (OFF) requests cancellation; the consumer task turns the LED off when it processes the request.
- **Reserved stop queue slot:** the command queue reserves one slot that is unavailable to ON/CALIBRATE commands, leaving room for an OFF command when the queue contains only ON/CALIBRATE commands. Duplicate stop commands during calibration are coalesced when a stop is already pending. Outside of calibration, queues can still become full of stop commands, so an enqueued or executed stop is not guaranteed by a BLE write acknowledgment.
- **Timing caveat:** the 100 ms tolerance around the 10-second deadline is a target that requires hardware verification under load; it is not a guarantee.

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
# LED control tests
mkdir -p .pio && g++ -std=c++20 -pthread -Itest/host/mocks -Iinclude src/dispatcher/LedCommandDispatcher.cpp src/ble/LedBluetoothService.cpp test/host/test_led_control.cpp -o .pio/led-control-host-test && .pio/led-control-host-test

# LED calibration tests
mkdir -p .pio && g++ -std=c++20 -pthread -Itest/host/mocks -Iinclude src/dispatcher/LedCommandDispatcher.cpp src/ble/LedBluetoothService.cpp src/tasks/LedConsumerTask.cpp test/host/test_led_calibration.cpp -o .pio/led-calibration-host-test && .pio/led-calibration-host-test
```

These tests exercise the dispatcher, BLE service registration, command validation, queue isolation, status notification logic, and per-LED calibration state machine on the host. The host tests simulate the clock (via a test clock variable) rather than real timing or GPIO; **hardware verification is necessary** to confirm real BLE connectivity, actual GPIO behaviour, and timing under load.

## Further Reading

See [ARCHITECTURE.md](ARCHITECTURE.md) for task/queue topology, BLE peripheral details, and design rationale.
