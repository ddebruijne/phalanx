#include "DeviceModeBar.h"

// The shown value eases to the target. A change lasts between MinTweenMs and
// MaxTweenMs: the floor keeps a small step visible, the ceiling stops a big
// swing from crawling. The ease is gentle at both ends so no single frame
// changes more than a tube or so, which keeps the display's cross-fade from
// falling back to its through-black fade.
static const float MsPerUnit = 14.0f;
static const float MinTweenMs = 260.0f;
static const float MaxTweenMs = 900.0f;

bool DeviceModeBar::Start()
{
    // Let the display cross-fade between frames, like the text modes do, so a
    // change fades in rather than cutting. The tween keeps each frame's change
    // small enough that this stays a cross-fade.
    display->SetTransition(DisplayTransition::Fade);

    displayPercent = 0.0f;
    tweenFrom = 0.0f;
    tweenTo = 0.0f;
    tweenStartMs = millis();
    tweenDurationMs = 1.0f;
    lastDrawn = -1;
    lastFrameMs = millis();

    display->ShiftPercent(0);
    lastDrawn = 0;

    Serial.println("Enabled bar mode");
    return true;
}

bool DeviceModeBar::Stop()
{
    display->SetTransition(DisplayTransition::Fade);
    return true;
}

void DeviceModeBar::StartTween(float to)
{
    if (to == tweenTo)
        return;

    float delta = to - displayPercent;
    if (delta < 0.0f)
        delta = -delta;

    tweenFrom = displayPercent;
    tweenTo = to;
    tweenStartMs = millis();
    tweenDurationMs = delta * MsPerUnit;
    if (tweenDurationMs < MinTweenMs) tweenDurationMs = MinTweenMs;
    if (tweenDurationMs > MaxTweenMs) tweenDurationMs = MaxTweenMs;
}

void DeviceModeBar::OnSerialDataReceived(String s)
{
    int value = s.toInt();
    if (value < 0)
        value = 0;
    if (value > 100)
        value = 100;

    StartTween((float)value);
}

void DeviceModeBar::OnTick()
{
    const uint32_t now = millis();
    if (now - lastFrameMs < FrameIntervalMs)
        return;

    lastFrameMs = now;

    const float progress = (float)(now - tweenStartMs) / tweenDurationMs;
    if (progress >= 1.0f)
    {
        displayPercent = tweenTo;
    }
    else
    {
        // Smoothstep: slow to leave the old value, slow into the new one, so
        // the per-frame change stays small throughout.
        const float eased = progress * progress * (3.0f - 2.0f * progress);
        displayPercent = tweenFrom + (tweenTo - tweenFrom) * eased;
    }

    const int rounded = (int)(displayPercent + 0.5f);
    if (rounded == lastDrawn)
        return;

    lastDrawn = rounded;
    display->ShiftPercent(rounded);
}
