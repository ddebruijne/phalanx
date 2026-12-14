#include "DeviceMode.h"

// Percentage display. The app pushes a target 0..100; the mode eases the shown
// value toward it and hands the result to the display, which decides how to
// draw it (a right-aligned number on the 7-segment boards, a full-width
// progress bar on the alphanumeric board).
class DeviceModeBar : public DeviceMode
{
    // Redraw cadence while animating (~50 fps).
    static const int FrameIntervalMs = 20;

    float displayPercent = 0.0f;
    float tweenFrom = 0.0f;
    float tweenTo = 0.0f;
    uint32_t tweenStartMs = 0;
    float tweenDurationMs = 1.0f;
    int lastDrawn = -1;
    uint32_t lastFrameMs = 0;

    void StartTween(float to);

public:
    bool Start();
    bool Stop();
    void OnTick();
    void OnSerialDataReceived(String s);
    EDeviceMode GetDeviceMode() { return EDeviceMode::Bar; };
};
