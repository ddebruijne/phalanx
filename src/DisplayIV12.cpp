#include "DisplayIV12.h"
#include <SPI.h>
#include "constants.h"

bool DisplayIV12::Initialize()
{
    Serial.println("Initializing IV-12 Display");
    DisplayBytes = 4;

    InitializeBus();

    for(int tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        displayData[tubeIndex] = 0b11111111;

    CommitVisible();

    return true;
}

void DisplayIV12::ShiftCurrentTime(int hour, int minute, int second, bool displayZeroFirstDigit)
{
	hour = constrain(hour, 0, 99);
	minute = constrain(minute, 0, 99);

	// Minute: 1st and 2nd tube
	displayData[0] = TubeDigit[minute % 10];
	int firstDigit = minute / 10;
	if (firstDigit != 0 or displayZeroFirstDigit)
		displayData[1] = TubeDigit[firstDigit];
	else
		displayData[1] = CharMap[' '];

	// Hour: 3rd and 4th tube
	displayData[2] = TubeDigit[hour % 10];
	firstDigit = hour / 10;
	if (firstDigit != 0 or displayZeroFirstDigit)
		displayData[3] = TubeDigit[firstDigit];
	else
		displayData[3] = CharMap[' '];

	PresentFrame();
}

void DisplayIV12::ShiftRaw(byte data[])
{
    for (size_t i = 0; i < Digits; i++)
        displayData[i] = data[i];

    PresentFrame();
}

void DisplayIV12::ShiftText(String text)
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

        displayData[reverse] = CharMap[text[tubeIndex]];
    }

    PresentFrame();
}

void DisplayIV12::ShiftBlank()
{
    for (size_t tubeIndex = 0; tubeIndex < Digits; tubeIndex++)
        displayData[tubeIndex] = 0b0000000;

    PresentFrame();
}

// One raw byte pattern per tube, patterns[0] leftmost (same mapping as ShiftText).
void DisplayIV12::ShiftTubes(const uint32_t* patterns, int count)
{
    for (int tube = 0; tube < Digits; tube++)
        displayData[Digits - 1 - tube] = (tube < count) ? (byte)patterns[tube] : 0;

    PresentFrame();
}

// Bar level lights bits 1..7 progressively (bit0 is the dot).
uint32_t DisplayIV12::BarMask(int level)
{
    uint32_t mask = 0;
    for (int i = 0; i < level && i < 7; i++)
        mask |= (1u << (i + 1));
    return mask;
}

// Percentage display: the IV-12 has no room for a bar next to the number, so it
// shows the value right-aligned.
void DisplayIV12::ShiftPercent(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    String text = String(percent);
    while ((int)text.length() < Digits)
        text = " " + text;

    ShiftText(text);
}