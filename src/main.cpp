#include "esp_log.h"
#include <vector>
#include "led/Led.h"
#include "tasks/Queue.h"
#include "messages/LedMessage.h"
#include "tasks/LedConsumerTask.h"
#include "tasks/LedCalibrationGate.h"
#include "nvs_flash.h"
#include "dispatcher/LedCommandDispatcher.h"
#include "ble/BluetoothDeviceIdentity.h"
#include "ble/BluetoothPeripheral.h"
#include "ble/LedBluetoothService.h"

namespace {
  constexpr const char* TAG = "Main";
  constexpr const char* LED1_COMMAND_UUID = "303e4d0a-820b-439b-9db4-83a1a63bd0a5";
  constexpr const char* LED1_STATUS_UUID = "303e4d0a-820b-439b-9db4-83a1a63bd0a6";
  constexpr const char* LED2_COMMAND_UUID = "303e4d0a-820b-439b-9db4-83a1a63bd0a9";
  constexpr const char* LED2_STATUS_UUID = "303e4d0a-820b-439b-9db4-83a1a63bd0aa";
}

extern "C" {
  void app_main() {
    esp_err_t nvsInitResult = nvs_flash_init();
    if(nvsInitResult == ESP_ERR_NVS_NO_FREE_PAGES || nvsInitResult == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      nvsInitResult = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvsInitResult);

    static Led ledOne(GPIO_NUM_3);
    static Led ledTwo(GPIO_NUM_4);
    static Queue<LedMessage> ledOneCommandQueue(9);
    static Queue<LedMessage> ledTwoCommandQueue(9);
    static LedCalibrationGate ledOneCalibrationGate;
    static LedCalibrationGate ledTwoCalibrationGate;
    if(!ledOneCommandQueue.isValid() || !ledTwoCommandQueue.isValid()) {
      ESP_LOGE("main", "Failed to create queue - halting startup");
      return;
    }

    static LedConsumerTask ledOneConsumer(ledOneCommandQueue, ledOne, ledOneCalibrationGate);
    static LedConsumerTask ledTwoConsumer(ledTwoCommandQueue, ledTwo, ledTwoCalibrationGate);
    static LedCommandDispatcher ledOneDispatcher(ledOneCommandQueue, ledOneCalibrationGate);
    static LedCommandDispatcher ledTwoDispatcher(ledTwoCommandQueue, ledTwoCalibrationGate);

    static LedBluetoothService ledOneBluetoothService(ledOneDispatcher, LED1_COMMAND_UUID, LED1_STATUS_UUID);
    static LedBluetoothService ledTwoBluetoothService(ledTwoDispatcher, LED2_COMMAND_UUID, LED2_STATUS_UUID);

    std::vector<IBluetoothService*> bleServices;
    bleServices.push_back(&ledOneBluetoothService);
    bleServices.push_back(&ledTwoBluetoothService);

    static BluetoothDeviceIdentity bluetoothDeviceIdentity;
    static BluetoothPeripheral bluetoothPeripheral(bluetoothDeviceIdentity, bleServices);

    ledOneConsumer.addObserver(&ledOneBluetoothService);
    ledTwoConsumer.addObserver(&ledTwoBluetoothService);

    bluetoothPeripheral.setConnectionStateHandler([](BluetoothConnectionState state) {
      switch (state) {
          case BluetoothConnectionState::ADVERTISING: ESP_LOGI(TAG, "BLE Advertising"); break;
          case BluetoothConnectionState::CONNECTED_UNENCRYPTED: ESP_LOGI(TAG, "BLE Connected (unencrypted)"); break;
          case BluetoothConnectionState::ENCRYPTED: ESP_LOGI(TAG, "BLE Encrypted/Bonded"); break;
          case BluetoothConnectionState::DISCONNECTED: ESP_LOGI(TAG, "BLE Disconnected"); break;
        }
      }
    );

    if(!ledOneConsumer.start("LedController", 4096, tskIDLE_PRIORITY + 1)) {
      ESP_LOGE(TAG, "Failed to start ledOne consumer - halting startup");
      return;
    }
    if(!ledTwoConsumer.start("LedController", 4096, tskIDLE_PRIORITY + 1)) {
      ESP_LOGE(TAG, "Failed to start ledTwo consumer - halting startup");
      return;
    }

    if(!bluetoothPeripheral.start()) {
      ESP_LOGE(TAG, "BLE failed to start (continuing without BLE)");
    }

    ESP_LOGI(TAG, "BLE Ready: id=%s name=%s",
      bluetoothDeviceIdentity.getDeviceId().c_str(),
      bluetoothDeviceIdentity.getDeviceName().c_str()
    );
  }
}
