#include "dispatcher/LedCommandDispatcher.h"

LedCommandDispatcher::LedCommandDispatcher(Queue<LedMessage>& queue, Queue<LedMessage>& queue2)
  : ledCommandQueue(queue), ledCommandQueueTwo(queue2) {
};

bool LedCommandDispatcher::dispatch(LedBluetoothCommand& command) {

  LedMessage message {
    .sequenceNumber = sequenceNumber++,
    .bluetoothCommand = command,
  };

  return ledCommandQueue.send(message, 0) && ledCommandQueueTwo.send(message, 0);
};
