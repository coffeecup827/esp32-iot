#include "tasks/LedConsumerTask.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <mutex>

namespace {
  constexpr const char* TAG = "LedConsumer";
  constexpr int64_t CALIBRATION_DURATION_US = 10000000;
}

LedConsumerTask::LedConsumerTask(Queue<LedMessage>& ledCommandQueue, ILed& ledDriver, LedCalibrationGate& calibrationGate)
  : ledCommandQueue(ledCommandQueue), ledDriver(ledDriver), calibrationGate(calibrationGate) {
}

void LedConsumerTask::addObserver(ILedStateObserver* observer) {
  observers.push_back(observer);
}

void LedConsumerTask::publishStatus(LedStatus status) {
  for (ILedStateObserver* observer : observers) {
    observer->onLedStateChanged(status);
  }
}

void LedConsumerTask::finishCalibration() {
  {
    std::lock_guard<std::mutex> lock(calibrationGate.mutex);
    ledDriver.turnOff();
    calibrationGate.active = false;
    calibrationDeadlineUs = 0;
  }
  publishStatus(LedStatus::OFF);
}

void LedConsumerTask::run() {
  while (true) {
    processNext();
  }
}

void LedConsumerTask::processNext() {
  if (calibrationDeadlineUs != 0 && esp_timer_get_time() >= calibrationDeadlineUs) {
    finishCalibration();
  }

  TickType_t waitTicks = portMAX_DELAY;
  if (calibrationDeadlineUs != 0) {
    int64_t remaining = calibrationDeadlineUs - esp_timer_get_time();
    if (remaining <= 0) {
      finishCalibration();
      return;
    }
    waitTicks = static_cast<TickType_t>((remaining * configTICK_RATE_HZ + 999999) / 1000000);
    if (waitTicks == 0) {
      waitTicks = 1;
    }
  }

  LedMessage msg{};
  bool received = ledCommandQueue.receive(msg, waitTicks);

  if (calibrationDeadlineUs != 0 && esp_timer_get_time() >= calibrationDeadlineUs) {
    finishCalibration();
  }

  if (!received) {
    return;
  }

  if (msg.bluetoothCommand == LedBluetoothCommand::TURN_OFF) {
    std::lock_guard<std::mutex> lock(calibrationGate.mutex);
    if (calibrationGate.pendingStops > 0) {
      calibrationGate.pendingStops--;
    }
  }

  switch (msg.bluetoothCommand) {
    case LedBluetoothCommand::TURN_ON:
    case LedBluetoothCommand::CALIBRATE: {
      {
        std::lock_guard<std::mutex> lock(calibrationGate.mutex);
        if (calibrationGate.active) {
          ESP_LOGW(TAG, "Calibration already active, ignoring command #%lu",
            static_cast<unsigned long>(msg.sequenceNumber));
          return;
        }
        ledDriver.turnOn();
        if (msg.bluetoothCommand == LedBluetoothCommand::CALIBRATE) {
          calibrationGate.active = true;
          calibrationDeadlineUs = esp_timer_get_time() + CALIBRATION_DURATION_US;
        }
      }
      if (msg.bluetoothCommand == LedBluetoothCommand::CALIBRATE) {
        publishStatus(LedStatus::CALIBRATING);
      } else {
        publishStatus(LedStatus::ON);
      }
      break;
    }
    case LedBluetoothCommand::TURN_OFF: {
      {
        std::lock_guard<std::mutex> lock(calibrationGate.mutex);
        ledDriver.turnOff();
        calibrationGate.active = false;
        calibrationDeadlineUs = 0;
      }
      publishStatus(LedStatus::OFF);
      break;
    }
    default: {
      ESP_LOGE(TAG, "Unexpected command %d (seq #%lu)",
        static_cast<int>(msg.bluetoothCommand),
        static_cast<unsigned long>(msg.sequenceNumber));
      break;
    }
  }
}
