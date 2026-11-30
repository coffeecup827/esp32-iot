#pragma once
#include "cstdint"
#include "IDispatcher.h"
#include "messages/LedMessage.h"
#include "tasks/LedCalibrationGate.h"
#include "tasks/Queue.h"

class LedCommandDispatcher : public IDispatcher<LedBluetoothCommand> {

  private:
    std::uint32_t sequenceNumber {0};
    Queue<LedMessage>& ledCommandQueue;
    LedCalibrationGate& calibrationGate;

  public:
    LedCommandDispatcher(Queue<LedMessage>& ledCommandQueue, LedCalibrationGate& calibrationGate);
    bool dispatch(LedBluetoothCommand& command) override;

};

