#include "esp_log.h"
#include <vector>
#include "led/Led.h"
#include "tasks/Queue.h"
#include "messages/LedMessage.h"
#include "tasks/LedConsumerTask.h"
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

    static Led pumpOne(GPIO_NUM_3);
    static Led pumpTwo(GPIO_NUM_4);
    static Queue<LedMessage> pumpOneCommandQueue(8);
    static Queue<LedMessage> pumpTwoCommandQueue(8);
    if(!pumpOneCommandQueue.isValid() || !pumpTwoCommandQueue.isValid()) {
      ESP_LOGE("main", "Failed to create queue - halting startup");
      return;
    }

    static LedConsumerTask pumpOneConsumer(pumpOneCommandQueue, pumpOne);
    static LedConsumerTask pumpTwoConsumer(pumpTwoCommandQueue, pumpTwo);
    static LedCommandDispatcher pumpOneDispatcher(pumpOneCommandQueue);
    static LedCommandDispatcher pumpTwoDispatcher(pumpTwoCommandQueue);

    static LedBluetoothService pumpOneBluetoothService(pumpOneDispatcher, LED1_COMMAND_UUID, LED1_STATUS_UUID);
    static LedBluetoothService pumpTwoBluetoothService(pumpTwoDispatcher, LED2_COMMAND_UUID, LED2_STATUS_UUID);

    std::vector<IBluetoothService*> bleServices;
    bleServices.push_back(&pumpOneBluetoothService);
    bleServices.push_back(&pumpTwoBluetoothService);

    static BluetoothDeviceIdentity bluetoothDeviceIdentity;
    static BluetoothPeripheral bluetoothPeripheral(bluetoothDeviceIdentity, bleServices);

    pumpOneConsumer.addObserver(&pumpOneBluetoothService);
    pumpTwoConsumer.addObserver(&pumpTwoBluetoothService);

    bluetoothPeripheral.setConnectionStateHandler([](BluetoothConnectionState state) {
      switch (state) {
          case BluetoothConnectionState::ADVERTISING: ESP_LOGI(TAG, "BLE Advertising"); break;
          case BluetoothConnectionState::CONNECTED_UNENCRYPTED: ESP_LOGI(TAG, "BLE Connected (unencrypted)"); break;
          case BluetoothConnectionState::ENCRYPTED: ESP_LOGI(TAG, "BLE Encrypted/Bonded"); break;
          case BluetoothConnectionState::DISCONNECTED: ESP_LOGI(TAG, "BLE Disconnected"); break;
        }
      }
    );

    if(!pumpOneConsumer.start("LedController", 4096, tskIDLE_PRIORITY + 1)) {
      ESP_LOGE(TAG, "Failed to start pumpOne consumer - halting startup");
      return;
    }
    if(!pumpTwoConsumer.start("LedController", 4096, tskIDLE_PRIORITY + 1)) {
      ESP_LOGE(TAG, "Failed to start pumpTwo consumer - halting startup");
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
