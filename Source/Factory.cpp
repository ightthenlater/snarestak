#include "Factory.h"
#include "BuiltinSamples.h"
#include "DrumPresets.h"

#if SSK_HAS_FACTORY
 #include "FactorySamples.h"
#endif

namespace shellshok
{

namespace
{
juce::String normalizeName (const juce::String& s)
{
    juce::String out;
    for (auto c : s.toLowerCase())
        if (juce::CharacterFunctions::isLetterOrDigit (c))
            out += c;
    return out;
}

juce::String wantedName (int drumIndex, bool room)
{
    return normalizeName (getDrumPreset (drumIndex).id) + (room ? "room" : "");
}

#if SSK_HAS_FACTORY
// Returns the resource's data for this drum/mic, or nullptr.
const char* findResource (int drumIndex, bool room, int& size)
{
    const auto want = wantedName (drumIndex, room);
    for (int i = 0; i < FactorySamples::namedResourceListSize; ++i)
    {
        const char* resName = FactorySamples::namedResourceList[i];
        const juce::File original (juce::String (FactorySamples::getNamedResourceOriginalFilename (resName)));
        auto stem = normalizeName (original.getFileNameWithoutExtension());
        if (stem.endsWith ("close")) stem = stem.dropLastCharacters (5);
        if (stem == want)
            return FactorySamples::getNamedResource (resName, size);
    }
    size = 0;
    return nullptr;
}
#endif
} // namespace

bool hasRecordedFactorySample (int drumIndex, bool room)
{
   #if SSK_HAS_FACTORY
    int size = 0;
    return findResource (drumIndex, room, size) != nullptr && size > 0;
   #else
    juce::ignoreUnused (drumIndex, room);
    return false;
   #endif
}

FactorySample getFactorySample (int drumIndex, bool room, double hostRate, juce::AudioFormatManager& formats)
{
    FactorySample result;

   #if SSK_HAS_FACTORY
    int size = 0;
    if (const char* data = findResource (drumIndex, room, size); data != nullptr && size > 0)
    {
        auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (stream))); reader != nullptr)
        {
            const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 10.0));
            if (len > 0)
            {
                const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
                juce::AudioBuffer<float> tmp (chans, len);
                reader->read (&tmp, 0, len, 0, true, chans > 1);
                result.audio.setSize (2, len);
                result.audio.copyFrom (0, 0, tmp, 0, 0, len);
                result.audio.copyFrom (1, 0, tmp, chans > 1 ? 1 : 0, 0, len);
                result.sampleRate = reader->sampleRate;
                result.isRecorded = true;
                return result;
            }
        }
    }
   #else
    juce::ignoreUnused (formats);
   #endif

    result.audio = synthesizeDrum (drumIndex, room, hostRate);
    result.sampleRate = hostRate;
    result.isRecorded = false;
    return result;
}

} // namespace shellshok
