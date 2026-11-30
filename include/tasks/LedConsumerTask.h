#pragma once
#include <vector>
#include <cstdint>
#include "Queue.h"
#include "messages/LedMessage.h"
#include "ITask.h"
#include "led/ILed.h"
#include "tasks/LedCalibrationGate.h"
#include "ILedStateObserver.h"

class LedConsumerTask : public ITask {

  private:
    Queue<LedMessage>& ledCommandQueue;
    ILed& ledDriver;
    LedCalibrationGate& calibrationGate;
    int64_t calibrationDeadlineUs {0};

    // why * here and not &
    std::vector<ILedStateObserver*> observers;

    void publishStatus(LedStatus status);
    void finishCalibration();

  protected:
    void run() override;
    void processNext();

  public:
    LedConsumerTask(Queue<LedMessage>& ledCommandQueue, ILed& ledDriver, LedCalibrationGate& calibrationGate);
    void addObserver(ILedStateObserver* observer);
};
