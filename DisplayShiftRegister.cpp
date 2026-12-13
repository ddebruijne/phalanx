#include "DisplayShiftRegister.h"
#include <SPI.h>
#include "constants.h"

void DisplayShiftRegister::InitializeBus()
{
    pinMode(GPIO_Data, OUTPUT);
    pinMode(GPIO_Clock, OUTPUT);
    pinMode(GPIO_Latch, OUTPUT);
    SetPinLow(GPIO_Data);
    SetPinLow(GPIO_Clock);
    SetPinHigh(GPIO_Latch);

    SPI.begin();
    SPI.setDataMode(SPI_MODE0);
    SPI.setBitOrder(MSBFIRST);
    SPI.setClockDivider(SPI_CLOCK_DIV16);

    // SPI.begin() claims GPIO12 as HSPI MISO. The IV-4 holds it low as a display
    // enable, so reclaim it as an output and drive it low. Harmless on the boards
    // that don't wire it, and dimming no longer uses it (we blank whole frames).
    pinMode(GPIO_Blank, OUTPUT);
    SetPinLow(GPIO_Blank);

    if (currentDimmingStep > MaxDimmingSteps)
        currentDimmingStep = MaxDimmingSteps;

    CrossFadeMaxBytes = DisplayBytes / 2;
    brightness = DimBrightness();
}

void DisplayShiftRegister::OnTick(uint8_t displayModeDelay)
{
    AdvanceTransition();
}

void DisplayShiftRegister::SetTransition(DisplayTransition type)
{
    transitionType = type;

    // Switching to instant cuts: finish anything in flight so the tubes don't
    // get stuck mid-transition.
    if (type == DisplayTransition::None)
    {
        if (crossfading)
        {
            crossfading = false;
            memcpy(visibleFrame, dissolveTo, DisplayBytes);
        }
        if (transitionPhase != TransitionPhase::Idle)
        {
            transitionPhase = TransitionPhase::Idle;
            memcpy(visibleFrame, pendingFrame, DisplayBytes);
        }
        brightness = DimBrightness();
        pwmAccumulator = 0;
    }
}

void DisplayShiftRegister::ClearBuffer()
{
    for (int i = 0; i < DisplayBytes; i++)
        displayData[i] = 0;
}

void DisplayShiftRegister::CommitVisible()
{
    memcpy(visibleFrame, (const byte*)displayData, DisplayBytes);
    visibleValid = true;
    crossfading = false;
    transitionPhase = TransitionPhase::Idle;
    brightness = DimBrightness();
    pwmAccumulator = 0;
    crossFadeAccumulator = 0;
}

bool DisplayShiftRegister::IsFrameBlank(const byte* frame)
{
    for (int i = 0; i < DisplayBytes; i++)
        if (frame[i] != 0)
            return false;

    return true;
}

int DisplayShiftRegister::ChangedByteCount(const byte* a, const byte* b)
{
    int changed = 0;
    for (int i = 0; i < DisplayBytes; i++)
        if (a[i] != b[i])
            changed++;

    return changed;
}

void DisplayShiftRegister::PresentFrame()
{
    if (transitionType == DisplayTransition::None || !visibleValid)
    {
        CommitVisible();
        return;
    }

    // The first content after init is shown at once. It lands right before the
    // blocking WiFi connect (the "Conn..." message), and a fade cannot advance
    // while the main loop is blocked, so it would otherwise sit on the initial
    // all-segments frame.
    if (firstFrame)
    {
        firstFrame = false;
        CommitVisible();
        return;
    }

    // A transition is already running: chase the newest target instead of
    // restarting, so a ticking clock doesn't reset the effect.
    if (crossfading)
    {
        if (memcmp(dissolveTo, (const byte*)displayData, DisplayBytes) != 0)
            memcpy(dissolveTo, (const byte*)displayData, DisplayBytes);
        return;
    }

    if (transitionPhase != TransitionPhase::Idle)
    {
        if (memcmp(pendingFrame, (const byte*)displayData, DisplayBytes) != 0)
            memcpy(pendingFrame, (const byte*)displayData, DisplayBytes);
        return;
    }

    if (memcmp(visibleFrame, (const byte*)displayData, DisplayBytes) == 0)
        return; // Already showing this.

    // Rising out of a blank frame there's nothing to cross-fade from, and the
    // boot and mode-start paths write their message right before a blocking
    // network step, so commit at once instead of leaving it invisible.
    if (IsFrameBlank(visibleFrame))
    {
        CommitVisible();
        return;
    }

    if (ChangedByteCount(visibleFrame, (const byte*)displayData) <= CrossFadeMaxBytes)
    {
        memcpy(dissolveFrom, visibleFrame, DisplayBytes);
        memcpy(dissolveTo, (const byte*)displayData, DisplayBytes);
        crossFadeDuty = 0;
        crossFadeAccumulator = 0;
        brightness = DimBrightness();
        crossfading = true;
        transitionStartMs = millis();
    }
    else
    {
        memcpy(pendingFrame, (const byte*)displayData, DisplayBytes);
        transitionPhase = TransitionPhase::FadeOut;
        transitionStartMs = millis();
        fadeStartBrightness = brightness;
    }
}

void DisplayShiftRegister::AdvanceTransition()
{
    uint8_t dim = DimBrightness();

    if (crossfading)
    {
        uint32_t elapsed = millis() - transitionStartMs;
        if (elapsed >= CrossFadeDurationMs)
        {
            crossfading = false;
            memcpy(visibleFrame, dissolveTo, DisplayBytes);
        }
        else
        {
            crossFadeDuty = (uint8_t)((uint32_t)CrossFadeLevels * elapsed / CrossFadeDurationMs);
        }
        brightness = dim;
        return;
    }

    if (transitionPhase == TransitionPhase::FadeOut)
    {
        uint32_t elapsed = millis() - transitionStartMs;
        if (elapsed >= FadeOutDurationMs)
        {
            brightness = 0;
            memcpy(visibleFrame, pendingFrame, DisplayBytes);
            transitionPhase = TransitionPhase::FadeIn;
            transitionStartMs = millis();
        }
        else
        {
            brightness = (uint8_t)((uint32_t)fadeStartBrightness * (FadeOutDurationMs - elapsed) / FadeOutDurationMs);
        }
    }
    else if (transitionPhase == TransitionPhase::FadeIn)
    {
        uint32_t elapsed = millis() - transitionStartMs;
        if (elapsed >= FadeInDurationMs)
        {
            brightness = dim;
            transitionPhase = TransitionPhase::Idle;
        }
        else
        {
            brightness = (uint8_t)((uint32_t)dim * elapsed / FadeInDurationMs);
        }
    }
    else
    {
        brightness = dim;
    }
}

// Timer ISR. Owns the shift register: starts a transfer every tick and latches
// the previous one. All register level, so it is safe with interrupts off.
void IRAM_ATTR DisplayShiftRegister::OnTimer()
{
    if (transferring)
    {
        if (SPI1CMD & SPIBUSY)
            return;                 // previous transfer not done yet, retry next tick

        SetPinHigh(GPIO_Latch);     // commit what it shifted in
        transferring = false;
    }

    // Dimming and the through-black fade both blank by sending a zero frame.
    pwmAccumulator += brightness;
    bool show;
    if (pwmAccumulator >= PwmPeriod)
    {
        pwmAccumulator -= PwmPeriod;
        show = true;
    }
    else
    {
        show = false;
    }

    const byte* frame = visibleFrame;
    if (show && crossfading)
    {
        crossFadeAccumulator += crossFadeDuty;
        if (crossFadeAccumulator >= CrossFadeLevels)
        {
            crossFadeAccumulator -= CrossFadeLevels;
            frame = dissolveTo;
        }
        else
        {
            frame = dissolveFrom;
        }
    }

    SetPinLow(GPIO_Latch);

    const uint32_t bits = (uint32_t)DisplayBytes * 8 - 1;
    SPI1U1 = (bits << SPILMOSI) | (bits << SPILMISO);

    volatile uint32_t *fifo = &SPI1W0;
    for (int i = 0; i < DisplayBytes; i += 4)
    {
        uint32_t word = 0;
        if (show)
        {
            word = frame[i];
            if (i + 1 < DisplayBytes) word |= (uint32_t)frame[i + 1] << 8;
            if (i + 2 < DisplayBytes) word |= (uint32_t)frame[i + 2] << 16;
            if (i + 3 < DisplayBytes) word |= (uint32_t)frame[i + 3] << 24;
        }
        *fifo++ = word;
    }

    SPI1CMD |= SPIBUSY;
    transferring = true;
}
