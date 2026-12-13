#include "DeviceModeDemo.h"

// A sine sampled over 16 steps, scaled 0..16. Used by the wave animation.
static const uint8_t DemoSine[16] = {8, 11, 14, 15, 16, 15, 14, 11, 8, 5, 2, 1, 0, 1, 2, 5};

bool DeviceModeDemo::Start()
{
    // Animation frames should cut, not cross-fade.
    display->SetTransition(DisplayTransition::None);

    frameTimer = 0;
    animTimer = 0;
    frame = 0;
    animation = 0;
    sweepPos = 0;
    sweepDir = 1;

    return true;
}

bool DeviceModeDemo::Stop()
{
    display->SetTransition(DisplayTransition::Fade);
    return true;
}

uint16_t DeviceModeDemo::NextRandom()
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng;
}

void DeviceModeDemo::BuildFrame(uint32_t* patterns, int tubeCount, int barLevels)
{
    const uint32_t full = display->BarMask(barLevels);

    for (int tube = 0; tube < tubeCount; tube++)
        patterns[tube] = 0;

    switch (animation)
    {
        case 0: // Spectrum: bars at random heights
            for (int tube = 0; tube < tubeCount; tube++)
                patterns[tube] = display->BarMask(1 + (NextRandom() % barLevels));
            break;

        case 1: // Wave: a sine drifting across the tubes
            for (int tube = 0; tube < tubeCount; tube++)
            {
                int level = (DemoSine[(frame + tube * 2) & 15] * barLevels) / 16;
                patterns[tube] = (level > 0) ? display->BarMask(level) : 0;
            }
            break;

        case 2: // Scanner: a full tube bouncing across and back
            patterns[sweepPos] = full;
            break;

        case 3: // Alternating tubes blink
            for (int tube = 0; tube < tubeCount; tube++)
                patterns[tube] = ((frame & 1) == (tube & 1)) ? full : 0;
            break;

        case 4: // Pulse: all bars rise and fall together
        {
            int level = frame % (barLevels * 2);
            if (level > barLevels) level = barLevels * 2 - level;
            for (int tube = 0; tube < tubeCount; tube++)
                patterns[tube] = display->BarMask(level);
            break;
        }
    }
}

void DeviceModeDemo::OnTick()
{
    frameTimer += delayBetweenTicks;
    animTimer += delayBetweenTicks;

    if (animTimer >= AnimationMs)
    {
        animTimer = 0;
        animation = (animation + 1) % AnimationCount;
        sweepPos = 0;
        sweepDir = 1;
    }

    if (frameTimer < FrameIntervalMs)
        return;

    frameTimer = 0;
    frame++;

    int tubeCount = display->TubeCount();
    int barLevels = display->BarLevels();
    if (tubeCount <= 0 || tubeCount > MaxTubes || barLevels <= 0)
        return;

    if (animation == 2)
    {
        sweepPos += sweepDir;
        if (sweepPos >= tubeCount) { sweepPos = tubeCount - 2; sweepDir = -1; }
        if (sweepPos < 0) { sweepPos = 1; sweepDir = 1; }
    }

    uint32_t patterns[MaxTubes];
    BuildFrame(patterns, tubeCount, barLevels);
    display->ShiftTubes(patterns, tubeCount);
}
