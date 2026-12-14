#ifndef DISPLAYBASE_H
#define DISPLAYBASE_H

#include <Arduino.h>

// How a display moves from one frame to the next. Displays implement the ones
// they support; anything unsupported can fall back to None.
enum class DisplayTransition
{
    None,   // Instant cut, the old behaviour
    Fade,   // Dim the current frame to black, swap, then brighten the new one
};

class DisplayBase
{
public:
    const bool RequiresTimer = true;
    const int TimerIntervalUs = 200;
    const int MaxDimmingSteps = 8;

protected:
    const int GPIO_Blank = 12;
    const int GPIO_Data = 13;
    const int GPIO_Clock = 14;
    const int GPIO_Latch = 15;
    const int Digits = 0;

    volatile int currentDimmingStep = 2;
    volatile int ticksSinceLastWrite = 0;

public:
    virtual bool Initialize() = 0;
    virtual void IRAM_ATTR OnTimer() = 0;               // hw interrupt - all vars need volatile
    virtual void OnTick(uint8_t displayModeDelay) = 0;     // normal cpu cycle
    virtual void ShiftCurrentTimeFull(int hour, int minute, int second, bool displayZeroFirstDigit) = 0;    // Time display as HR:MIN:SEC
    virtual void ShiftCurrentTime(int hour, int minute, int second, bool displayZeroFirstDigit) = 0;        // Time display as HR:MIN
    virtual void ShiftText(String text) = 0;
    virtual void ShiftBlank() = 0;
    virtual void SetDimmingStep(int value) { currentDimmingStep = value; };
    virtual void SetTransition(DisplayTransition type) {};   // no-op unless the display supports transitions

    // Animation support: draw a raw segment pattern per tube. Used by the demo
    // mode; each display maps the bits onto its own segments.
    virtual int TubeCount() { return 0; }
    virtual int TubeBits() { return 0; }
    virtual void ShiftTubes(const uint32_t* patterns, int count) {};

    // Bar-graph support for the demo animations: level 0..BarLevels maps to a
    // segment pattern built from the display's own geometry.
    virtual int BarLevels() { return 0; }
    virtual uint32_t BarMask(int level) { return 0; }

    // Draw a percentage. The display decides how: the 7-segment boards show a
    // right-aligned number, the alphanumeric board turns the whole display into
    // a progress bar. Called by DeviceModeBar with a value that has already been
    // tweened, so implementations just render the given percent.
    virtual void ShiftPercent(int percent) {}
};
 

#endif //DISPLAYBASE_H