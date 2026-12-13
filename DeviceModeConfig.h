#include "DeviceMode.h"

class DeviceModeConfig : public DeviceMode
{
    const String* deviceName;

    // Self-heal: while the setup AP is up, keep retrying the saved network.
    uint32_t timeSinceLastAttemptMs = 0;
    uint32_t timeInCurrentAttemptMs = 0;
    bool attemptActive = false;
    const uint32_t retryIntervalMs = 15000;
    const uint32_t attemptTimeoutMs = 20000;

public:
    DeviceModeConfig(const String* _deviceName) { deviceName = _deviceName; }

    bool Start();
    bool Stop();
    void OnTick();
    void OnSerialDataReceived(String s) {};
    EDeviceMode GetDeviceMode() { return EDeviceMode::Config; };
};
