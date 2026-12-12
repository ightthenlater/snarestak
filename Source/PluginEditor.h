#pragma once

// shellShoK.vst — editor. Designed by Later Works.
// The whole UI is laid out on a fixed 1100 x 720 canvas (Content) that the editor scales,
// so the window can be resized freely while keeping the design pixel-exact.

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace shellshok
{

namespace Palette
{
    const juce::Colour carbon  { 0xff111113 };
    const juce::Colour panel   { 0xff0b0b0c };
    const juce::Colour lime    { 0xffc2fe0c };
    const juce::Colour green   { 0xff22e04b };
    const juce::Colour cryo    { 0xff5200ff };
    const juce::Colour cryoTxt { 0xffb99cff };
    const juce::Colour chrome  { 0xffc8c8cc };
    const juce::Colour steel   { 0xff2a2a2f };
    const juce::Colour disc    { 0xff1c1c20 };
    const juce::Colour dead    { 0xff161618 };
    const juce::Colour text    { 0xffffffff };
    const juce::Colour sub     { 0xff8e8e8e };
    const juce::Colour micro   { 0xff6b6b70 };
}

// Embedded fonts (OFL): Archivo Expanded Black, Martian Mono Condensed, Big Shoulders, Playfair.
struct Fonts
{
    static const Fonts& get();
    juce::Font wide (float h) const;                  // Archivo Expanded Black
    juce::Font mono (float h, int weight = 0) const;  // Martian Mono Condensed: 0 regular, 1 semibold, 2 extrabold
    juce::Font shoulders (float h) const;             // Big Shoulders Display Black (wordmark)
    juce::Font serif (float h) const;                 // Playfair Italic ("Later Works")
private:
    Fonts();
    juce::Typeface::Ptr tWide, tMono[3], tShoulders, tSerif;
};

class ShokLook final : public juce::LookAndFeel_V4
{
public:
    ShokLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
};

// Small flat button whose look is a lambda (keeps the many one-off buttons compact).
class FlatButton final : public juce::Button
{
public:
    using Painter = std::function<void (juce::Graphics&, juce::Rectangle<float>, bool over, bool down, bool on)>;
    FlatButton (const juce::String& name, Painter p) : juce::Button (name), painter (std::move (p)) {}
    void paintButton (juce::Graphics& g, bool over, bool down) override { painter (g, getLocalBounds().toFloat(), over, down, getToggleState()); }
    Painter painter;
};

// Rotary knob with label + value under it.
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, float size);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String label;
    float knobSize;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Black value bar ("LVL  0.0") that you drag sideways — used on the layer cards.
class BarSlider final : public juce::Slider
{
public:
    BarSlider (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    juce::Colour bg = juce::Colours::black, ink = juce::Colours::white, fill = Palette::green;
private:
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Big horizontal fader (ORIGINAL / SAMPLES).
class FaderBar final : public juce::Slider
{
public:
    FaderBar (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, juce::Colour fill);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    juce::Colour fillColour;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// MIDI note readout you drag up/down.
class NoteSlider final : public juce::Slider
{
public:
    explicit NoteSlider (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class LayerCard final : public juce::Component,
                        public juce::FileDragAndDropTarget
{
public:
    LayerCard (ShellShokProcessor&, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void tick();
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void showMenu();
    void loadFile (const juce::File&);
    juce::Colour cardColour() const;
    ShellShokProcessor& proc;
    const int index;
    FlatButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    std::array<std::unique_ptr<BarSlider>, 4> bars;
    juce::String name, tag;
    std::vector<float> peaks;
    bool hasAudio = false, dragOver = false;
    int lastTrigger = 0;
    float flash = 0.0f;
    std::unique_ptr<juce::FileChooser> chooser;
};

class Content final : public juce::Component,
                      public juce::FileDragAndDropTarget
{
public:
    explicit Content (ShellShokProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint (dropCard.toNearestInt()); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint (dropCard.toNearestInt()); }

private:
    void paintTopBar (juce::Graphics&);
    void paintDrumColumn (juce::Graphics&);
    void paintImpact (juce::Graphics&);
    void paintWaveStrip (juce::Graphics&);
    void paintPayloadHeader (juce::Graphics&);
    void paintBlend (juce::Graphics&);
    void selectDrum (int d);
    void showPresetMenu();
    void savePreset();

    ShellShokProcessor& proc;

    // top bar
    FlatButton prevPreset, nextPreset, presetLabel, abA, abB, saveButton;
    juce::Rectangle<float> pillLime, pillPreset, pillHits, pillLatency, keyQ, keyE, designedTop;

    // drum column
    std::array<std::unique_ptr<FlatButton>, numDrums> drumButtons;
    std::array<std::unique_ptr<FlatButton>, numDrums> presetRows;
    juce::Rectangle<float> drumCard, keyW, keyS, presetsHeader, dropCard;
    bool dropHover = false;

    // impact
    FlatButton listenButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAttachment;
    juce::Rectangle<float> impactCard, display, waveStrip;
    std::vector<std::unique_ptr<Knob>> detectKnobs;
    juce::Image dotMatrix;

    // payload
    std::array<std::unique_ptr<LayerCard>, numSlots> cards;

    // blend
    std::unique_ptr<FaderBar> faderDry, faderWet;
    std::vector<std::unique_ptr<Knob>> blendKnobs;
    NoteSlider noteSlider;
    FlatButton learnButton;
    juce::Rectangle<float> blendStrip, meterArea, designedBottom;

    // live state
    std::vector<DisplayPoint> history;
    int historyWrite = 0;
    std::vector<DisplayPoint> scratch;
    int lastHitCount = 0, lastSlotsVersion = -1, lastPresetVersion = -1;
    float pulse = 0.0f;
    double lastHitTime = -100.0;
    float meter[2] {};
    int velocities[16] {};
    juce::String learnMessage;
    double learnMessageUntil = 0.0;
    std::unique_ptr<juce::FileChooser> chooser;
};

class ShellShokEditor final : public juce::AudioProcessorEditor,
                              public juce::Timer
{
public:
    explicit ShellShokEditor (ShellShokProcessor&);
    ~ShellShokEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void timerCallback() override;

private:
    ShokLook look;
    Content content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShellShokEditor)
};

} // namespace shellshok
