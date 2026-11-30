#pragma once
#include "IBluetoothService.h"
#include "NimBLEService.h"
#include "tasks/ILedStateObserver.h"
#include "dispatcher/IDispatcher.h"
#include "messages/LedBluetoothCommand.h"

class LedBluetoothService : public IBluetoothService,
  public NimBLECharacteristicCallbacks,
  public ILedStateObserver
{
  private:
    IDispatcher<LedBluetoothCommand>& ledCommandDispatcher;
    const char* const ledCommandUuid;
    const char* const ledStatusUuid;
    NimBLECharacteristic* ledCommandCharacteristic {nullptr};
    NimBLECharacteristic* ledStatusCharacteristic {nullptr};

  public:
    LedBluetoothService(IDispatcher<LedBluetoothCommand>& ledCommandDispatcher, const char* ledCommandUuid, const char* ledStatusUuid);
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& bleConnectionInfo) override;
    void onLedStateChanged(LedStatus state) override;
    bool registerWith(NimBLEService* service) override;
};
