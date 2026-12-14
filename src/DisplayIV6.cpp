#include "DisplayIV6.h"
#include <SPI.h>
#include "constants.h"

bool DisplayIV6::Initialize()
{
    Serial.println("Initializing IV-6 Display");
    DisplayBytes = 6;

    InitializeBus();

    for(int tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        displayData[tubeIndex] = 0b11111110;

    CommitVisible();

    return true;
}

void DisplayIV6::ShiftCurrentTimeFull(int hour, int minute, int second, bool displayZeroFirstDigit)
{
    // The dot is the colon between the pairs. Keep it on permanently: toggling
    // it every second made the frame diff look like extra changed tubes, which
    // pushed the 49 -> 50 style changes over the cross-fade threshold into a
    // full through-black flash.
    InternalShiftTimeComponent(second, displayZeroFirstDigit, false);
    InternalShiftTimeComponent(minute, displayZeroFirstDigit, true);
    InternalShiftTimeComponent(hour, displayZeroFirstDigit, true);

    PresentFrame();
}

void DisplayIV6::ShiftCurrentTime(int hour, int minute, int second, bool displayZeroFirstDigit)
{
    // Update time position every hour.
    if (lastHour < 0)
        lastHour = hour;

    if (lastHour != hour)
    {
        lastHour = hour;
        currentTimePosition = (TimePosition)((int)currentTimePosition + 1);
    }

    if (currentTimePosition == TimePosition::MAX)
        currentTimePosition = TimePosition::Middle;

    // Shift Minute and hour.
    
    switch(currentTimePosition)
    {
        default:
        case TimePosition::Middle:
            InternalShiftOut(CharMap[' ']);
            InternalShiftTimeComponent(minute, displayZeroFirstDigit, false);
            InternalShiftTimeComponent(hour, displayZeroFirstDigit, true);
            InternalShiftOut(CharMap[' ']);
            break;
        case TimePosition::Left:
            InternalShiftOut(CharMap[' ']);
            InternalShiftOut(CharMap[' ']);
            InternalShiftTimeComponent(minute, displayZeroFirstDigit, false);
            InternalShiftTimeComponent(hour, displayZeroFirstDigit, true);
            break;
        case TimePosition::Right:
            InternalShiftTimeComponent(minute, displayZeroFirstDigit, false);
            InternalShiftTimeComponent(hour, displayZeroFirstDigit, true);
            InternalShiftOut(CharMap[' ']);
            InternalShiftOut(CharMap[' ']);
            break;
        case TimePosition::Split:
            InternalShiftTimeComponent(minute, displayZeroFirstDigit, false);
            InternalShiftOut(CharMap[' ']);
            InternalShiftOut(CharMap[' ']);
            InternalShiftTimeComponent(hour, displayZeroFirstDigit, true);
            break;
    }

    PresentFrame();
}

void DisplayIV6::ShiftRaw(byte data[])
{
    for (size_t i = 0; i < Digits; i++)
        displayData[i] = data[i];

    PresentFrame();
}

void DisplayIV6::ShiftText(String text)
{
    for (size_t tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        displayData[tubeIndex] = 0;

    for(size_t tubeIndex = 0; tubeIndex < Digits; tubeIndex++) 
    {
        // eg TubeIndex 1: 6 - 1 - 1 = 4;
        // eg TubeIndex 5 = 6 - 1 - 5 = 0;
        size_t reverse = Digits - 1 - tubeIndex;

        // leave blanks for extended ascii table.
        if (text[tubeIndex] >= sizeof(CharMap))
            continue;

        // TODO: don't be lazy, catch first character being a . or ,
        if ((text[tubeIndex] == '.' || text[tubeIndex] == ',') && tubeIndex > 0)  {  
            displayData[reverse+1] = displayData[reverse+1] | CharMap['.'];
            continue;
        }

        displayData[reverse] = CharMap[text[tubeIndex]];
    }

    // since we shift . and , one to the left, we need to manually check if index 6 (ie tube 7) would've been a dot.
    if (text.length() > Digits && (text[Digits] == '.' || text[Digits] == ',')) {
        displayData[0] = displayData[0] | CharMap['.'];
    }

    PresentFrame();
}

void DisplayIV6::ShiftBlank()
{
    for (size_t tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        displayData[tubeIndex] = 0b0000000;

    PresentFrame();
}

// One raw byte pattern per tube. Uses the same reverse mapping as ShiftText, so
// patterns[0] lands on the leftmost tube.
void DisplayIV6::ShiftTubes(const uint32_t* patterns, int count)
{
    for (int tube = 0; tube < Digits; tube++)
        displayData[Digits - 1 - tube] = (tube < count) ? (byte)patterns[tube] : 0;

    PresentFrame();
}

// Bar level lights bits 1..7 progressively (bit0 is the dot).
uint32_t DisplayIV6::BarMask(int level)
{
    uint32_t mask = 0;
    for (int i = 0; i < level && i < 7; i++)
        mask |= (1u << (i + 1));
    return mask;
}

// Percentage display: the IV-6 has no room for a bar next to the number, so it
// shows the value right-aligned.
void DisplayIV6::ShiftPercent(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    String text = String(percent);
    while ((int)text.length() < Digits)
        text = " " + text;

    ShiftText(text);
}

void DisplayIV6::InternalShiftTimeComponent(int number, bool displayZeroFirstDigit, bool dotOnSecondDigit)
{
    if (number > 99 || number < 0)
        number = 0;

    char secondDigit = TubeDigit[number % 10];
    if (dotOnSecondDigit)
        secondDigit = secondDigit | CharMap['.'];
    InternalShiftOut(secondDigit);

    int firstDigit = number / 10;
    if (firstDigit != 0 or displayZeroFirstDigit)
	    InternalShiftOut(TubeDigit[firstDigit]);
    else
	    InternalShiftOut(CharMap[' ']);
}

void DisplayIV6::InternalShiftOut(byte data)
{
    displayData[shiftOutIndex] = data;
    
    shiftOutIndex++;
    if (shiftOutIndex >= Digits)
        shiftOutIndex = 0;
}