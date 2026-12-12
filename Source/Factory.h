#pragma once

// Factory one-shots. WAV/AIFF files placed in the repo's Samples/ folder are compiled into
// the plugin. They're matched by file name (case, spaces, dashes and underscores ignored):
//
//   kick.wav       kick_room.wav
//   snare.wav      snare_room.wav
//   racktom.wav    racktom_room.wav
//   floortom.wav   floortom_room.wav
//
// ("_close" is accepted too: kick_close.wav.) Any that are missing fall back to the
// synthesized versions in BuiltinSamples.

#include <juce_audio_formats/juce_audio_formats.h>

namespace shellshok
{

struct FactorySample
{
    juce::AudioBuffer<float> audio; // stereo
    double sampleRate = 44100.0;
    bool isRecorded = false;        // false = synthesized fallback
};

// drumIndex follows Drum; room = the room mic version.
FactorySample getFactorySample (int drumIndex, bool room, double hostRate, juce::AudioFormatManager& formats);

bool hasRecordedFactorySample (int drumIndex, bool room);

} // namespace shellshok
