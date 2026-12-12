#pragma once

// Synthesized drum one-shots. They are only a fallback: when real factory samples are
// placed in Samples/ before building, those are used instead (see Factory.h).

#include <juce_audio_basics/juce_audio_basics.h>

namespace shellshok
{

// Close or room version of a factory drum, generated at sampleRate. drumIndex follows Drum.
juce::AudioBuffer<float> synthesizeDrum (int drumIndex, bool room, double sampleRate);

// The older synthesized snares, still offered in each layer's menu.
int getNumSynthSnares();
juce::String getSynthSnareName (int index);
juce::AudioBuffer<float> makeSynthSnare (int index, double sampleRate);

} // namespace shellshok
