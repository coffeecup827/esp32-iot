#include <cassert>
#include <iostream>
#include <string>

#include "esp_timer.h"
#include "ble/LedBluetoothService.h"
#include "dispatcher/LedCommandDispatcher.h"
#include "led/ILed.h"
#include "messages/LedBluetoothCommand.h"
#include "messages/LedMessage.h"
#include "messages/LedStatus.h"
#include "tasks/LedCalibrationGate.h"
#include "tasks/LedConsumerTask.h"
#include "tasks/Queue.h"

class FakeLed : public ILed {
public:
    bool state = false;
    int64_t turnOnTimeUs = 0;
    int64_t turnOffTimeUs = 0;

    void turnOn() override {
        state = true;
        turnOnTimeUs = testClockUs;
    }
    void turnOff() override {
        state = false;
        turnOffTimeUs = testClockUs;
    }
    void setState(bool newState) override {
        if (newState) {
            turnOn();
        } else {
            turnOff();
        }
    }
    bool isOn() const override {
        return state;
    }
};

class TestConsumer : public LedConsumerTask {
public:
    using LedConsumerTask::processNext;
    TestConsumer(Queue<LedMessage>& q, ILed& led, LedCalibrationGate& gate)
        : LedConsumerTask(q, led, gate) {}
};

int main() {
    Queue<LedMessage> queue1(9);
    Queue<LedMessage> queue2(9);

    LedCalibrationGate gate1;
    LedCalibrationGate gate2;

    FakeLed led1;
    FakeLed led2;

    LedCommandDispatcher dispatcher1(queue1, gate1);
    LedCommandDispatcher dispatcher2(queue2, gate2);

    TestConsumer consumer1(queue1, led1, gate1);
    TestConsumer consumer2(queue2, led2, gate2);

    LedBluetoothService service1(dispatcher1, "led-cmd-1", "led-status-1");
    LedBluetoothService service2(dispatcher2, "led-cmd-2", "led-status-2");

    NimBLEService nimbleService;

    assert(service1.registerWith(&nimbleService));
    assert(service2.registerWith(&nimbleService));

    auto* cmd1 = nimbleService.find("led-cmd-1");
    auto* status1 = nimbleService.find("led-status-1");
    auto* cmd2 = nimbleService.find("led-cmd-2");
    auto* status2 = nimbleService.find("led-status-2");

    assert(cmd1 != nullptr);
    assert(status1 != nullptr);
    assert(cmd2 != nullptr);
    assert(status2 != nullptr);

    consumer1.addObserver(&service1);
    consumer2.addObserver(&service2);

    assert(status1->getValue() == std::string(1, char(0)));
    assert(status2->getValue() == std::string(1, char(0)));

    cmd1->write(std::string(1, char(2)));
    consumer1.processNext();

    assert(led1.isOn());
    assert(status1->getValue() == std::string(1, char(2)));
    assert(status1->notifications == 1);
    assert(status2->getValue() == std::string(1, char(0)));

    cmd1->write(std::string(1, char(1)));
    cmd1->write(std::string(1, char(2)));

    LedMessage msgIgnored;
    assert(!queue1.receive(msgIgnored, 0));

    cmd2->write(std::string(1, char(1)));
    consumer2.processNext();
    assert(led2.isOn());
    assert(status2->getValue() == std::string(1, char(1)));

    LedMessage staleOn{};
    staleOn.bluetoothCommand = LedBluetoothCommand::TURN_ON;
    assert(queue1.send(staleOn, 0));
    consumer1.processNext();
    assert(led1.isOn());

    int64_t deadline = led1.turnOnTimeUs + 10000000;
    testClockUs = deadline - 1;

    LedMessage nearOn{};
    nearOn.bluetoothCommand = LedBluetoothCommand::TURN_ON;
    assert(queue1.send(nearOn, 0));
    consumer1.processNext();
    assert(led1.isOn());

    consumer1.processNext();
    assert(!led1.isOn());
    assert(led1.turnOffTimeUs >= deadline);
    assert(led1.turnOffTimeUs <= deadline + 100000);
    assert(status1->getValue() == std::string(1, char(0)));
    assert(status1->notifications == 2);
    cmd1->write(std::string(1, char(1)));
    consumer1.processNext();
    assert(led1.isOn());

    cmd1->write(std::string(1, char(2)));
    consumer1.processNext();
    assert(led1.isOn());
    assert(status1->getValue() == std::string(1, char(2)));

    cmd1->write(std::string(1, char(0)));
    consumer1.processNext();
    assert(!led1.isOn());
    assert(status1->getValue() == std::string(1, char(0)));

    cmd1->write(std::string(1, char(1)));
    consumer1.processNext();
    assert(led1.isOn());

    cmd1->write(std::string(1, char(0)));
    consumer1.processNext();
    assert(!led1.isOn());

    cmd1->write(std::string(1, char(2)));
    cmd1->write(std::string(1, char(1)));
    cmd1->write(std::string(1, char(2)));
    cmd1->write(std::string(1, char(0)));

    consumer1.processNext();
    assert(led1.isOn());

    consumer1.processNext();
    assert(led1.isOn());

    consumer1.processNext();
    assert(led1.isOn());

    consumer1.processNext();
    assert(!led1.isOn());
    assert(status1->getValue() == std::string(1, char(0)));

    cmd1->write(std::string(1, char(0)));
    consumer1.processNext();
    assert(!led1.isOn());

    cmd1->write(std::string(1, char(2)));
    for (int i = 0; i < 7; i++) {
        cmd1->write(std::string(1, char(1)));
    }

    cmd1->write(std::string(1, char(0)));

    consumer1.processNext();
    assert(led1.isOn());
    assert(status1->getValue() == std::string(1, char(2)));

    for (int i = 0; i < 20; i++) {
        cmd1->write(std::string(1, char(1)));
    }
    for (int i = 0; i < 20; i++) {
        cmd1->write(std::string(1, char(2)));
    }
    cmd1->write(std::string(1, char(0)));

    for (int i = 0; i < 7; i++) {
        consumer1.processNext();
        assert(led1.isOn());
        assert(status1->getValue() == std::string(1, char(2)));
    }

    consumer1.processNext();
    assert(!led1.isOn());
    assert(status1->getValue() == std::string(1, char(0)));

    LedMessage leftover;
    assert(!queue1.receive(leftover, 0));
    assert(gate1.pendingStops == 0);

    assert(status1->getValue() == std::string(1, char(0)));
    assert(status2->getValue() == std::string(1, char(1)));

    cmd1->write(std::string(1, char(2)));
    consumer1.processNext();
    int64_t led1CalStart = led1.turnOnTimeUs;

    testClockUs += 5000000;

    cmd2->write(std::string(1, char(2)));
    consumer2.processNext();
    int64_t led2CalStart = led2.turnOnTimeUs;

    testClockUs = led1CalStart + 10000000;
    consumer1.processNext();
    assert(!led1.isOn());
    assert(status1->getValue() == std::string(1, char(0)));
    assert(led2.isOn());
    assert(status2->getValue() == std::string(1, char(2)));

    testClockUs = led2CalStart + 10000000;
    consumer2.processNext();
    assert(!led2.isOn());
    assert(status2->getValue() == std::string(1, char(0)));

    std::cout << "All LED calibration tests passed." << std::endl;
    return 0;
}
