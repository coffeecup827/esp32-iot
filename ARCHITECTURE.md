# Firmware Architecture

See [README.md](README.md) for build, flash, and usage instructions.

## Topology

`app_main` (in `src/main.cpp`) constructs the long-lived channel objects (drivers, queues, consumer tasks, dispatchers, BLE services) and the `BluetoothPeripheral` as `static` locals, giving each the lifetime of the program. The `std::vector<IBluetoothService*>` that collects the two services is a plain local; it is copied by value into the `BluetoothPeripheral` constructor. Two independent LED channels are composed from the same set of abstractions:

```
BLE Write (encrypted)
       |
       v
LedBluetoothService::onWrite
  (validates 1-byte payload: 0x00 / 0x01 / 0x02)
       |
       v
LedCommandDispatcher::dispatch
  (per-channel LedCalibrationGate: checks active / pendingStops,
   reserves stop slot, wraps command in LedMessage with sequence number)
       |
       v
Queue<LedMessage>  (bounded FIFO, total depth 9: 8 normal + 1 reserved stop)
       |
       v
LedConsumerTask::run  (FreeRTOS task, monotonic esp_timer_get_time deadline)
  (GPIO turnOn / turnOff -> gpio_set_level;
   publishes OFF / ON / CALIBRATING to observers)
       |
       v
ILedStateObserver::onLedStateChanged(LedStatus)
  (LedBluetoothService updates its own status characteristic + notify)
```

Each channel owns exactly one of each:

| Component | LED 1 | LED 2 |
|-----------|-------|-------|
| `Led` driver | GPIO 3 | GPIO 4 |
| `Queue<LedMessage>` | depth 9 (8 normal + 1 reserved stop) | depth 9 (8 normal + 1 reserved stop) |
| `LedCalibrationGate` | per-channel (mutex, active, pendingStops) | per-channel (mutex, active, pendingStops) |
| `LedConsumerTask` | "LedController", 4096 stack, IDLE+1 | same |
| `LedCommandDispatcher` | -> LED 1 queue, LED 1 gate | -> LED 2 queue, LED 2 gate |
| `LedBluetoothService` | UUIDs `...d0a5` / `...d0a6` | UUIDs `...d0a9` / `...d0aa` |

Both `LedBluetoothService` instances are registered into a **single** GATT service (`303e4d0a-820b-439b-9db4-83a1a63bd0a4`) by `BluetoothPeripheral::start`, which iterates the `std::vector<IBluetoothService*>` and calls `registerWith` on each.

## GATT Contract

**Service UUID:** `303e4d0a-820b-439b-9db4-83a1a63bd0a4`

| Characteristic | UUID | Properties | Value |
|---|---|---|---|
| LED 1 Command | `303e4d0a-820b-439b-9db4-83a1a63bd0a5` | `WRITE \| WRITE_ENC` | 1 byte: `0x00` off, `0x01` on, `0x02` calibrate |
| LED 1 Status | `303e4d0a-820b-439b-9db4-83a1a63bd0a6` | `READ \| READ_ENC \| NOTIFY` | 1 byte: `0x00` off, `0x01` on, `0x02` calibrating (GPIO on) |
| LED 2 Command | `303e4d0a-820b-439b-9db4-83a1a63bd0a9` | `WRITE \| WRITE_ENC` | 1 byte: `0x00` off, `0x01` on, `0x02` calibrate |
| LED 2 Status | `303e4d0a-820b-439b-9db4-83a1a63bd0aa` | `READ \| READ_ENC \| NOTIFY` | 1 byte: `0x00` off, `0x01` on, `0x02` calibrating (GPIO on) |
| Device Name | `303e4d0a-820b-439b-9db4-83a1a63bd0a8` | `WRITE \| WRITE_ENC \| READ \| READ_ENC` | Printable ASCII string |
| Device ID | `303e4d0a-820b-439b-9db4-83a1a63bd0a7` | `READ \| READ_ENC` | 12-hex-char string |

- All LED command writes and status reads require an **encrypted** connection.
- Status characteristics are initialised to `0x00` (off) at registration.
- The firmware updates the status and attempts notification after the consumer task has completed the GPIO operation.

### Compatibility note

The original UUID pair (`...d0a5` / `...d0a6`) now refers **solely to LED 1**. Clients that previously used that pair to control a single LED continue to work unchanged; clients that need LED 2 must use the new `...d0a9` / `...d0aa` pair.

## Write Semantics & Error Handling

- A successful BLE write acknowledgment (ATT write) means the peripheral received the bytes; it does **not** confirm the command was queued or executed. There is no ATT-level execution guarantee.
- `LedBluetoothService::onWrite` rejects payloads that are not exactly 1 byte or whose value is not `0x00`/`0x01`/`0x02`. Invalid bytes are logged (`ESP_LOGE`) and the command is **not** dispatched.
- `LedCommandDispatcher::dispatch` acquires the per-channel `LedCalibrationGate` mutex, which serialises gate inspection and queue admission for that channel. Under the mutex:
  - If calibration is **active** and the command is `0x01` (ON) or `0x02` (CALIBRATE), the request is logged and ignored (not queued).
  - If calibration is **active** and the command is `0x00` (OFF) but a stop is already pending (`pendingStops > 0`), the duplicate OFF is coalesced (logged, not re-queued).
  - For non-OFF commands, the dispatcher checks that at least 2 slots are available (1 for the new message + 1 reserved stop slot). If not, the send fails and the command is dropped.
  - For OFF commands, the reserved slot remains available when the queue contains only non-OFF commands; if an OFF is already pending during calibration, additional OFF requests are coalesced. A queue can still fill with OFF commands outside calibration. `pendingStops` is incremented on successful send.
- The consumer task also guards against already-queued ON/CALIBRATE: if `calibrationGate.active` is true when the message is dequeued, the command is logged and ignored (the GPIO is not re-driven).
- **When the consumer processes OFF, it cancels calibration.** The consumer turns the LED off, clears `active` and the deadline, and publishes `LedStatus::OFF`.
- The consumer task calls `Led::turnOn`/`turnOff`, which invoke `gpio_set_level` under `ESP_ERROR_CHECK`. A GPIO API error triggers a **fatal abort** before the internal state flag is updated; the firmware state is simply not updated after such an error.
- LED state is the firmware's **commanded GPIO output state**, not a measurement of physical light.
- All live LED command producers must submit through the channel's `LedCommandDispatcher`, not write directly to its queue, because direct queue writes bypass calibration admission, reserved-slot enforcement, and pending-stop accounting. The legacy `LedBlinkPublisherTask` is not wired in `app_main` and must be adapted before use.

### Calibration Timing & Synchronisation

- The per-channel `LedCalibrationGate` mutex serialises gate state changes and queue admission between the dispatcher (BLE context) and the consumer task. The consumer task **owns** the monotonic deadline (`calibrationDeadlineUs`); the dispatcher reads `active` and reads/writes `pendingStops` under the same mutex, but does not write `active`.
- Status notifications (`publishStatus`) are issued **outside** the mutex to avoid holding the lock during observer callbacks.
- The deadline is set to `esp_timer_get_time() + 10 000 000` (10 s) **after** `turnOn` succeeds. The consumer checks the deadline **before** the timed queue wait and **after** the wait returns. The remaining time is rounded up to whole FreeRTOS ticks (`(remaining * configTICK_RATE_HZ + 999999) / 1000000`), and the monotonic clock is re-checked after the wait to catch any overshoot. The task never blocks for a fixed 10 s; it sleeps only for the remaining interval.
- Scheduler preemption, notification delivery latency, and FreeRTOS tick granularity can add latency beyond the nominal 10 s. A **100 ms tolerance** is a hardware validation target, not a hard real-time guarantee.
- **Already-on case:** if the LED is already on when `0x02` (CALIBRATE) is received, the 10-second timer starts from the calibration start without an off/on pulse.
- **BLE disconnect:** a BLE disconnect does not cancel an in-progress calibration. The consumer task continues independently and the LED turns off at the deadline.

## Startup Failure Modes

In `app_main`, startup is gated in order:

1. NVS flash init (erase + re-init on no free pages or newer version found).
2. Queue creation - if either `Queue<LedMessage>` reports invalid, startup halts (BLE never starts).
3. Consumer task start - if either `LedConsumerTask::start` fails, startup halts (BLE never starts).
4. `BluetoothPeripheral::start` - if this fails, firmware logs the error and continues; BLE may be partially initialized.

## Observer Pattern

Each `LedConsumerTask` holds a `std::vector<ILedStateObserver*>`. After the GPIO operation completes, the task iterates its observers and calls `onLedStateChanged(LedStatus)` with one of the enum values `LedStatus::OFF`, `LedStatus::ON`, or `LedStatus::CALIBRATING`. In the current wiring each task has exactly one observer: its own `LedBluetoothService`. That service maps the enum to the corresponding 1-byte status value (`0x00`, `0x01`, `0x02`) and updates **only its own** status characteristic value, then attempts a notification. The two channels never cross-notify.

## Design Intent

The dispatcher, BLE service, and observer interfaces are generic over the LED channel. No component carries an LED identifier; control logic is not duplicated. To add a third LED:

1. Instantiate a new `Led` on a free GPIO pin.
2. Create a new `Queue<LedMessage>` (bounded FIFO, depth 9).
3. Create a new `LedCalibrationGate` for the channel.
4. Create a new `LedConsumerTask` bound to that queue, driver, and gate.
5. Create a new `LedCommandDispatcher` bound to that queue and gate.
6. Create a new `LedBluetoothService` with two **unique** UUIDs, bound to that dispatcher.
7. Register the service in the `bleServices` vector and add the observer to the consumer task.

No changes to existing components are required.

## Build Configuration

The `sdkconfig.esp32-c3-devkitm-1` sets `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` (4 MB flash size) to match the PlatformIO board definition for `esp32-c3-devkitm-1`, which also specifies 4 MB flash. The partition table remains the default single-app layout (`partitions_singleapp.csv`); no custom partition changes are required.

The 4 MB flash size in sdkconfig is a build-time setting that tells the toolchain how much flash to assume when generating the binary and partition table. This setting itself does not verify physical flash capacity. The actual board must have at least 4 MB of flash for the firmware to function correctly; if the physical flash is smaller, the build will appear to succeed but the mismatch can cause boot or runtime failures.

## Host Tests

The host unit-test harness (`test/host/`) compiles the dispatcher, BLE service, consumer task, and queue logic against mock NimBLE, FreeRTOS, and `esp_timer` headers, with a mocked LED driver and a controllable test clock. These tests validate command validation, queue isolation, dispatch success/failure, calibration state-machine transitions, deadline expiry, stop coalescing, reserved-slot behaviour, and status notification logic. They **do not** measure physical GPIO timing, establish real BLE radio behaviour, or verify NimBLE stack timing; hardware testing is required for those aspects.
