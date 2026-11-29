# Firmware Architecture

See [README.md](README.md) for build, flash, and usage instructions.

## Topology

`app_main` (in `src/main.cpp`) constructs the long-lived channel objects (drivers, queues, consumer tasks, dispatchers, BLE services) and the `BluetoothPeripheral` as `static` locals, giving each the lifetime of the program. The `std::vector<IBluetoothService*>` that collects the two services is a plain local; it is copied by value into the `BluetoothPeripheral` constructor. Two independent LED channels are composed from the same set of abstractions:

```
BLE Write (encrypted)
       |
       v
LedBluetoothService::onWrite
  (validates 1-byte payload: 0x00 / 0x01)
       |
       v
LedCommandDispatcher::dispatch
  (wraps command in LedMessage with sequence number)
       |
       v
Queue<LedMessage>  (bounded FIFO, depth 8)
       |
       v
LedConsumerTask::run  (FreeRTOS task, portMAX_DELAY receive)
  (calls Led::turnOn / Led::turnOff -> gpio_set_level)
       |
       v
ILedStateObserver::onLedStateChanged
  (LedBluetoothService updates its own status characteristic + notify)
```

Each channel owns exactly one of each:

| Component | LED 1 | LED 2 |
|-----------|-------|-------|
| `Led` driver | GPIO 3 | GPIO 4 |
| `Queue<LedMessage>` | depth 8 | depth 8 |
| `LedConsumerTask` | "LedController", 4096 stack, IDLE+1 | same |
| `LedCommandDispatcher` | -> LED 1 queue | -> LED 2 queue |
| `LedBluetoothService` | UUIDs `...d0a5` / `...d0a6` | UUIDs `...d0a9` / `...d0aa` |

Both `LedBluetoothService` instances are registered into a **single** GATT service (`303e4d0a-820b-439b-9db4-83a1a63bd0a4`) by `BluetoothPeripheral::start`, which iterates the `std::vector<IBluetoothService*>` and calls `registerWith` on each.

## GATT Contract

**Service UUID:** `303e4d0a-820b-439b-9db4-83a1a63bd0a4`

| Characteristic | UUID | Properties | Value |
|---|---|---|---|
| LED 1 Command | `303e4d0a-820b-439b-9db4-83a1a63bd0a5` | `WRITE \| WRITE_ENC` | 1 byte: `0x00` off, `0x01` on |
| LED 1 Status | `303e4d0a-820b-439b-9db4-83a1a63bd0a6` | `READ \| READ_ENC \| NOTIFY` | 1 byte: `0x00` off, `0x01` on |
| LED 2 Command | `303e4d0a-820b-439b-9db4-83a1a63bd0a9` | `WRITE \| WRITE_ENC` | 1 byte: `0x00` off, `0x01` on |
| LED 2 Status | `303e4d0a-820b-439b-9db4-83a1a63bd0aa` | `READ \| READ_ENC \| NOTIFY` | 1 byte: `0x00` off, `0x01` on |
| Device Name | `303e4d0a-820b-439b-9db4-83a1a63bd0a8` | `WRITE \| WRITE_ENC \| READ \| READ_ENC` | Printable ASCII string |
| Device ID | `303e4d0a-820b-439b-9db4-83a1a63bd0a7` | `READ \| READ_ENC` | 12-hex-char string |

- All LED command writes and status reads require an **encrypted** connection.
- Status characteristics are initialised to `0x00` (off) at registration.
- The firmware updates the status and attempts notification after the consumer task has completed the GPIO operation.

### Compatibility note

The original UUID pair (`...d0a5` / `...d0a6`) now refers **solely to LED 1**. Clients that previously used that pair to control a single LED continue to work unchanged; clients that need LED 2 must use the new `...d0a9` / `...d0aa` pair.

## Write Semantics & Error Handling

- A successful BLE write acknowledgment means the peripheral received the bytes; it does **not** confirm the command was queued or executed.
- `LedBluetoothService::onWrite` rejects payloads that are not exactly 1 byte or whose value is not `0x00`/`0x01`. The rejection is logged (`ESP_LOGE`) and the command is **not** dispatched.
- `LedCommandDispatcher::dispatch` calls `Queue::send` with zero timeout. If the queue is full the send fails, the failure is logged, and the command is dropped.
- The consumer task calls `Led::turnOn`/`turnOff`, which invoke `gpio_set_level` under `ESP_ERROR_CHECK`. A GPIO API error triggers a **fatal abort** before the internal state flag is updated; the firmware state is simply not updated after such an error.
- LED state is the firmware's **commanded GPIO output state**, not a measurement of physical light.

## Startup Failure Modes

In `app_main`, startup is gated in order:

1. NVS flash init (erase + re-init on no free pages or newer version found).
2. Queue creation - if either `Queue<LedMessage>` reports invalid, startup halts (BLE never starts).
3. Consumer task start - if either `LedConsumerTask::start` fails, startup halts (BLE never starts).
4. `BluetoothPeripheral::start` - if this fails, firmware logs the error and continues; BLE may be partially initialized.

## Observer Pattern

Each `LedConsumerTask` holds a `std::vector<ILedStateObserver*>`. After the GPIO operation completes, the task iterates its observers and calls `onLedStateChanged(ledDriver.isOn())`. In the current wiring each task has exactly one observer: its own `LedBluetoothService`. That service updates **only its own** status characteristic value and attempts a notification. The two channels never cross-notify.

## Design Intent

The dispatcher, BLE service, and observer interfaces are generic over the LED channel. No component carries an LED identifier; control logic is not duplicated. To add a third LED:

1. Instantiate a new `Led` on a free GPIO pin.
2. Create a new `Queue<LedMessage>` (bounded FIFO).
3. Create a new `LedConsumerTask` bound to that queue and driver.
4. Create a new `LedCommandDispatcher` bound to that queue.
5. Create a new `LedBluetoothService` with two **unique** UUIDs, bound to that dispatcher.
6. Register the service in the `bleServices` vector and add the observer to the consumer task.

No changes to existing components are required.

## Build Configuration

The `sdkconfig.esp32-c3-devkitm-1` sets `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` (4 MB flash size) to match the PlatformIO board definition for `esp32-c3-devkitm-1`, which also specifies 4 MB flash. The partition table remains the default single-app layout (`partitions_singleapp.csv`); no custom partition changes are required.

The 4 MB flash size in sdkconfig is a build-time setting that tells the toolchain how much flash to assume when generating the binary and partition table. This setting itself does not verify physical flash capacity. The actual board must have at least 4 MB of flash for the firmware to function correctly; if the physical flash is smaller, the build will appear to succeed but the mismatch can cause boot or runtime failures.

## Host Tests

The host unit-test harness (`test/host/`) compiles the dispatcher, BLE service, and queue logic against mock NimBLE and FreeRTOS queue headers. These tests validate command validation, queue isolation, dispatch success/failure, and status notification logic. They **do not** compile the GPIO driver, nor establish real BLE radio behaviour or NimBLE stack timing; hardware testing is required for those aspects.
