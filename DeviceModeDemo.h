#include "DeviceMode.h"

// Attract-mode demo: cycles a few segment animations, in the spirit of a 2000s
// VFD hi-fi. Frames are pushed as raw per-tube segment patterns, so it works on
// any display through TubeCount()/ShiftTubes()/BarMask().
class DeviceModeDemo : public DeviceMode
{
    static const int FrameIntervalMs = 80;
    static const int AnimationMs = 6000;
    static const int AnimationCount = 5;
    static const int MaxTubes = 12;

    int frameTimer = 0;
    int animTimer = 0;
    uint32_t frame = 0;
    int animation = 0;
    int sweepPos = 0;
    int sweepDir = 1;
    uint16_t rng = 0xACE1;

    uint16_t NextRandom();
    void BuildFrame(uint32_t* patterns, int tubeCount, int barLevels);

public:
    bool Start();
    bool Stop();
    void OnTick();
    void OnSerialDataReceived(String s) {};
    EDeviceMode GetDeviceMode() { return EDeviceMode::Demo; };
};
