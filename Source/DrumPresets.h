#pragma once

// shellShoK.vst — the four factory drum presets.
// Each one sets the detector up for that drum and loads its close + room samples.

#include <juce_core/juce_core.h>

namespace shellshok
{

enum class Drum { Kick = 0, Snare, RackTom, FloorTom, Count };
static constexpr int numDrums = (int) Drum::Count;

struct DrumPreset
{
    const char* id;          // factory sample id stem: "kick" -> kick.wav / kick_room.wav
    const char* name;        // UI name
    const char* code;        // preset code shown in the top bar
    const char* band;        // detection band, for the UI
    float sens, floorDb, retrigMs, hpfHz, lpfHz, kickRejPct, hatRejPct;
    int   midiNote;
    float roomGainDb;        // layer B (room) level
    float timingFactor;      // low drums: attack energy sits at this multiple of the low cut
};

// Detection values: kick listens low with kick-bleed rejection off; snare is the classic
// mid band with strong kick rejection; toms sit in between and use a longer retrigger
// because they ring.
inline const DrumPreset& getDrumPreset (int index)
{
    static const DrumPreset presets[numDrums] = {
        { "kick",     "KICK",      "K01", "40 HZ - 3.0 KHZ",  55.0f, -42.0f,  90.0f,  40.0f, 3000.0f,  0.0f, 40.0f, 36, -6.0f, 3.25f },
        { "snare",    "SNARE",     "S01", "150 HZ - 6.0 KHZ", 50.0f, -45.0f,  60.0f, 150.0f, 6000.0f, 89.0f, 40.0f, 38, -6.0f, 2.2f },
        { "racktom",  "RACK TOM",  "T01", "70 HZ - 4.0 KHZ",  70.0f, -40.0f,  80.0f,  70.0f, 4000.0f, 60.0f, 40.0f, 48, -6.0f, 2.3f },
        { "floortom", "FLOOR TOM", "T02", "50 HZ - 3.5 KHZ",  88.0f, -40.0f, 100.0f,  50.0f, 3500.0f, 30.0f, 40.0f, 43, -6.0f, 2.0f },
    };
    return presets[juce::jlimit (0, numDrums - 1, index)];
}

inline juce::String midiNoteLabel (int note)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    note = juce::jlimit (0, 127, note);
    return juce::String (names[note % 12]) + juce::String (note / 12 - 2) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + juce::String (note);
}

} // namespace shellshok
