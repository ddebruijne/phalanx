#include "DisplayIV4.h"
#include <SPI.h>
#include "constants.h"

bool DisplayIV4::Initialize()
{
    Serial.println("Initializing IV-4 Display");
    displayTextLength = 0;
    displayText = nullptr;

    pinMode(GPIO_Blank, OUTPUT);
	pinMode(GPIO_Data, OUTPUT);
	pinMode(GPIO_Clock, OUTPUT);
	pinMode(GPIO_Latch, OUTPUT);
    SetPinLow(GPIO_Blank);
    SetPinLow(GPIO_Data);
    SetPinLow(GPIO_Clock);
    SetPinHigh(GPIO_Latch);

    SPI.begin();
    SPI.setDataMode(SPI_MODE0);
    SPI.setBitOrder(MSBFIRST);
    SPI.setClockDivider(SPI_CLOCK_DIV16);

    // SPI.begin() claims GPIO12 as HSPI MISO (SPECIAL), which is the same pin we
    // use for GPIO_Blank. We only shift data out, so reclaim it as a plain output
    // or the blank/PWM signal never reaches the pin.
    pinMode(GPIO_Blank, OUTPUT);
    SetPinLow(GPIO_Blank);

    if (currentDimmingStep > MaxDimmingSteps)
        currentDimmingStep = MaxDimmingSteps;

    ShiftBlank();

    return true;
}

void DisplayIV4::OnTick(uint8_t displayModeDelay)
{
    if (displayModeDelay == 0)
        displayModeDelay = 1;

    // Runs even when nothing is scrolling: this advances the frame timing. The
    // shift register refresh itself happens in OnTimer.
    AdvanceTransition();

    if (!useDisplayText)
        return;

    if (maxOffset <= 0)
        return;

    // Hold the scroll while a transition is in flight, otherwise steps smear.
    if (IsTransitioning())
        return;

    msSinceScrollTick += displayModeDelay;

    // Scroll sequence: x time idle, scrolling with interval, same idle time, reset.
    if (isScrolling) {
        if(textOffset >= maxOffset) {
            if (msSinceScrollTick >= ScrollEndDelayMs) {
                // Loop back to the start of the text (an instant cut, not a fade).
                BuildDisplayTextFromBeginning();
                CommitFrame((const byte*)displayData);
                textOffset = 0;
                msSinceScrollTick = 0;
                isScrolling = false;
            }
        } else {
            if(msSinceScrollTick >= ScrollIntervalMs) {
                msSinceScrollTick = 0;
                textOffset++;
                InternalShiftDigit(displayText[Digits - 1 + textOffset]);
                CommitFrame((const byte*)displayData);
            }
        }
    } else if (msSinceScrollTick >= ScrollStartDelayMs) {
        isScrolling = true;
        msSinceScrollTick = 0;
    }
}

void DisplayIV4::SetTransition(DisplayTransition type)
{
    transitionType = type;

    // Switching to instant cuts: finish anything in flight so the tubes don't
    // get stuck part-way through a transition.
    if (type == DisplayTransition::None)
    {
        if (crossfading)
        {
            crossfading = false;
            CommitFrame(dissolveTo);
        }
        if (transitionPhase != TransitionPhase::Idle)
        {
            transitionPhase = TransitionPhase::Idle;
            CommitFrame(pendingFrame);
        }
        brightness = MaxBrightness;
        pwmAccumulator = 0;
    }
}

void DisplayIV4::ShiftCurrentTimeFull(int hour, int minute, int second, bool displayZeroFirstDigit)
{
    useDisplayText = false;

    InternalShiftTimeComponent(hour, displayZeroFirstDigit);
    InternalShiftDigit(CharMap[' ']);
    InternalShiftTimeComponent(minute, displayZeroFirstDigit);
    InternalShiftDigit(CharMap[' ']);
    InternalShiftTimeComponent(second, displayZeroFirstDigit);
    PresentFrame();
}

void DisplayIV4::ShiftCurrentTime(int hour, int minute, int second, bool displayZeroFirstDigit)
{
    useDisplayText = false;

    InternalShiftDigit(CharMap[' ']);
    InternalShiftTimeComponent(hour, displayZeroFirstDigit);
    InternalShiftDigit(CharMap[' ']);
    InternalShiftDigit(CharMap[' ']);
    InternalShiftTimeComponent(minute, displayZeroFirstDigit);
    InternalShiftDigit(CharMap[' ']);
    PresentFrame();
}

void DisplayIV4::ShiftRaw(byte data[])
{
    useDisplayText = false;

    for (size_t i = 0; i < DisplayBytes; i++)
        displayData[i] = data[i];

    PresentFrame();
}

void DisplayIV4::ShiftText(String text)
{
    ResetDisplayText(text);
}

void DisplayIV4::ShiftBlank()
{
    useDisplayText = false;

    ClearBuffer();
    PresentFrame();
}

void DisplayIV4::InternalShiftDigit(const uint32_t &tubeDigit)
{
    /*  
        If we could have used a 160 bit / 20 byte data type we could've easily done
        displayData <<= 20;
        displayData = displayData |= (uint32)Number

        But, this is not possible, so we need to manually shift all data across the array by 20 bits
        Our limitation is that displayData needs to be 1-2 byte in size.

        -------------------------------------------------------------------------
        VISUALIZATION
        -------------------------------------------------------------------------
        maskLeft 11110000
        maskRight 00001111

        uint8_t displayData[20] needs << 20 so we have space for digit incoming on the right
        10010011 11000110 10010011 11000110 10010011 11000110
        ^^^^^^^^^^^^^^^^^^^^^^
                | will be lost in the process
            0       1       2         3        4        5
        00000000 00000000 10010011 11000110 10010011 11000110
                            ^^^^
                                [2] & maskRight = 00000011
                                << 4 = 00110000
                                |=  [2 - 2 = 0];
            0       1       2         3        4        5
        00110000 00000000 10010011 11000110 10010011 11000110
        ****                       ^^^^
                                    [3] & maskLeft = 11000000
                                    >> 4 = 00001100
                                    |= [3 - 3 = 0];
            0       1       2         3        4        5
        00111100 00000000 10010011 11000110 10010011 11000110
        ********                       ^^^^
                                        [3] & maskRight = 00000110
                                        << 4 = 01100000
                                        |=  [3 - 2 = 1];
            0       1       2         3        4        5
        00111100 01100000 10010011 11000110 10010011 11000110
        ******** ****
        etc...
    */

    constexpr uint8_t maskLeft = 0b11110000;
    constexpr uint8_t maskRight = 0b00001111;

    for(size_t i = 2; i < DisplayBytes; i++)
    {
        // Take the data from the RIGHT side, and move it to the LEFT
        uint8_t rightOnly = displayData[i] & maskRight;
        rightOnly <<= 4;
        displayData[i-2] = (displayData[i-2] & maskRight) | rightOnly; // wipes left 4 bits & combines with now shifted right

        // Take the data from the LEFT side, and move it to the RIGHT of the byte BEFORE.
        if (i == 2) continue;
        uint8_t leftOnly = displayData[i] & maskLeft;
        leftOnly >>= 4;
        displayData[i-3] = (displayData[i-3] & maskLeft) | leftOnly; // wipes right 4 bits & combines with now shifted left
    }

    // in the array shape of iv4Data, the bits are back-to-front.
    // num8.int8[3] can be ignored, we only need to copy 2,5bytes/20bits
    iv4Data conv;
    conv.int32 = tubeDigit;
    displayData[DisplayBytes-3] = displayData[DisplayBytes-3] & maskLeft;
    displayData[DisplayBytes-3] = displayData[DisplayBytes-3] | conv.int8[2];
    displayData[DisplayBytes-2] = conv.int8[1];
    displayData[DisplayBytes-1] = conv.int8[0];
}

void DisplayIV4::InternalShiftTimeComponent(int number, bool displayZeroFirstDigit)
{
    if (number > 99 || number < 0)
        number = 0;

    int firstDigit = number / 10;
    if (firstDigit != 0 or displayZeroFirstDigit)
	    InternalShiftDigit(TubeDigit[firstDigit]);
    else
	    InternalShiftDigit(CharMap[' ']);

    uint32_t secondDigit = TubeDigit[number % 10];
    InternalShiftDigit(secondDigit);
}

void DisplayIV4::CommitFrame(const byte* frame)
{
    SetPinLow(GPIO_Latch);

    for (volatile int i = 0; i < DisplayBytes; i++)
        SPI.transfer(frame[i]);

    SetPinHigh(GPIO_Latch);

    memcpy(lastLatchedFrame, frame, DisplayBytes);
    lastLatchedValid = true;
}

void DisplayIV4::ClearBuffer()
{
    for (size_t i = 0; i < DisplayBytes; i++)
        displayData[i] = 0b00000000;
}

void DisplayIV4::PresentFrame()
{
    if (transitionType == DisplayTransition::None || !lastLatchedValid)
    {
        CommitFrame((const byte*)displayData);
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

    if (memcmp(lastLatchedFrame, (const byte*)displayData, DisplayBytes) == 0)
        return; // Already showing this.

    // Rising out of a blank frame there's nothing to cross-fade from, and the
    // boot and mode-start paths write their message right before a blocking
    // network step. Show it at once so it isn't stuck invisible until it returns.
    if (IsFrameBlank(lastLatchedFrame))
    {
        CommitFrame((const byte*)displayData);
        return;
    }

    if (ChangedTubeCount(lastLatchedFrame, (const byte*)displayData) <= CrossFadeMaxTubes)
    {
        // Cross-fade: OnTick alternates the two frames so only the changed tubes
        // blend and the rest stay steady.
        memcpy(dissolveFrom, lastLatchedFrame, DisplayBytes);
        memcpy(dissolveTo, (const byte*)displayData, DisplayBytes);
        crossFadeDuty = 0;
        crossFadeAccumulator = 0;
        brightness = MaxBrightness;   // make sure the blank pin is fully open
        crossfading = true;
        transitionStartMs = millis();
    }
    else
    {
        // Big change: global fade through black.
        memcpy(pendingFrame, (const byte*)displayData, DisplayBytes);
        transitionPhase = TransitionPhase::FadeOut;
        transitionStartMs = millis();
        fadeStartBrightness = brightness;
    }
}

bool DisplayIV4::IsFrameBlank(const byte* frame)
{
    for (size_t i = 0; i < DisplayBytes; i++)
        if (frame[i] != 0)
            return false;

    return true;
}

// Bits are laid out little-endian across the 20-byte buffer, one 20-bit field per
// tube. Only used to compare frames, so the physical order doesn't matter, just
// that it is consistent.
uint32_t DisplayIV4::ExtractTube(const byte* frame, int tube)
{
    uint32_t value = 0;
    int base = tube * 20;
    for (int bit = 0; bit < 20; bit++)
    {
        int p = base + bit;
        if (frame[p >> 3] & (1 << (p & 7)))
            value |= (1u << bit);
    }
    return value;
}

int DisplayIV4::ChangedTubeCount(const byte* a, const byte* b)
{
    int changed = 0;
    for (int tube = 0; tube < Digits; tube++)
        if (ExtractTube(a, tube) != ExtractTube(b, tube))
            changed++;
    return changed;
}

void DisplayIV4::AdvanceTransition()
{
    uint32_t elapsed = millis() - transitionStartMs;

    if (crossfading)
    {
        if (elapsed >= CrossFadeDurationMs)
        {
            crossfading = false;
            CommitFrame(dissolveTo);
        }
        else
        {
            crossFadeDuty = (uint8_t)((uint32_t)CrossFadeLevels * elapsed / CrossFadeDurationMs);

            // Latch old or new this tick. At the loop rate (~1ms) this leans on
            // persistence of vision; unchanged tubes are identical in both
            // frames, so they stay rock steady while only the changed ones blend.
            crossFadeAccumulator += crossFadeDuty;
            const byte* frame = dissolveFrom;
            if (crossFadeAccumulator >= CrossFadeLevels)
            {
                crossFadeAccumulator -= CrossFadeLevels;
                frame = dissolveTo;
            }
            CommitFrame(frame);
        }
        return;
    }

    if (transitionPhase == TransitionPhase::FadeOut)
    {
        if (elapsed >= FadeOutDurationMs)
        {
            // Fully blanked: swap in the new frame, then brighten it.
            brightness = 0;
            CommitFrame(pendingFrame);
            transitionPhase = TransitionPhase::FadeIn;
            transitionStartMs = millis();
            fadeStartBrightness = 0;
        }
        else
        {
            brightness = (uint8_t)((uint32_t)fadeStartBrightness * (FadeOutDurationMs - elapsed) / FadeOutDurationMs);
        }
    }
    else if (transitionPhase == TransitionPhase::FadeIn)
    {
        if (elapsed >= FadeInDurationMs)
        {
            brightness = MaxBrightness;
            transitionPhase = TransitionPhase::Idle;
        }
        else
        {
            brightness = (uint8_t)((uint32_t)MaxBrightness * elapsed / FadeInDurationMs);
        }
    }
}

// Timer ISR. Only drives the blank pin: a GPIO register write is safe here,
// whereas the SPI library lives in flash and calling it from the timer1 NMI
// resets the chip (the same reason IV-6/IV-12 dimming is unreliable).
void IRAM_ATTR DisplayIV4::OnTimer()
{
    pwmAccumulator += brightness;
    if (pwmAccumulator >= MaxBrightness)
    {
        pwmAccumulator -= MaxBrightness;
        SetPinLow(GPIO_Blank);
    }
    else
    {
        SetPinHigh(GPIO_Blank);
    }
}

void DisplayIV4::BuildDisplayTextFromBeginning()
{
    for (size_t tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        if (tubeIndex < displayTextLength)
            InternalShiftDigit(displayText[tubeIndex]);
        else
            InternalShiftDigit(CharMap[' ']);
}

void DisplayIV4::ResetDisplayText(String input)
{
    // // ex: Gefeliciteerd! (14) - 8 = 6
    // maxOffset = input.length() - Digits;
    maxOffset = 0;
    useDisplayText = false;

    ClearBuffer();

    if (displayText) {
        free(displayText);
    }

    displayTextLength = 0;
    displayText = new uint32_t[input.length()];

    size_t inputIdx = 0;
    size_t displayTextIdx = 0;
    for (; inputIdx < input.length(); inputIdx++)
    {
        if (input[displayTextIdx] < sizeof(CharMap))
        {
            if (CharMap[input[inputIdx]] == CharPeriod && displayTextIdx > 0 && CharMap[input[inputIdx - 1]] != CharPeriod)
            {
                displayTextIdx--;
                displayText[displayTextIdx] = displayText[displayTextIdx] | CharPeriodInline;
            }
            else
            {
                displayText[displayTextIdx] = CharMap[input[inputIdx]];
            }
        }
        else 
        {
            displayText[displayTextIdx] = CharMap[' '];
        }

        displayTextIdx++;
    }

    displayTextLength = displayTextIdx;
    maxOffset = displayTextLength - Digits;

    // Build the first frame and fade it in. Scrolling only starts once the fade
    // has finished (OnTick waits for the transition to go idle).
    BuildDisplayTextFromBeginning();
    textOffset = 0;
    msSinceScrollTick = 0;
    isScrolling = false;
    useDisplayText = true;
    PresentFrame();
}
