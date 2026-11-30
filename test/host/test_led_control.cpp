#include <cassert>
#include <iostream>
#include <string>

#include "ble/LedBluetoothService.h"
#include "dispatcher/LedCommandDispatcher.h"
#include "messages/LedBluetoothCommand.h"
#include "messages/LedMessage.h"
#include "messages/LedStatus.h"
#include "tasks/LedCalibrationGate.h"
#include "tasks/Queue.h"

int main() {
    Queue<LedMessage> queue1(2);
    Queue<LedMessage> queue2(2);

    LedCalibrationGate gate1;
    LedCalibrationGate gate2;

    LedCommandDispatcher dispatcher1(queue1, gate1);
    LedCommandDispatcher dispatcher2(queue2, gate2);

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

    assert(status1->getValue() == std::string(1, char(0)));
    assert(status2->getValue() == std::string(1, char(0)));

    assert(cmd1->properties == (NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC));
    assert(cmd2->properties == (NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC));

    assert(status1->properties == (NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY));
    assert(status2->properties == (NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY));

    cmd1->write(std::string(1, char(1)));

    LedMessage msg;
    assert(queue1.receive(msg, 0));
    assert(msg.bluetoothCommand == LedBluetoothCommand::TURN_ON);

    LedMessage msgEmpty;
    assert(!queue2.receive(msgEmpty, 0));

    service1.onLedStateChanged(LedStatus::ON);

    assert(status1->getValue() == std::string(1, char(1)));
    assert(status1->notifications == 1);

    assert(status2->getValue() == std::string(1, char(0)));
    assert(status2->notifications == 0);

    cmd2->write(std::string(1, char(1)));

    LedMessage msgQ1;
    assert(!queue1.receive(msgQ1, 0));
    LedMessage msgQ2;
    assert(queue2.receive(msgQ2, 0));
    assert(msgQ2.bluetoothCommand == LedBluetoothCommand::TURN_ON);

    service2.onLedStateChanged(LedStatus::ON);

    assert(status1->getValue() == std::string(1, char(1)));
    assert(status1->notifications == 1);

    assert(status2->getValue() == std::string(1, char(1)));
    assert(status2->notifications == 1);

    cmd1->write(std::string(1, char(0)));

    LedMessage msgOff;
    assert(queue1.receive(msgOff, 0));
    assert(msgOff.bluetoothCommand == LedBluetoothCommand::TURN_OFF);
    LedMessage msgQ2b;
    assert(!queue2.receive(msgQ2b, 0));

    service1.onLedStateChanged(LedStatus::OFF);

    assert(status2->getValue() == std::string(1, char(1)));
    assert(status2->notifications == 1);

    assert(status1->getValue() == std::string(1, char(0)));
    assert(status1->notifications == 2);

    cmd1->write(std::string(1, char(1)));

    LedMessage msgOn1;
    assert(queue1.receive(msgOn1, 0));
    assert(msgOn1.bluetoothCommand == LedBluetoothCommand::TURN_ON);
    LedMessage msgOn1q2;
    assert(!queue2.receive(msgOn1q2, 0));

    service1.onLedStateChanged(LedStatus::ON);

    cmd2->write(std::string(1, char(0)));

    LedMessage msgOff2;
    assert(queue2.receive(msgOff2, 0));
    assert(msgOff2.bluetoothCommand == LedBluetoothCommand::TURN_OFF);
    LedMessage msgOff2q1;
    assert(!queue1.receive(msgOff2q1, 0));

    service2.onLedStateChanged(LedStatus::OFF);

    assert(status1->getValue() == std::string(1, char(1)));
    assert(status1->notifications == 3);

    assert(status2->getValue() == std::string(1, char(0)));
    assert(status2->notifications == 2);

    cmd1->write(std::string());
    LedMessage msgInv1;
    assert(!queue1.receive(msgInv1, 0));

    cmd1->write(std::string(2, char(1)));
    LedMessage msgInv2;
    assert(!queue1.receive(msgInv2, 0));

    cmd1->write(std::string(1, char(3)));
    LedMessage msgInv3;
    assert(!queue1.receive(msgInv3, 0));

    cmd1->write(std::string(1, char(1)));
    cmd1->write(std::string(1, char(1)));

    LedMessage msgFull;
    assert(queue1.receive(msgFull, 0));
    assert(msgFull.bluetoothCommand == LedBluetoothCommand::TURN_ON);
    LedMessage msgFull2;
    assert(!queue1.receive(msgFull2, 0));

    assert(status2->getValue() == std::string(1, char(0)));
    assert(status2->notifications == 2);

    cmd1->write(std::string(1, char(2)));

    LedMessage msgCal1;
    assert(queue1.receive(msgCal1, 0));
    assert(msgCal1.bluetoothCommand == LedBluetoothCommand::CALIBRATE);

    LedMessage msgCal2;
    assert(!queue2.receive(msgCal2, 0));

    service1.onLedStateChanged(LedStatus::CALIBRATING);

    assert(status1->getValue() == std::string(1, char(2)));
    assert(status1->notifications == 4);

    assert(status2->getValue() == std::string(1, char(0)));
    assert(status2->notifications == 2);

    std::cout << "All LED control tests passed." << std::endl;
    return 0;
}
