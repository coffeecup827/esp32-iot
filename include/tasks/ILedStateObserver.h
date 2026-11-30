#pragma once
#include "messages/LedStatus.h"

class ILedStateObserver {
  public:
    // make sure all the needed classes have destructors
    virtual ~ILedStateObserver() = default;
    virtual void onLedStateChanged(LedStatus state) = 0;
};
