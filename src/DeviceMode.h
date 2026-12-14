#ifndef DEVICEMODE_H
#define DEVICEMODE_H

#include "DisplayBase.h"
#include "defines.h"

// Arduino can't use dynamic-cast, so we define the device mode here.
enum EDeviceMode
{
    Unknown,
    Config,
    Normal,
    SerialText,
    StockTicker,
    Demo,
    Bar,
};

static String DeviceModeString[7]
{
    String("Unknown"),
    String("Config"),
    String("Normal"),
    String("SerialText"),
    String("StockTicker"),
    String("Demo"),
    String("Bar"),
};

class DeviceMode
{
public:
    const uint8_t delayBetweenTicks = 1;  // 1/1000th of a second

protected:
    DisplayBase *display;

public:
    virtual bool Start() = 0;
    virtual bool Stop() = 0;
    virtual void OnTick() = 0;
    virtual void OnSerialDataReceived(String s) = 0;
    virtual EDeviceMode GetDeviceMode() = 0;
    virtual void OnInternetConnectedStateChanged(bool newState) {};
    inline void SetDisplay(DisplayBase* _display) { display = _display; }
};

#endif // DEVICEMODE_H