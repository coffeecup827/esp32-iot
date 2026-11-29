#pragma once
#include "cstdint"
#include "IDispatcher.h"
#include "messages/LedMessage.h"
#include "tasks/Queue.h"

class LedCommandDispatcher : public IDispatcher<LedBluetoothCommand> {

  private:
    std::uint32_t sequenceNumber {0};
    Queue<LedMessage>& ledCommandQueue;

  public:
    explicit LedCommandDispatcher(Queue<LedMessage>& ledCommandQueue);
    bool dispatch(LedBluetoothCommand& command) override;

};

