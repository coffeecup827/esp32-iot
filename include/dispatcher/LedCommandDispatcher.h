#pragma once
#include "cstdint"
#include "IDispatcher.h"
#include "messages/LedMessage.h"
#include "tasks/Queue.h"

class LedCommandDispatcher : public IDispatcher<LedBluetoothCommand> {

  private:
    std::uint32_t sequenceNumber {0};
    Queue<LedMessage>& ledCommandQueue;
    Queue<LedMessage>& ledCmmandQueueTwo;

  public:
    LedCommandDispatcher(Queue<LedMessage>& ledCmmandQueue, Queue<LedMessage>& ledCmmandQueueTwo);
    bool dispatch(LedBluetoothCommand& command) override;

};

