#include "ble/LedBluetoothService.h"
#include "esp_log.h"

namespace {
  constexpr const char* TAG = "LedBluetoothService";
}

LedBluetoothService::LedBluetoothService(IDispatcher<LedBluetoothCommand>& ledCommandDispatcher, const char* ledCommandUuid, const char* ledStatusUuid)
  : ledCommandDispatcher(ledCommandDispatcher), ledCommandUuid(ledCommandUuid), ledStatusUuid(ledStatusUuid) {
}

bool LedBluetoothService::registerWith(NimBLEService* bleService) {
  ledCommandCharacteristic = bleService->createCharacteristic(
    ledCommandUuid,
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC
  );
  ledStatusCharacteristic = bleService->createCharacteristic(
    ledStatusUuid,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY
  );

  if(!ledCommandCharacteristic || !ledStatusCharacteristic) {
    return false;
  }

  ledCommandCharacteristic->setCallbacks(this);
  ledStatusCharacteristic->setValue(static_cast<uint8_t>(0));

  return true;
}

void LedBluetoothService::onLedStateChanged(LedStatus state) {
  if(!ledStatusCharacteristic) {
    ESP_LOGE(TAG, "LED state changed before status characteristic registered");
    return;
  }
  ledStatusCharacteristic->setValue(static_cast<uint8_t>(state));
  ledStatusCharacteristic->notify();
}

void LedBluetoothService::onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo&) {
  if(characteristic == ledCommandCharacteristic) {
    const std::string bleInput = characteristic->getValue();

    if(bleInput.size() != 1) {
      ESP_LOGE(TAG, "Invalid LED BLE Command");
      return;
    }

    LedBluetoothCommand ledCommand {};
    switch (static_cast<uint8_t>(bleInput[0])) {
      case 0x00: ledCommand = LedBluetoothCommand::TURN_OFF; break;
      case 0x01: ledCommand = LedBluetoothCommand::TURN_ON;  break;
      case 0x02: ledCommand = LedBluetoothCommand::CALIBRATE; break;
      default:
        ESP_LOGE(TAG, "Invalid LED command byte: 0x%02x", static_cast<uint8_t>(bleInput[0]));
        return;
    }

    if(!ledCommandDispatcher.dispatch(ledCommand)) {
      ESP_LOGE(TAG, "Failed To Dispatch LED BLE Command");
      return;
    }
  }
}
