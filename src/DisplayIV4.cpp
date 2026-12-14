#include "DisplayIV4.h"
#include <SPI.h>
#include "constants.h"

bool DisplayIV4::Initialize()
{
    Serial.println("Initializing IV-4 Display");
    DisplayBytes = 20; // 20 bits * 8 tubes = 160 bits = 20 bytes.
    displayTextLength = 0;
    displayText = nullptr;

    InitializeBus();

    ShiftBlank();

    return true;
}

void DisplayIV4::OnTick(uint8_t displayModeDelay)
{
    if (displayModeDelay == 0)
        displayModeDelay = 1;

    // Drives the fade timing; the shift register refresh is in OnTimer.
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
                CommitVisible();
                textOffset = 0;
                msSinceScrollTick = 0;
                isScrolling = false;
            }
        } else {
            if(msSinceScrollTick >= ScrollIntervalMs) {
                msSinceScrollTick = 0;
                textOffset++;
                InternalShiftDigit(displayText[Digits - 1 + textOffset]);
                CommitVisible();
            }
        }
    } else if (msSinceScrollTick >= ScrollStartDelayMs) {
        isScrolling = true;
        msSinceScrollTick = 0;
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

// Draw one raw 20-bit segment pattern per tube, leftmost first. Shifting the
// patterns in, the same way the time is, keeps the bit packing correct.
void DisplayIV4::ShiftTubes(const uint32_t* patterns, int count)
{
    useDisplayText = false;

    for (int tube = 0; tube < Digits; tube++)
    {
        uint32_t pattern = (tube < count) ? patterns[tube] : 0;
        InternalShiftDigit(pattern);
    }

    PresentFrame();
}

// Bottom-to-top segment order for bar-style animations, from the IV-4 layout:
// dots, F/E, then G P R S D, then N O, then H K L M C, then A/B. Cumulative
// masks so level N lights the first N groups.
static const uint32_t Iv4BarMasks[19] = {
    0x00000, // empty
    0x00001, // LDP
    0x00101, // + RDP
    0x00105, // + F
    0x00145, // + E
    0x00147, // + G
    0x0014F, // + P
    0x0015F, // + R
    0x0017F, // + S
    0x001FF, // + D
    0x081FF, // + N
    0x089FF, // + O
    0x289FF, // + H
    0x2C9FF, // + K
    0x2E9FF, // + L
    0x2F9FF, // + M
    0x2FBFF, // + C
    0x3FBFF, // + A
    0x3FFFF, // + B (all segments)
};

int DisplayIV4::BarLevels()
{
    return 18;
}

uint32_t DisplayIV4::BarMask(int level)
{
    if (level < 0) level = 0;
    if (level > 18) level = 18;
    return Iv4BarMasks[level];
}

// Percentage display: the 8 tubes together are one progress bar. It fills from
// the left, and the right-aligned number is drawn only on the tubes the bar has
// not reached, so it gets swallowed as the value climbs to 100.
void DisplayIV4::ShiftPercent(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    const int levels = 18;
    const int units = (percent * Digits * levels) / 100;    // 0..Digits*levels
    const int fullTubes = units / levels;
    const int partial = units % levels;

    const String label = String(percent);
    const int labelStart = Digits - (int)label.length();

    uint32_t patterns[8];   // == Digits
    for (int tube = 0; tube < Digits; tube++)
    {
        if (tube < fullTubes)
            patterns[tube] = BarMask(levels);
        else if (tube == fullTubes && partial > 0)
            patterns[tube] = BarMask(partial);
        else
        {
            const int index = tube - labelStart;
            patterns[tube] = (index >= 0 && index < (int)label.length())
                ? CharMap[(uint8_t)label[index]]
                : 0;
        }
    }

    ShiftTubes(patterns, Digits);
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
