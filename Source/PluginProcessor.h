#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "TransientDetector.h"
#include "DrumPresets.h"

#include <array>
#include <atomic>

namespace shellshok
{

static constexpr int numSlots = 4;
static constexpr int voicesPerSlot = 8;

// One loaded sample (factory, synthesized or from a file).
struct SampleData
{
    juce::String name;                   // shown in the UI
    juce::String tag;                    // FACTORY / SYNTH / YOUR SAMPLE / MISSING
    juce::String source;                 // "factory:<drum>:<close|room>", "synth:<n>" or an absolute file path
    juce::AudioBuffer<float> original;   // as loaded, stereo
    double originalRate = 44100.0;
    juce::AudioBuffer<float> playback;   // resampled to the host rate, stereo
    std::vector<float> peaks;            // for the waveform thumbnail
};

struct Voice
{
    bool   active = false;
    double pos = 0.0;
    double increment = 1.0;
    double endPos = 0.0;      // sample position where the voice stops (length control)
    double fadeStart = 0.0;   // fade-out begins here
    float  gainL = 1.0f, gainR = 1.0f;
    int    startOffset = 0;   // first sample in the current block to render
};

struct Slot
{
    std::unique_ptr<SampleData> data;
    juce::SpinLock lock;      // guards `data` and `voices`
    std::array<Voice, voicesPerSlot> voices {};
    int nextVoice = 0;
    std::atomic<int> triggerCount { 0 }; // UI flash
};

// What the detection display draws: one point per 2 ms hop.
struct DisplayPoint
{
    float levelDb;
    float hitDb;   // relative level of a hit that ended in this hop, or NaN
};

class ShellShokProcessor final : public juce::AudioProcessor
{
public:
    ShellShokProcessor();
    ~ShellShokProcessor() override = default;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Drum presets (message thread)
    void applyDrumPreset (int drumIndex);
    int  getCurrentDrum() const;
    juce::String getPresetName() const { return presetName; }

    // Samples (message thread)
    bool loadSampleFile (int slot, const juce::File& file, juce::String& error);
    void loadFactory (int slot, int drumIndex, bool room);
    void loadSynthSnare (int slot, int index);
    void clearSlot (int slot);
    int  firstEmptySlot();
    juce::String getSlotName (int slot);
    juce::String getSlotTag (int slot);
    juce::String getSlotSource (int slot);
    bool slotHasAudio (int slot);
    std::vector<float> getSlotPeaks (int slot);
    int getSlotTriggerCount (int slot) const { return slots[(size_t) slot].triggerCount.load(); }

    // Learn: listens for a few seconds, then sets the floor from what it heard
    void startLearn (double seconds = 8.0);
    bool isLearning() const noexcept { return learnState.load() == 1; }
    float getLearnProgress() const noexcept;
    juce::String pollLearn();   // message thread; returns a status line once, when learning finishes

    // A/B compare and user presets (message thread)
    void switchAB (int target);
    int  getAB() const noexcept { return activeAB; }
    static juce::File getUserPresetFolder();
    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);

    // UI feedback
    int  readDisplay (DisplayPoint* dest, int maxPoints);
    int  getHitCount() const noexcept { return hitCount.load(); }
    int  getLatencyMs() const noexcept { return (int) std::lround (getLatencySamples() * 1000.0 / currentRate); }
    float getLastPeakDb() const noexcept { return lastPeakDb.load(); }
    int  getLastVelocity() const noexcept { return lastVelocity.load(); }
    void getVelocityHistory (int* dest16) const;   // oldest first
    float takeOutputPeak (int channel) noexcept { return outPeak[(size_t) juce::jlimit (0, 1, channel)].exchange (0.0f); }
    std::atomic<int> slotsVersion { 0 };   // bumped whenever a slot's sample changes
    std::atomic<int> presetVersion { 0 };  // bumped when a preset / A-B / state load happens

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioFormatManager formatManager;

private:
    void installSample (int slot, std::unique_ptr<SampleData> data);
    void prepareSample (SampleData& d) const;
    std::unique_ptr<SampleData> makeSample (juce::AudioBuffer<float> stereo, double rate, bool trimAndNormalize);
    void loadFromSource (int slot, const juce::String& source);
    DetectorSettings readDetectorSettings() const;
    void startVoices (int offset, float hitRelativeDb);
    void renderVoices (juce::AudioBuffer<float>& wet, int numSamples);
    void setParam (const juce::String& id, float value);
    juce::ValueTree getStateTree();
    void setStateTree (const juce::ValueTree& tree);

    TransientDetector detector, learnDetector;
    DetectorSettings lastSettings;
    double currentRate = 44100.0;
    int latency = 0;
    int alignHeadroom = 0;
    juce::String presetName { "KICK" };

    std::array<Slot, numSlots> slots;

    // dry (and listen-mode) delay lines, so the original lines up with the triggered samples
    juce::AudioBuffer<float> dryDelay, monitorDelay;
    int delayWrite = 0;

    juce::AudioBuffer<float> mono, monitor, wet;

    struct PendingTrigger { int64_t time; float relDb; };
    std::array<PendingTrigger, 64> pending {};
    int numPending = 0;

    struct MidiEvent { int64_t time; int note; int velocity; }; // velocity 0 = note-off
    std::array<MidiEvent, 128> midiEvents {};
    int numMidiEvents = 0;

    juce::SmoothedValue<float> dryGain, wetGain;

    // display FIFO (audio -> UI)
    juce::AbstractFifo displayFifo { 4096 };
    std::array<DisplayPoint, 4096> displayBuffer {};
    float pendingHitDb = std::numeric_limits<float>::quiet_NaN();
    std::atomic<int> hitCount { 0 };
    std::atomic<float> lastPeakDb { -120.0f };
    std::atomic<int> lastVelocity { 0 };
    std::array<std::atomic<int>, 16> velHistory {};
    std::atomic<int> velWrite { 0 };
    std::array<std::atomic<float>, 2> outPeak {};

    // learn (state: 0 idle, 1 listening, 2 finished; audio thread writes peaks while 1)
    std::atomic<int> learnState { 0 };
    std::atomic<bool> learnResetPending { false };
    std::atomic<int64_t> learnTotal { 1 }, learnRemaining { 0 };
    std::array<float, 512> learnPeaks {};
    std::atomic<int> learnCount { 0 };

    // A/B snapshots
    juce::ValueTree abSnapshots[2];
    int activeAB = 0;

    // cached parameter pointers
    std::atomic<float>* pSens = nullptr;
    std::atomic<float>* pFloor = nullptr;
    std::atomic<float>* pRetrig = nullptr;
    std::atomic<float>* pHpf = nullptr;
    std::atomic<float>* pLpf = nullptr;
    std::atomic<float>* pKickRej = nullptr;
    std::atomic<float>* pHatRej = nullptr;
    std::atomic<float>* pDyn = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pAlign = nullptr;
    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pListen = nullptr;
    std::atomic<float>* pMidiNote = nullptr;
    std::atomic<float>* pDrum = nullptr;
    std::array<std::atomic<float>*, numSlots> pOn {}, pGain {}, pPitch {}, pPan {}, pLen {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShellShokProcessor)
};

// Parameter mapping helpers, shared with the editor
inline float sensitivityToThresholdDb (float pct) { return 15.0f - 0.12f * pct; } // 0% -> 15 dB, 100% -> 3 dB
inline float rejectToMarginDb (float pct)          { return pct <= 0.5f ? 100.0f : 16.0f - 0.18f * pct; } // 0% = off, 100% -> -2 dB

juce::String slotParamId (int slot, const char* name);

} // namespace shellshok
