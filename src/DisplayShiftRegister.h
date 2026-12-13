#ifndef DISPLAYSHIFTREGISTER_H
#define DISPLAYSHIFTREGISTER_H

#include "DisplayBase.h"

// Shared machinery for the direct-drive shift register displays (IV-4, IV-6,
// IV-12). It owns the frame buffers, the timer-driven shift register refresh,
// the zero-frame dimming, and the transition engine. A concrete display only
// supplies its layout and encoding: it fills displayData and calls
// PresentFrame().
//
// The timer ISR must not poll for SPI completion: the callback runs with
// interrupts off, so SPIBUSY never clears and the busy-wait spins until the
// watchdog resets the chip. Instead it starts a transfer and latches the result
// at the top of the next tick, by which point it has finished.
class DisplayShiftRegister : public DisplayBase
{
protected:
    static constexpr int MaxFrameBytes = 24;    // room for the IV-4's 20

    // Transition tuning.
    static constexpr uint8_t PwmPeriod = 32;    // ISR ticks per dim cycle (~156Hz at 200us)
    static constexpr uint8_t MaxBrightness = PwmPeriod;
    static constexpr uint8_t CrossFadeLevels = 16;
    const uint16_t FadeOutDurationMs = 140;
    const uint16_t FadeInDurationMs = 200;
    const uint16_t CrossFadeDurationMs = 240;

    int DisplayBytes = 0;           // frame size, set by the concrete display
    int CrossFadeMaxBytes = 4;      // changed bytes at or below this -> cross-fade

    volatile byte displayData[MaxFrameBytes];   // working buffer the display builds
    byte visibleFrame[MaxFrameBytes];           // what is shown when steady
    byte pendingFrame[MaxFrameBytes];           // through-black fade target
    byte dissolveFrom[MaxFrameBytes];           // cross-fade pair
    byte dissolveTo[MaxFrameBytes];
    bool visibleValid = false;
    bool firstFrame = true;     // show the first content at once (it precedes a blocking connect)

    enum class TransitionPhase { Idle, FadeOut, FadeIn };
    DisplayTransition transitionType = DisplayTransition::Fade;
    TransitionPhase transitionPhase = TransitionPhase::Idle;
    uint32_t transitionStartMs = 0;

    // ISR state.
    volatile bool transferring = false;
    volatile uint8_t brightness = MaxBrightness;
    uint8_t fadeStartBrightness = MaxBrightness;
    volatile uint16_t pwmAccumulator = 0;
    volatile bool crossfading = false;
    volatile uint8_t crossFadeDuty = 0;    volatile uint16_t crossFadeAccumulator = 0;

public:
    void SetTransition(DisplayTransition type);
    void IRAM_ATTR OnTimer();   // shift register refresh + dimming + transitions
    void OnTick(uint8_t displayModeDelay);

protected:
    void InitializeBus();       // pins + HSPI setup, call from the display's Initialize
    void PresentFrame();        // show displayData (cross-fade, fade, or instant)
    void CommitVisible();       // visibleFrame = displayData, shown at once
    void ClearBuffer();         // zero displayData
    bool IsFrameBlank(const byte* frame);
    int ChangedByteCount(const byte* a, const byte* b);
    void AdvanceTransition();   // timed off millis(), called from OnTick
    bool IsTransitioning() { return crossfading || transitionPhase != TransitionPhase::Idle; }
    uint8_t DimBrightness() { return (uint8_t)(PwmPeriod / (currentDimmingStep + 1)); }
};

#endif // DISPLAYSHIFTREGISTER_H
