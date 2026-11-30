#pragma once
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

struct NIMBLE_PROPERTY {
  static constexpr unsigned WRITE = 0x01;
  static constexpr unsigned WRITE_ENC = 0x02;
  static constexpr unsigned READ = 0x04;
  static constexpr unsigned READ_ENC = 0x08;
  static constexpr unsigned NOTIFY = 0x10;
};

class NimBLEConnInfo {};

class NimBLECharacteristic;

class NimBLECharacteristicCallbacks {
  public:
    virtual ~NimBLECharacteristicCallbacks() = default;
    virtual void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& connInfo) {}
};

class NimBLECharacteristic {
  public:
    std::string uuid;
    std::string value;
    unsigned properties;
    int notifications = 0;
    NimBLECharacteristicCallbacks* callbacks = nullptr;

    NimBLECharacteristic(const std::string& uuid, unsigned props)
      : uuid(uuid), properties(props) {}

    void setCallbacks(NimBLECharacteristicCallbacks* cbs) {
      callbacks = cbs;
    }

    void setValue(uint8_t byte) {
      value = std::string(1, static_cast<char>(byte));
    }

    void setValue(const std::string& val) {
      value = val;
    }

    std::string getValue() const {
      return value;
    }

    bool notify() {
      notifications++;
      return true;
    }

    void write(const std::string& val) {
      value = val;
      if (callbacks) {
        NimBLEConnInfo connInfo;
        callbacks->onWrite(this, connInfo);
      }
    }
};

class NimBLEService {
  private:
    std::vector<std::unique_ptr<NimBLECharacteristic>> characteristics;

  public:
    NimBLECharacteristic* createCharacteristic(const char* uuid, unsigned props) {
      auto characteristic = std::make_unique<NimBLECharacteristic>(std::string(uuid), props);
      NimBLECharacteristic* ptr = characteristic.get();
      characteristics.push_back(std::move(characteristic));
      return ptr;
    }

    NimBLECharacteristic* find(const std::string& uuid) {
      for (auto& c : characteristics) {
        if (c->uuid == uuid) {
          return c.get();
        }
      }
      return nullptr;
    }
};
