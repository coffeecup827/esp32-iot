#include "dispatcher/LedCommandDispatcher.h"
#include "esp_log.h"

LedCommandDispatcher::LedCommandDispatcher(Queue<LedMessage>& queue, LedCalibrationGate& calibrationGate)
  : ledCommandQueue(queue), calibrationGate(calibrationGate) {
};

bool LedCommandDispatcher::dispatch(LedBluetoothCommand& command) {

  std::lock_guard<std::mutex> lock(calibrationGate.mutex);

  if (calibrationGate.active && (command == LedBluetoothCommand::TURN_ON || command == LedBluetoothCommand::CALIBRATE)) {
    ESP_LOGI("LedCommandDispatcher", "Request ignored during calibration: %d", static_cast<int>(command));
    return true;
  }

  if (calibrationGate.active && command == LedBluetoothCommand::TURN_OFF && calibrationGate.pendingStops > 0) {
    ESP_LOGI("LedCommandDispatcher", "TURN_OFF coalesced during calibration, stop already queued");
    return true;
  }

  if (command != LedBluetoothCommand::TURN_OFF && ledCommandQueue.availableSpaces() <= 1) {
    return false;
  }

  LedMessage message {
    .sequenceNumber = sequenceNumber++,
    .bluetoothCommand = command,
  };

  bool sent = ledCommandQueue.send(message, 0);
  if (sent && command == LedBluetoothCommand::TURN_OFF) {
    calibrationGate.pendingStops++;
  }
  return sent;
};
