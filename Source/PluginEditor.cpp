#include "PluginEditor.h"
#include "BuiltinSamples.h"
#include "Factory.h"
#include "UIFonts.h"

namespace shellshok
{

static constexpr float W = 1100.0f, H = 720.0f;

//==============================================================================
// helpers

static float textW (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

static void text (juce::Graphics& g, const juce::String& s, const juce::Font& f, juce::Colour c,
                  juce::Rectangle<float> r, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (s, r, j, false);
}

static void drawKeycap (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& letter)
{
    g.setColour (Palette::sub);
    g.drawRect (r, 1.0f);
    text (g, letter, Fonts::get().mono (r.getHeight() * 0.55f, 1), juce::Colour (0xffbfbfbf), r, juce::Justification::centred);
}

static void drawCornerSquare (juce::Graphics& g, float x, float y, juce::Colour c = juce::Colours::white)
{
    g.setColour (c);
    g.drawRect (juce::Rectangle<float> (x, y, 10.0f, 10.0f), 1.0f);
    g.fillRect (juce::Rectangle<float> (x + 3.5f, y + 3.5f, 3.0f, 3.0f));
}

static void drawCross (juce::Graphics& g, float cx, float cy, juce::Colour c, float s = 5.0f)
{
    g.setColour (c);
    g.fillRect (juce::Rectangle<float> (cx - s, cy - 0.75f, s * 2.0f, 1.5f));
    g.fillRect (juce::Rectangle<float> (cx - 0.75f, cy - s, 1.5f, s * 2.0f));
}

static void drawTriangle (juce::Graphics& g, juce::Rectangle<float> r, int dir, juce::Colour c) // 0 left, 1 right, 2 down
{
    juce::Path p;
    if (dir == 0)      p.addTriangle (r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getCentreY());
    else if (dir == 1) p.addTriangle (r.getX(), r.getY(), r.getX(), r.getBottom(), r.getRight(), r.getCentreY());
    else               p.addTriangle (r.getX(), r.getY(), r.getRight(), r.getY(), r.getCentreX(), r.getBottom());
    g.setColour (c);
    g.fillPath (p);
}

// The shellShoK mark: a broken shockwave ring, an inner ring and a bolt (64-unit design grid).
static void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour outer, juce::Colour inner, juce::Colour bolt, bool ticks)
{
    const float s = r.getWidth() / 64.0f;
    const auto t = juce::AffineTransform::scale (s).translated (r.getX(), r.getY());

    juce::Path ring;
    ring.addEllipse (7.0f, 7.0f, 50.0f, 50.0f);
    juce::Path dashed;
    const float dashes[] = { 30.0f, 6.0f, 18.0f, 6.0f, 40.0f, 7.0f };
    juce::PathStrokeType (4.0f).createDashedStroke (dashed, ring, dashes, 6);
    g.setColour (outer);
    g.fillPath (dashed, t);

    juce::Path in;
    in.addEllipse (18.0f, 18.0f, 28.0f, 28.0f);
    g.setColour (inner);
    g.strokePath (in, juce::PathStrokeType (4.5f), t);

    juce::Path b;
    b.startNewSubPath (37, 3); b.lineTo (21, 35); b.lineTo (31, 35); b.lineTo (25, 61);
    b.lineTo (45, 25); b.lineTo (34, 25); b.lineTo (41, 3); b.closeSubPath();
    g.setColour (bolt);
    g.fillPath (b, t);

    if (ticks)
    {
        g.setColour (outer);
        g.fillRect (juce::Rectangle<float> (31, 0, 2, 5).transformedBy (t));
        g.fillRect (juce::Rectangle<float> (31, 59, 2, 5).transformedBy (t));
        g.fillRect (juce::Rectangle<float> (0, 31, 5, 2).transformedBy (t));
        g.fillRect (juce::Rectangle<float> (59, 31, 5, 2).transformedBy (t));
    }
}

static void drawPowerIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const auto b = r.withSizeKeepingCentre (12.0f, 12.0f);
    juce::Path p;
    p.addCentredArc (b.getCentreX(), b.getCentreY() + 1.0f, 5.0f, 5.0f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
    p.startNewSubPath (b.getCentreX(), b.getY() - 0.5f);
    p.lineTo (b.getCentreX(), b.getCentreY());
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

static juce::Path drumIcon (int drum)
{
    static const char* svg[] = {
        "M14 3a11 11 0 1 0 0.01 0M14 9a5 5 0 1 0 0.01 0",
        "M3 10c0-3 22-3 22 0v8c0 3-22 3-22 0zM3 10c0 3 22 3 22 0M6 20l3-3 3 3 3-3 3 3 3-3",
        "M6 8c0-3 16-3 16 0v11c0 3-16 3-16 0zM6 8c0 3 16 3 16 0",
        "M5 6c0-3 18-3 18 0v16c0 3-18 3-18 0zM5 6c0 3 18 3 18 0M7 25v2M21 25v2"
    };
    return juce::Drawable::parseSVGPath (svg[juce::jlimit (0, 3, drum)]);
}

static juce::String hitsLabel (int n) { return juce::String (n % 10000).paddedLeft ('0', 4); }

static juce::String minus (const juce::String& s) { return s.replace ("-", juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92"))); }

//==============================================================================
// fonts

static juce::Typeface::Ptr loadFont (const char* file)
{
    for (int i = 0; i < UIFonts::namedResourceListSize; ++i)
    {
        const char* res = UIFonts::namedResourceList[i];
        if (juce::String (UIFonts::getNamedResourceOriginalFilename (res)).endsWith (file))
        {
            int size = 0;
            if (const char* data = UIFonts::getNamedResource (res, size))
                return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
        }
    }
    return {};
}

Fonts::Fonts()
{
    tWide = loadFont ("ArchivoExpanded-Black.ttf");
    tMono[0] = loadFont ("MartianMonoCond-Regular.ttf");
    tMono[1] = loadFont ("MartianMonoCond-SemiBold.ttf");
    tMono[2] = loadFont ("MartianMonoCond-ExtraBold.ttf");
    tShoulders = loadFont ("BigShouldersDisplay-Black.ttf");
    tSerif = loadFont ("Playfair-Italic.ttf");
}

const Fonts& Fonts::get()
{
    static const Fonts f;
    return f;
}

static juce::Font fromTypeface (const juce::Typeface::Ptr& t, float h)
{
    if (t == nullptr) return juce::Font (juce::FontOptions().withPointHeight (h));
    return juce::Font (juce::FontOptions (t).withPointHeight (h));
}

juce::Font Fonts::wide (float h) const                { return fromTypeface (tWide, h); }
juce::Font Fonts::mono (float h, int weight) const    { return fromTypeface (tMono[juce::jlimit (0, 2, weight)], h); }
juce::Font Fonts::shoulders (float h) const           { return fromTypeface (tShoulders, h); }
juce::Font Fonts::serif (float h) const               { return fromTypeface (tSerif, h); }

//==============================================================================
ShokLook::ShokLook()
{
    setColour (juce::PopupMenu::backgroundColourId, Palette::panel);
    setColour (juce::PopupMenu::textColourId, Palette::text);
    setColour (juce::PopupMenu::headerTextColourId, Palette::lime);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::lime);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
}

juce::Font ShokLook::getPopupMenuFont() { return Fonts::get().mono (12.0f, 1); }

void ShokLook::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Palette::panel);
    g.setColour (Palette::steel);
    g.drawRect (0, 0, width, height, 1);
}

void ShokLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, juce::Slider& s)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    const float radius = std::min (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    const bool off = (bool) s.getProperties().getWithDefault ("offAtZero", false) && pos < 0.004f;
    const float track = std::max (4.0f, radius * 0.22f);
    const float arcR = radius - track * 0.5f;

    juce::Path bg;
    bg.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::steel);
    g.strokePath (bg, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    const float angle = startAngle + pos * (endAngle - startAngle);
    if (pos > 0.001f && ! off)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (Palette::green);
        g.strokePath (val, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    const float discR = radius - track - 3.0f;
    g.setColour (Palette::disc);
    g.fillEllipse (c.x - discR, c.y - discR, discR * 2.0f, discR * 2.0f);

    juce::Path pointer;
    pointer.addRectangle (-1.5f, -discR + 2.0f, 3.0f, discR * 0.55f);
    g.setColour (off ? Palette::sub : Palette::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& l, float size)
    : label (l), knobSize (size)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (paramId == "kickrej" || paramId == "hatrej")
        slider.getProperties().set ("offAtZero", true);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    if (auto* p = state.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, state.getParameterRange (paramId).convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop ((int) knobSize).withSizeKeepingCentre ((int) knobSize, (int) knobSize));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    r.removeFromTop (knobSize + 2.0f);
    const bool off = (bool) slider.getProperties().getWithDefault ("offAtZero", false) && slider.getValue() < 0.5;
    text (g, label, Fonts::get().mono (8.0f), Palette::sub, r.removeFromTop (11.0f), juce::Justification::centred);
    const auto value = off ? juce::String ("OFF") : minus (slider.getTextFromValue (slider.getValue()).toUpperCase());
    text (g, value, Fonts::get().mono (11.0f, 1), off ? Palette::sub : Palette::text, r.removeFromTop (15.0f), juce::Justification::centred);
}

//==============================================================================
BarSlider::BarSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& l)
    : label (l)
{
    setSliderStyle (juce::Slider::LinearBar);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, state.getParameterRange (paramId).convertFrom0to1 (p->getDefaultValue()));
}

void BarSlider::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (bg);
    g.fillRect (r);
    g.setColour (fill);
    g.fillRect (r.withTop (r.getBottom() - 2.0f).withWidth (r.getWidth() * (float) valueToProportionOfLength (getValue())));
    auto inner = r.reduced (4.0f, 0.0f);
    text (g, label, Fonts::get().mono (9.0f, 1), ink, inner, juce::Justification::centredLeft);
    text (g, minus (getTextFromValue (getValue()).replace (" dB", "").replace (" st", "").replace ("%", "")),
          Fonts::get().mono (9.0f), ink, inner, juce::Justification::centredRight);
}

//==============================================================================
FaderBar::FaderBar (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& l, juce::Colour f)
    : label (l), fillColour (f)
{
    setSliderStyle (juce::Slider::LinearBar);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, state.getParameterRange (paramId).convertFrom0to1 (p->getDefaultValue()));
}

void FaderBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto top = r.removeFromTop (13.0f);
    text (g, label, Fonts::get().mono (10.0f, 1), Palette::text, top, juce::Justification::centredLeft);
    text (g, minus (getTextFromValue (getValue()).toUpperCase()), Fonts::get().mono (10.0f, 1), Palette::text, top, juce::Justification::centredRight);
    r.removeFromTop (2.0f);
    g.setColour (juce::Colours::black);
    g.fillRect (r);
    g.setColour (fillColour);
    g.fillRect (r.reduced (1.0f).withWidth ((r.getWidth() - 2.0f) * (float) valueToProportionOfLength (getValue())));
    g.setColour (Palette::steel);
    g.drawRect (r, 1.0f);
}

//==============================================================================
NoteSlider::NoteSlider (juce::AudioProcessorValueTreeState& state)
{
    setSliderStyle (juce::Slider::LinearBarVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (300);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, "midinote", *this);
    setTooltip ("MIDI note sent for each hit (drag up/down)");
}

void NoteSlider::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    text (g, "MIDI OUT", Fonts::get().mono (9.0f), Palette::sub, r.removeFromTop (12.0f));
    text (g, midiNoteLabel ((int) getValue()), Fonts::get().wide (18.0f), Palette::lime, r);
}

//==============================================================================
// Layer card

static const juce::Colour slotColours[numSlots] = { Palette::green, Palette::lime, Palette::chrome, Palette::cryoTxt };

LayerCard::LayerCard (ShellShokProcessor& p, int slot)
    : proc (p), index (slot),
      power ("power", [this] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool on)
      {
          g.setColour (on ? juce::Colours::black : (over ? Palette::steel.brighter (0.2f) : Palette::steel));
          g.fillRect (r);
          drawPowerIcon (g, r, on ? cardColour() : Palette::sub);
      })
{
    power.setClickingTogglesState (true);
    power.setTooltip ("Layer on/off");
    addAndMakeVisible (power);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, slotParamId (slot, "on"), power);
    power.onStateChange = [this] { repaint(); };

    const char* ids[4]    = { "gain", "pitch", "pan", "len" };
    const char* labels[4] = { "LVL", "PIT", "PAN", "LEN" };
    for (int i = 0; i < 4; ++i)
    {
        bars[(size_t) i] = std::make_unique<BarSlider> (proc.apvts, slotParamId (slot, ids[i]), labels[i]);
        addAndMakeVisible (*bars[(size_t) i]);
    }
    refresh();
}

juce::Colour LayerCard::cardColour() const { return slotColours[index]; }

void LayerCard::refresh()
{
    name = proc.getSlotName (index);
    tag = proc.getSlotTag (index);
    peaks = proc.getSlotPeaks (index);
    hasAudio = proc.slotHasAudio (index);
    repaint();
}

void LayerCard::tick()
{
    const int t = proc.getSlotTriggerCount (index);
    if (t != lastTrigger) { lastTrigger = t; flash = 1.0f; repaint(); }
    else if (flash > 0.0f) { flash = std::max (0.0f, flash - 0.15f); repaint(); }

    const bool live = power.getToggleState() && hasAudio;
    for (auto& b : bars)
    {
        b->bg   = live ? juce::Colours::black : Palette::disc;
        b->ink  = live ? juce::Colours::white : Palette::micro;
        b->fill = live ? cardColour() : Palette::steel;
    }
}

void LayerCard::resized()
{
    power.setBounds (getWidth() - 10 - 26, 8, 26, 26);
    auto row = juce::Rectangle<int> (10, getHeight() - 8 - 18, getWidth() - 20, 18);
    const int w = (row.getWidth() - 12) / 4;
    for (auto& b : bars)
    {
        b->setBounds (row.removeFromLeft (w));
        row.removeFromLeft (4);
    }
}

void LayerCard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool live = power.getToggleState() && hasAudio;
    const auto ink = live ? juce::Colours::black : Palette::sub;

    if (live)
    {
        g.setColour (cardColour());
        g.fillRect (r);
    }
    else
    {
        g.setColour (Palette::dead);
        g.fillRect (r);
        juce::Path border;
        border.addRectangle (r.reduced (0.5f));
        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, border, dashes, 2);
        g.setColour (juce::Colour (0xff3a3a40));
        g.fillPath (dashed);
    }
    if (flash > 0.0f && live)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f * flash));
        g.fillRect (r);
    }
    if (dragOver)
    {
        g.setColour (Palette::lime);
        g.drawRect (r, 3.0f);
    }

    const auto& f = Fonts::get();
    text (g, juce::String::charToString ((juce::juce_wchar) ('A' + index)), f.wide (24.0f), ink, { 10.0f, 8.0f, 24.0f, 26.0f });
    text (g, name.toUpperCase(), f.mono (11.0f, 2), ink, { 42.0f, 8.0f, r.getWidth() - 42.0f - 46.0f, 15.0f });
    text (g, tag.toUpperCase(), f.mono (8.0f, 1), ink, { 42.0f, 22.0f, r.getWidth() - 42.0f - 46.0f, 11.0f });

    // waveform overview, mirrored
    const auto wave = juce::Rectangle<float> (10.0f, 40.0f, r.getWidth() - 20.0f, 28.0f);
    if (! peaks.empty() && hasAudio)
    {
        juce::Path p;
        const int nb = (int) peaks.size();
        const float mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;
        p.startNewSubPath (wave.getX(), mid);
        for (int i = 0; i < nb; ++i)
            p.lineTo (wave.getX() + wave.getWidth() * (float) i / (float) (nb - 1), mid - peaks[(size_t) i] * half);
        for (int i = nb - 1; i >= 0; --i)
            p.lineTo (wave.getX() + wave.getWidth() * (float) i / (float) (nb - 1), mid + peaks[(size_t) i] * half);
        p.closeSubPath();
        g.setColour (live ? juce::Colours::black : juce::Colour (0xff3a3a40));
        g.fillPath (p);
    }
    else
    {
        g.setColour (juce::Colour (0xff3a3a40));
        g.fillRect (wave.withHeight (2.0f).withY (wave.getCentreY() - 1.0f));
        text (g, "DROP A WAV OR CLICK THE NAME", f.mono (8.0f), Palette::micro, wave.translated (0.0f, -10.0f), juce::Justification::centred);
    }
}

void LayerCard::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && e.y < 38 && e.x < getWidth() - 40)
        showMenu();
}

void LayerCard::showMenu()
{
    juce::PopupMenu factory;
    for (int d = 0; d < numDrums; ++d)
    {
        const juce::String n (getDrumPreset (d).name);
        factory.addItem (100 + d * 2, n + " CLOSE");
        factory.addItem (101 + d * 2, n + " ROOM");
    }
    juce::PopupMenu synth;
    for (int i = 0; i < getNumSynthSnares(); ++i)
        synth.addItem (200 + i, "SYNTH " + getSynthSnareName (i).toUpperCase());

    juce::PopupMenu m;
    m.addSectionHeader ("LAYER " + juce::String::charToString ((juce::juce_wchar) ('A' + index)));
    m.addItem (1, "LOAD SAMPLE FILE...");
    m.addSubMenu ("FACTORY", factory);
    m.addSubMenu ("SYNTH SNARES", synth);
    m.addSeparator();
    m.addItem (2, "CLEAR");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<LayerCard> (this)] (int result)
        {
            if (safe == nullptr || result == 0) return;
            auto& self = *safe;
            if (result == 1)
            {
                self.chooser = std::make_unique<juce::FileChooser> ("Load a one-shot", juce::File(), self.proc.formatManager.getWildcardForAllFormats());
                self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [safe] (const juce::FileChooser& fc)
                    {
                        if (safe != nullptr && fc.getResult().existsAsFile())
                            safe->loadFile (fc.getResult());
                    });
            }
            else if (result == 2)            self.proc.clearSlot (self.index);
            else if (result >= 200)          self.proc.loadSynthSnare (self.index, result - 200);
            else if (result >= 100)          self.proc.loadFactory (self.index, (result - 100) / 2, (result - 100) % 2 == 1);
        });
}

void LayerCard::loadFile (const juce::File& file)
{
    juce::String error;
    if (proc.loadSampleFile (index, file, error))
    {
        if (auto* p = proc.apvts.getParameter (slotParamId (index, "on")))
            p->setValueNotifyingHost (1.0f);
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "shellShoK", error);
    }
}

bool LayerCard::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() >= 1 && proc.formatManager.findFormatForFileExtension (juce::File (files[0]).getFileExtension()) != nullptr;
}

void LayerCard::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    if (! files.isEmpty()) loadFile (juce::File (files[0]));
    repaint();
}

//==============================================================================
// Content

Content::Content (ShellShokProcessor& p)
    : proc (p),
      prevPreset ("prev", [] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      { drawTriangle (g, r.withSizeKeepingCentre (8.0f, 10.0f), 0, over ? Palette::lime : Palette::text); }),
      nextPreset ("next", [] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      { drawTriangle (g, r.withSizeKeepingCentre (8.0f, 10.0f), 1, over ? Palette::lime : Palette::text); }),
      presetLabel ("preset", [this] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      {
          const auto& f = Fonts::get();
          const auto code = proc.getPresetName() == getDrumPreset (proc.getCurrentDrum()).name
                                ? juce::String (getDrumPreset (proc.getCurrentDrum()).code) : juce::String ("USR");
          auto x = r.getX() + 4.0f;
          text (g, code, f.mono (11.0f, 2), Palette::lime, { x, r.getY(), 40.0f, r.getHeight() });
          x += textW (f.mono (11.0f, 2), code) + 8.0f;
          const auto name = proc.getPresetName();
          text (g, name, f.mono (11.0f, 1), over ? Palette::lime : Palette::text, { x, r.getY(), 200.0f, r.getHeight() });
          x += textW (f.mono (11.0f, 1), name) + 8.0f;
          drawTriangle (g, { x, r.getCentreY() - 2.0f, 7.0f, 5.0f }, 2, Palette::sub);
      }),
      abA ("A", [this] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      {
          const bool active = proc.getAB() == 0;
          g.setColour (active ? Palette::lime : (over ? Palette::steel.brighter (0.2f) : Palette::steel));
          g.fillRect (r.withTrimmedRight (16.0f));
          text (g, "A", Fonts::get().wide (15.0f), active ? juce::Colours::black : Palette::chrome, r.withTrimmedRight (16.0f), juce::Justification::centred);
          const auto box = r.removeFromRight (16.0f);
          g.setColour (active ? juce::Colours::white : Palette::steel.darker (0.2f));
          g.fillRect (box);
          g.setColour (juce::Colours::black);
          if (active) g.fillEllipse (box.withSizeKeepingCentre (6.0f, 6.0f));
      }),
      abB ("B", [this] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      {
          const bool active = proc.getAB() == 1;
          g.setColour (active ? Palette::lime : (over ? Palette::steel.brighter (0.2f) : Palette::steel));
          g.fillRect (r);
          text (g, "B", Fonts::get().wide (15.0f), active ? juce::Colours::black : Palette::chrome, r, juce::Justification::centred);
      }),
      saveButton ("save", [] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
      {
          g.setColour (over ? Palette::steel.brighter (0.2f) : Palette::steel);
          g.fillRect (r);
          text (g, "SAVE", Fonts::get().wide (13.0f), Palette::chrome, r, juce::Justification::centred);
      }),
      listenButton ("listen", [] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool on)
      {
          g.setColour (on ? Palette::lime : (over ? juce::Colours::white : Palette::chrome));
          g.fillRect (r);
          text (g, "LISTEN", Fonts::get().mono (10.0f, 2), juce::Colours::black, r, juce::Justification::centred);
      }),
      noteSlider (p.apvts),
      learnButton ("learn", [this] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool down, bool)
      {
          const auto& f = Fonts::get();
          g.setColour (down ? Palette::lime.darker (0.15f) : (over ? Palette::lime.brighter (0.1f) : Palette::lime));
          g.fillRect (r);
          auto in = r.reduced (10.0f);
          const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
          if (proc.isLearning())
          {
              g.setColour (juce::Colours::black.withAlpha (0.14f));
              g.fillRect (r.withWidth (r.getWidth() * proc.getLearnProgress()));
              text (g, "LISTENING", f.wide (16.0f), juce::Colours::black, in.removeFromTop (20.0f));
              text (g, "KEEP THE TRACK PLAYING", f.mono (9.0f, 1), juce::Colours::black, in.removeFromTop (14.0f));
              text (g, juce::String (juce::roundToInt (proc.getLearnProgress() * 100.0f)) + "%", f.mono (9.0f, 2), juce::Colours::black, in.removeFromBottom (14.0f));
          }
          else if (now < learnMessageUntil)
          {
              text (g, "DONE", f.wide (18.0f), juce::Colours::black, in.removeFromTop (20.0f));
              g.setColour (juce::Colours::black);
              g.setFont (f.mono (9.0f, 1));
              g.drawFittedText (minus (learnMessage), in.toNearestInt(), juce::Justification::topLeft, 3);
          }
          else
          {
              text (g, "LEARN", f.wide (18.0f), juce::Colours::black, in.removeFromTop (20.0f));
              text (g, "PLAY 8 BARS.", f.mono (9.0f, 1), juce::Colours::black, in.removeFromTop (13.0f));
              text (g, "WE SET THE REST.", f.mono (9.0f, 1), juce::Colours::black, in.removeFromTop (13.0f));
              auto bottom = in.removeFromBottom (14.0f);
              g.setColour (juce::Colours::black);
              g.drawRect (bottom.withWidth (14.0f), 1.0f);
              text (g, "L", f.mono (8.0f, 1), juce::Colours::black, bottom.withWidth (14.0f), juce::Justification::centred);
              text (g, "START", f.mono (9.0f, 2), juce::Colours::black, bottom.withTrimmedLeft (20.0f));
          }
      })
{
    setWantsKeyboardFocus (true);

    for (auto* b : { &prevPreset, &nextPreset, &presetLabel, &abA, &abB, &saveButton, &listenButton, &learnButton })
        addAndMakeVisible (*b);
    prevPreset.onClick = [this] { selectDrum ((proc.getCurrentDrum() + numDrums - 1) % numDrums); };
    nextPreset.onClick = [this] { selectDrum ((proc.getCurrentDrum() + 1) % numDrums); };
    presetLabel.onClick = [this] { showPresetMenu(); };
    abA.onClick = [this] { proc.switchAB (0); repaint(); };
    abB.onClick = [this] { proc.switchAB (1); repaint(); };
    saveButton.onClick = [this] { savePreset(); };
    learnButton.onClick = [this] { if (! proc.isLearning()) proc.startLearn(); };
    prevPreset.setTooltip ("Previous drum preset (Q)");
    nextPreset.setTooltip ("Next drum preset (E)");
    learnButton.setTooltip ("Play 8 bars of the track: shellShoK sets the Floor for you (L)");

    listenButton.setClickingTogglesState (true);
    listenButton.setTooltip ("Hear what the detector hears");
    listenAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "listen", listenButton);

    for (int d = 0; d < numDrums; ++d)
    {
        drumButtons[(size_t) d] = std::make_unique<FlatButton> (getDrumPreset (d).name,
            [this, d] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
            {
                const bool active = proc.getCurrentDrum() == d;
                const auto bg = active ? Palette::lime : (over ? juce::Colours::white : Palette::chrome);
                auto noteBox = r.removeFromRight (30.0f);
                r.removeFromRight (2.0f);
                g.setColour (bg);
                g.fillRect (r);
                g.fillRect (noteBox);
                text (g, getDrumPreset (d).name, Fonts::get().mono (12.0f, 1), juce::Colours::black, r.withTrimmedLeft (10.0f));
                text (g, juce::String (getDrumPreset (d).midiNote), Fonts::get().mono (10.0f, 1), juce::Colours::black, noteBox, juce::Justification::centred);
            });
        drumButtons[(size_t) d]->onClick = [this, d] { selectDrum (d); };
        drumButtons[(size_t) d]->setTooltip ("Load the " + juce::String (getDrumPreset (d).name).toLowerCase() + " preset");
        addAndMakeVisible (*drumButtons[(size_t) d]);

        presetRows[(size_t) d] = std::make_unique<FlatButton> (juce::String ("preset") + juce::String (d),
            [this, d] (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool, bool)
            {
                const bool active = proc.getCurrentDrum() == d && proc.getPresetName() == getDrumPreset (d).name;
                if (active) { g.setColour (juce::Colours::white); g.fillRect (r); }
                else if (over) { g.setColour (Palette::steel); g.fillRect (r); }
                g.setColour (Palette::steel);
                g.fillRect (r.withTop (r.getBottom() - 1.0f));
                const auto& f = Fonts::get();
                text (g, getDrumPreset (d).code, f.mono (10.0f, 2), active ? juce::Colours::black : Palette::micro, r.withTrimmedLeft (8.0f).withWidth (34.0f));
                text (g, getDrumPreset (d).name, f.mono (10.0f, 1), active ? juce::Colours::black : Palette::chrome, r.withTrimmedLeft (44.0f));
            });
        presetRows[(size_t) d]->onClick = [this, d] { selectDrum (d); };
        addAndMakeVisible (*presetRows[(size_t) d]);
    }

    const std::pair<const char*, const char*> det[] = { { "sens", "SENS" }, { "floor", "FLOOR" }, { "retrig", "RETRIG" }, { "hpf", "LO CUT" },
                                                        { "lpf", "HI CUT" }, { "kickrej", "KICK REJ" }, { "hatrej", "HAT REJ" } };
    for (auto& [id, label] : det)
    {
        detectKnobs.push_back (std::make_unique<Knob> (proc.apvts, id, label, 42.0f));
        addAndMakeVisible (*detectKnobs.back());
    }

    for (int s = 0; s < numSlots; ++s)
    {
        cards[(size_t) s] = std::make_unique<LayerCard> (proc, s);
        addAndMakeVisible (*cards[(size_t) s]);
    }

    faderDry = std::make_unique<FaderBar> (proc.apvts, "dry", "ORIGINAL", Palette::chrome);
    faderWet = std::make_unique<FaderBar> (proc.apvts, "wet", "SAMPLES", Palette::green);
    addAndMakeVisible (*faderDry);
    addAndMakeVisible (*faderWet);
    const std::pair<const char*, const char*> bl[] = { { "dyn", "DYNAMICS" }, { "align", "ALIGN" }, { "drive", "DRIVE" } };
    for (auto& [id, label] : bl)
    {
        blendKnobs.push_back (std::make_unique<Knob> (proc.apvts, id, label, 48.0f));
        addAndMakeVisible (*blendKnobs.back());
    }
    addAndMakeVisible (noteSlider);

    history.assign (1000, DisplayPoint { -120.0f, std::numeric_limits<float>::quiet_NaN() });
    scratch.resize (4096);
}

void Content::resized()
{
    const auto& f = Fonts::get();

    // top bar
    const float wordW = textW (f.shoulders (28.0f), "shellSho") + textW (f.shoulders (28.0f), "K") + 4.0f + textW (f.mono (11.0f, 2), ".vst");
    pillLime = { 16.0f, 9.0f, 8.0f + 28.0f + 8.0f + wordW + 14.0f, 38.0f };
    const auto code = juce::String (getDrumPreset (proc.getCurrentDrum()).code);
    const float labelW = 4.0f + textW (f.mono (11.0f, 2), code) + 8.0f + textW (f.mono (11.0f, 1), proc.getPresetName()) + 8.0f + 7.0f + 6.0f;
    pillPreset = { pillLime.getRight(), 9.0f, 34.0f + labelW + 34.0f, 38.0f };
    prevPreset.setBounds (juce::Rectangle<float> (pillPreset.getX(), 9.0f, 34.0f, 38.0f).toNearestInt());
    presetLabel.setBounds (juce::Rectangle<float> (pillPreset.getX() + 34.0f, 9.0f, labelW, 38.0f).toNearestInt());
    nextPreset.setBounds (juce::Rectangle<float> (pillPreset.getRight() - 34.0f, 9.0f, 34.0f, 38.0f).toNearestInt());
    pillHits = { pillPreset.getRight(), 9.0f, 78.0f, 38.0f };
    pillLatency = { pillHits.getRight() + 1.0f, 9.0f, 86.0f, 38.0f };

    designedTop = { 988.0f, 10.0f, 96.0f, 36.0f };
    keyE = { 966.0f, 20.0f, 16.0f, 16.0f };
    saveButton.setBounds (892, 11, 64, 34);
    abB.setBounds (844, 11, 38, 34);
    abA.setBounds (782, 11, 52, 34);
    keyQ = { 756.0f, 20.0f, 16.0f, 16.0f };

    // drum column
    drumCard = { 16.0f, 56.0f, 196.0f, 96.0f };
    for (int d = 0; d < numDrums; ++d)
    {
        drumButtons[(size_t) d]->setBounds (36, 160 + d * 40, 176, 34);
        presetRows[(size_t) d]->setBounds (16, 346 + d * 24, 196, 24);
    }
    keyW = { 16.0f, 221.0f, 14.0f, 14.0f };
    keyS = { 16.0f, 239.0f, 14.0f, 14.0f };
    presetsHeader = { 16.0f, 322.0f, 196.0f, 18.0f };
    dropCard = { 16.0f, 488.0f, 196.0f, 56.0f };

    // impact
    impactCard = { 224.0f, 56.0f, 504.0f, 292.0f };
    display = { 234.0f, 100.0f, 484.0f, 236.0f };
    listenButton.setBounds (654, 66, 64, 26);
    waveStrip = { 224.0f, 356.0f, 504.0f, 66.0f };
    for (size_t i = 0; i < detectKnobs.size(); ++i)
        detectKnobs[i]->setBounds (224 + (int) i * 72, 430, 72, 74);

    // dot-matrix backdrop for the impact display, drawn once
    dotMatrix = juce::Image (juce::Image::ARGB, (int) display.getWidth(), (int) display.getHeight(), true);
    {
        juce::Graphics g (dotMatrix);
        g.fillAll (juce::Colour (0xff020402));
        g.setColour (Palette::green.withAlpha (0.06f));
        for (int y = 0; y < dotMatrix.getHeight(); y += 5)
            g.fillRect (0, y, dotMatrix.getWidth(), 2);
        g.setColour (Palette::green.withAlpha (0.35f));
        for (int y = 3; y < dotMatrix.getHeight(); y += 6)
            for (int x = 3; x < dotMatrix.getWidth(); x += 6)
                g.fillEllipse ((float) x - 0.9f, (float) y - 0.9f, 1.8f, 1.8f);
    }

    // payload
    for (int s = 0; s < numSlots; ++s)
        cards[(size_t) s]->setBounds (740, 86 + s * 118, 344, 110);

    // blend
    blendStrip = { 0.0f, 580.0f, W, 140.0f };
    noteSlider.setBounds (16, 640, 92, 40);
    faderDry->setBounds (126, 612, 422, 35);
    faderWet->setBounds (126, 657, 422, 35);
    for (size_t i = 0; i < blendKnobs.size(); ++i)
        blendKnobs[i]->setBounds (566 + (int) i * 62, 606, 48, 84);
    meterArea = { 756.0f, 604.0f, 24.0f, 92.0f };
    learnButton.setBounds (798, 604, 150, 92);
    designedBottom = { 966.0f, 598.0f, 118.0f, 104.0f };
}

void Content::selectDrum (int d)
{
    proc.applyDrumPreset (d);
    resized();
    repaint();
}

void Content::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("FACTORY");
    for (int d = 0; d < numDrums; ++d)
        m.addItem (1 + d, juce::String (getDrumPreset (d).code) + "  " + getDrumPreset (d).name, true,
                   proc.getCurrentDrum() == d && proc.getPresetName() == getDrumPreset (d).name);

    const auto folder = ShellShokProcessor::getUserPresetFolder();
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.sskpreset");
    files.sort();
    if (! files.isEmpty())
    {
        m.addSectionHeader ("YOURS");
        for (int i = 0; i < files.size() && i < 200; ++i)
            m.addItem (100 + i, files[i].getFileNameWithoutExtension().toUpperCase());
    }
    m.addSeparator();
    m.addItem (50, "SAVE PRESET AS...");
    m.addItem (51, "SHOW PRESETS FOLDER");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetLabel),
        [safe = juce::Component::SafePointer<Content> (this), files] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r >= 1 && r <= numDrums)    safe->selectDrum (r - 1);
            else if (r == 50)               safe->savePreset();
            else if (r == 51)               { ShellShokProcessor::getUserPresetFolder().createDirectory(); ShellShokProcessor::getUserPresetFolder().revealToUser(); }
            else if (r >= 100 && r - 100 < files.size())
            {
                safe->proc.loadUserPreset (files[r - 100]);
                safe->resized();
                safe->repaint();
            }
        });
}

void Content::savePreset()
{
    const auto folder = ShellShokProcessor::getUserPresetFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save shellShoK preset", folder.getChildFile ("My " + proc.getPresetName().toLowerCase() + ".sskpreset"), "*.sskpreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<Content> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto file = fc.getResult();
            if (file == juce::File()) return;
            if (! file.hasFileExtension ("sskpreset")) file = file.withFileExtension ("sskpreset");
            safe->proc.saveUserPreset (file);
            safe->resized();
            safe->repaint();
        });
}

bool Content::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toUpperCase (key.getTextCharacter());
    const int d = proc.getCurrentDrum();
    if (c == 'Q') { selectDrum ((d + numDrums - 1) % numDrums); return true; }
    if (c == 'E') { selectDrum ((d + 1) % numDrums); return true; }
    if (c == 'W') { selectDrum (std::max (0, d - 1)); return true; }
    if (c == 'S') { selectDrum (std::min (numDrums - 1, d + 1)); return true; }
    if (c == 'L') { if (! proc.isLearning()) proc.startLearn(); return true; }
    return false;
}

bool Content::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() >= 1 && proc.formatManager.findFormatForFileExtension (juce::File (files[0]).getFileExtension()) != nullptr;
}

void Content::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    int slot = proc.firstEmptySlot();
    for (const auto& path : files)
    {
        if (slot < 0) slot = 2; // all full: replace layer C
        juce::String error;
        if (proc.loadSampleFile (slot, juce::File (path), error))
        {
            if (auto* p = proc.apvts.getParameter (slotParamId (slot, "on")))
                p->setValueNotifyingHost (1.0f);
        }
        slot = proc.firstEmptySlot();
        if (slot < 0) break;
    }
    repaint();
}

void Content::tick()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    const int n = proc.readDisplay (scratch.data(), (int) scratch.size());
    for (int i = 0; i < n; ++i)
    {
        history[(size_t) historyWrite] = scratch[(size_t) i];
        historyWrite = (historyWrite + 1) % (int) history.size();
    }

    const int hc = proc.getHitCount();
    if (hc != lastHitCount)
    {
        lastHitCount = hc;
        pulse = 1.0f;
        lastHitTime = now;
        proc.getVelocityHistory (velocities);
        repaint (impactCard.toNearestInt());
        repaint (pillHits.toNearestInt());
    }
    else if (pulse > 0.0f)
    {
        pulse = std::max (0.0f, pulse - 0.06f);
        repaint (display.toNearestInt());
        if (now - lastHitTime > 2.9 && now - lastHitTime < 3.2) repaint (impactCard.toNearestInt());
    }

    for (int ch = 0; ch < 2; ++ch)
        meter[ch] = std::max (proc.takeOutputPeak (ch), meter[ch] * 0.86f);
    repaint (meterArea.expanded (2.0f).toNearestInt());
    if (n > 0) repaint (waveStrip.toNearestInt());

    if (const auto msg = proc.pollLearn(); msg.isNotEmpty())
    {
        learnMessage = msg;
        learnMessageUntil = now + 5.0;
    }
    if (proc.isLearning() || now < learnMessageUntil + 0.1)
        learnButton.repaint();

    const int sv = proc.slotsVersion.load();
    if (sv != lastSlotsVersion)
    {
        lastSlotsVersion = sv;
        for (auto& c : cards) c->refresh();
        repaint (juce::Rectangle<int> (740, 56, 344, 30));
    }
    const int pv = proc.presetVersion.load();
    if (pv != lastPresetVersion)
    {
        lastPresetVersion = pv;
        resized();
        repaint();
    }
    for (auto& c : cards) c->tick();
}

void Content::paint (juce::Graphics& g)
{
    g.fillAll (Palette::carbon);
    paintTopBar (g);
    paintDrumColumn (g);
    paintImpact (g);
    paintWaveStrip (g);
    paintPayloadHeader (g);
    paintBlend (g);
}

void Content::paintTopBar (juce::Graphics& g)
{
    const auto& f = Fonts::get();

    // lime segment: mark + wordmark
    {
        juce::Path pill;
        pill.addRoundedRectangle (pillLime.getX(), pillLime.getY(), pillLime.getWidth(), pillLime.getHeight(), 19.0f, 19.0f, true, false, true, false);
        g.setColour (Palette::lime);
        g.fillPath (pill);
        drawMark (g, { pillLime.getX() + 8.0f, pillLime.getCentreY() - 14.0f, 28.0f, 28.0f }, juce::Colours::black, juce::Colours::black, juce::Colours::black, false);
        float x = pillLime.getX() + 44.0f;
        const auto big = f.shoulders (28.0f);
        text (g, "shellSho", big, juce::Colours::black, { x, pillLime.getY(), 200.0f, pillLime.getHeight() });
        x += textW (big, "shellSho");
        const float kW = textW (big, "K") + 4.0f;
        g.setColour (juce::Colours::black);
        g.fillRect (juce::Rectangle<float> (x, pillLime.getY() + 7.0f, kW, 25.0f));
        text (g, "K", big, Palette::lime, { x, pillLime.getY(), kW, pillLime.getHeight() }, juce::Justification::centred);
        x += kW;
        text (g, ".vst", f.mono (11.0f, 2), juce::Colours::black, { x, pillLime.getY() + 6.0f, 40.0f, pillLime.getHeight() - 6.0f });
    }

    g.setColour (Palette::steel);
    g.fillRect (pillPreset);

    g.setColour (Palette::chrome);
    g.fillRect (pillHits);
    {
        // hits glyph: three stacked bars
        g.setColour (juce::Colours::black);
        for (int i = 0; i < 3; ++i)
            g.fillRect (juce::Rectangle<float> (pillHits.getX() + 12.0f, pillHits.getCentreY() - 5.0f + i * 4.0f, 9.0f, 2.0f));
        text (g, hitsLabel (proc.getHitCount()), f.mono (13.0f, 1), juce::Colours::black, pillHits.withTrimmedLeft (27.0f));
    }
    {
        juce::Path pill;
        pill.addRoundedRectangle (pillLatency.getX(), pillLatency.getY(), pillLatency.getWidth(), pillLatency.getHeight(), 19.0f, 19.0f, false, true, false, true);
        g.setColour (Palette::chrome);
        g.fillPath (pill);
        g.setColour (juce::Colours::black);
        g.drawEllipse (pillLatency.getX() + 12.0f, pillLatency.getCentreY() - 5.0f, 10.0f, 10.0f, 1.6f);
        g.fillEllipse (pillLatency.getX() + 15.5f, pillLatency.getCentreY() - 1.5f, 3.0f, 3.0f);
        text (g, juce::String (proc.getLatencyMs()) + "MS", f.mono (13.0f, 1), juce::Colours::black, pillLatency.withTrimmedLeft (28.0f));
    }

    drawKeycap (g, keyQ, "Q");
    drawKeycap (g, keyE, "E");
    text (g, "DESIGNED BY", f.mono (8.0f), Palette::sub, designedTop.withHeight (12.0f), juce::Justification::centredRight);
    text (g, "Later Works", f.serif (18.0f), Palette::text, designedTop.withTrimmedTop (12.0f), juce::Justification::centredRight);
}

void Content::paintDrumColumn (juce::Graphics& g)
{
    const auto& f = Fonts::get();
    const int d = proc.getCurrentDrum();

    g.setColour (Palette::green);
    g.fillRect (drumCard);
    auto header = drumCard.withHeight (34.0f).reduced (10.0f, 0.0f);
    text (g, "DRUM", f.wide (15.0f), juce::Colours::black, header);
    text (g, "0" + juce::String (d + 1) + " / 0" + juce::String (numDrums), f.mono (10.0f, 1), juce::Colours::black, header, juce::Justification::centredRight);
    g.setColour (juce::Colours::black);
    g.fillRect (juce::Rectangle<float> (drumCard.getX(), drumCard.getY() + 32.0f, drumCard.getWidth(), 2.0f));
    const auto body = drumCard.withTrimmedTop (34.0f);
    drawCross (g, body.getX() + 12.0f, body.getY() + 10.0f, juce::Colours::black);
    drawCross (g, body.getRight() - 12.0f, body.getY() + 10.0f, juce::Colours::black);
    drawCross (g, body.getX() + 12.0f, body.getBottom() - 10.0f, juce::Colours::black);
    drawCross (g, body.getRight() - 12.0f, body.getBottom() - 10.0f, juce::Colours::black);
    {
        auto icon = drumIcon (d);
        const auto target = body.withSizeKeepingCentre (44.0f, 44.0f);
        icon.applyTransform (juce::AffineTransform::scale (44.0f / 28.0f).translated (target.getX(), target.getY()));
        g.setColour (juce::Colours::black);
        g.strokePath (icon, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved));
    }

    drawKeycap (g, keyW, "W");
    drawKeycap (g, keyS, "S");

    text (g, "PRESETS", f.wide (13.0f), Palette::text, presetsHeader);
    text (g, "FACTORY " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " 4", f.mono (9.0f), Palette::sub, presetsHeader, juce::Justification::centredRight);
    g.setColour (Palette::steel);
    g.fillRect (juce::Rectangle<float> (16.0f, 345.0f, 196.0f, 1.0f));

    g.setColour (dropHover ? Palette::lime : Palette::chrome);
    g.fillRect (dropCard);
    {
        // 8x8 pixel motif
        static const char* rows[] = { "XX.XX.XX", "........", "..XXXX..", ".X.XX.X.", ".X.XX.X.", "..XXXX..", "........", "XX.XX.XX" };
        const float px = 36.0f / 8.0f;
        const float ox = dropCard.getX() + 10.0f, oy = dropCard.getCentreY() - 18.0f;
        g.setColour (juce::Colours::black);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (rows[y][x] == 'X') g.fillRect (juce::Rectangle<float> (ox + x * px, oy + y * px, px, px));
        text (g, "DROP WAVS", f.wide (11.0f), juce::Colours::black, { ox + 46.0f, oy + 2.0f, 140.0f, 16.0f });
        text (g, juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92")) + " INTO THE NEXT FREE LAYER", f.mono (8.0f, 1), juce::Colours::black, { ox + 46.0f, oy + 18.0f, 140.0f, 14.0f });
    }
    text (g, "SSK_DRUM_EST8", f.mono (7.0f), Palette::micro, { 16.0f, 552.0f, 196.0f, 9.0f });
    text (g, "[" + juce::String (getDrumPreset (d).name) + " " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " FACTORY WRITTEN]", f.mono (7.0f), Palette::micro, { 16.0f, 561.0f, 196.0f, 9.0f });
}

void Content::paintImpact (juce::Graphics& g)
{
    const auto& f = Fonts::get();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const bool locked = now - lastHitTime < 3.0;
    const auto& preset = getDrumPreset (proc.getCurrentDrum());

    g.setColour (Palette::panel);
    g.fillRect (impactCard);

    // header
    const auto title = "INCOMING: " + juce::String (preset.name);
    const auto tf = f.wide (17.0f);
    text (g, title, tf, Palette::lime, { 234.0f, 66.0f, 400.0f, 26.0f });
    const float tagX = 234.0f + textW (tf, title) + 10.0f;
    const auto tagText = locked ? juce::String ("LOCKED") : juce::String ("SEARCHING");
    const auto tagFont = f.mono (10.0f, 1);
    const auto tagRect = juce::Rectangle<float> (tagX, 71.0f, textW (tagFont, tagText) + 12.0f, 16.0f);
    g.setColour (locked ? Palette::green : Palette::chrome);
    g.fillRect (tagRect);
    text (g, tagText, tagFont, juce::Colours::black, tagRect, juce::Justification::centred);

    // display
    g.drawImageAt (dotMatrix, (int) display.getX(), (int) display.getY());
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (display.toNearestInt());
        const float cx = display.getX() + 242.0f, cy = display.getY() + 100.0f;
        auto ring = [&] (float r, juce::Colour c, float w)
        {
            g.setColour (c);
            g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, w);
        };
        const float boost = 0.5f + 0.5f * pulse;
        ring (108.0f, Palette::green.withAlpha (0.18f * boost + 0.05f), 2.0f);
        ring (84.0f, Palette::green.withAlpha (0.4f * boost + 0.1f), 3.0f);
        {
            juce::Path p;
            p.addEllipse (cx - 60.0f, cy - 60.0f, 120.0f, 120.0f);
            juce::Path dashed;
            const float dashes[] = { 70.0f, 10.0f, 40.0f, 10.0f, 120.0f, 12.0f };
            juce::PathStrokeType (6.0f).createDashedStroke (dashed, p, dashes, 6);
            g.setColour (Palette::green);
            g.fillPath (dashed, juce::AffineTransform::rotation (pulse * 0.6f, cx, cy));
        }
        ring (38.0f, Palette::lime, 8.0f);
        ring (20.0f, Palette::cryo, 8.0f);
        if (pulse > 0.0f)
        {
            const float r = 44.0f + (1.0f - pulse) * 90.0f;
            ring (r, Palette::lime.withAlpha (pulse), 3.0f);
        }
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f));
        g.fillRect (juce::Rectangle<float> (cx - 1.0f, display.getY(), 2.0f, 14.0f));
        g.fillRect (juce::Rectangle<float> (cx - 1.0f, cy + 72.0f, 2.0f, 14.0f));
        g.fillRect (juce::Rectangle<float> (cx - 122.0f, cy - 1.0f, 16.0f, 2.0f));
        g.fillRect (juce::Rectangle<float> (cx + 106.0f, cy - 1.0f, 16.0f, 2.0f));

        // pixel block
        g.setColour (Palette::green);
        const float bx = display.getX() + 404.0f, by = display.getY() + 10.0f;
        g.fillRect (juce::Rectangle<float> (bx, by, 14, 14));
        g.fillRect (juce::Rectangle<float> (bx + 28, by, 14, 14));
        g.fillRect (juce::Rectangle<float> (bx + 14, by + 14, 14, 7));
        g.fillRect (juce::Rectangle<float> (bx, by + 21, 42, 7));
        g.fillRect (juce::Rectangle<float> (bx + 14, by + 28, 14, 14));

        drawCornerSquare (g, display.getX() + 8.0f, display.getY() + 8.0f);
        drawCornerSquare (g, display.getRight() - 18.0f, display.getBottom() - 54.0f);

        // readouts
        const auto dim = juce::Colour (0xff9fe8b0);
        const float lx = display.getX() + 24.0f;
        text (g, "HITS", f.mono (9.0f), dim, { lx, display.getY() + 8.0f, 80.0f, 12.0f });
        text (g, hitsLabel (proc.getHitCount()), f.wide (26.0f), Palette::text, { lx, display.getY() + 20.0f, 140.0f, 30.0f });
        text (g, "PEAK", f.mono (9.0f), dim, { lx, display.getY() + 56.0f, 80.0f, 12.0f });
        const float pk = proc.getLastPeakDb();
        text (g, pk > -119.0f ? minus (juce::String (pk, 1)) + " DB" : juce::String ("--"), f.mono (12.0f, 1), Palette::text, { lx, display.getY() + 68.0f, 100.0f, 16.0f });

        const float rx = display.getRight() - 14.0f;
        text (g, "LAST 16", f.mono (9.0f), dim, { rx - 100.0f, display.getY() + 70.0f, 100.0f, 12.0f }, juce::Justification::centredRight);
        for (int i = 0; i < 16; ++i)
        {
            const float h = 48.0f * (float) velocities[i] / 127.0f;
            g.setColour (i == 15 ? juce::Colours::white : Palette::green);
            g.fillRect (juce::Rectangle<float> (rx - (16 - i) * 7.0f + 2.0f, display.getY() + 133.0f - h, 5.0f, h));
        }

        // status band
        const auto band = display.withTop (display.getBottom() - 40.0f);
        const bool hit = pulse > 0.15f;
        g.setColour (hit ? Palette::green : Palette::green.withAlpha (0.16f));
        g.fillRect (band);
        const auto bandTitle = hit ? juce::String ("HIT DETECTED!") : juce::String ("STANDING BY");
        const auto bandSub = hit ? "VELOCITY " + juce::String (proc.getLastVelocity()) + " " + juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x93"))
                                 : juce::String ("WAITING FOR A HIT");
        const auto bf = f.wide (20.0f);
        const auto sf = f.mono (10.0f, 1);
        const float total = textW (bf, bandTitle) + 14.0f + textW (sf, bandSub);
        float x = band.getCentreX() - total * 0.5f;
        const auto ink = hit ? juce::Colours::black : Palette::green;
        text (g, bandTitle, bf, ink, { x, band.getY(), textW (bf, bandTitle) + 2.0f, band.getHeight() });
        x += textW (bf, bandTitle) + 14.0f;
        text (g, bandSub, sf, ink, { x, band.getY(), textW (sf, bandSub) + 4.0f, band.getHeight() });
    }

    // knob row micro label
    text (g, "SSK_IMPACT_EST8 [" + juce::String (preset.name) + " MODE " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " BAND " + minus (preset.band) + " " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " STANDARD WRITTEN]",
          f.mono (7.0f), Palette::micro, { 224.0f, 512.0f, 504.0f, 9.0f });
}

void Content::paintWaveStrip (juce::Graphics& g)
{
    const auto& f = Fonts::get();
    g.setColour (Palette::chrome);
    g.fillRect (waveStrip);

    const auto area = waveStrip.reduced (0.0f, 4.0f);
    const int N = (int) history.size();
    auto yFor = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f) * area.getHeight(); };
    auto xFor = [&] (int i) { return area.getX() + area.getWidth() * (float) i / (float) (N - 1); };

    juce::Path p;
    p.startNewSubPath (area.getX(), area.getBottom());
    for (int i = 0; i < N; ++i)
        p.lineTo (xFor (i), yFor (history[(size_t) ((historyWrite + i) % N)].levelDb));
    p.lineTo (area.getRight(), area.getBottom());
    p.closeSubPath();
    g.setColour (juce::Colours::black);
    g.fillPath (p);

    g.setColour (Palette::cryo);
    for (int i = 0; i < N; ++i)
        if (! std::isnan (history[(size_t) ((historyWrite + i) % N)].hitDb))
            g.fillRect (juce::Rectangle<float> (xFor (i) - 1.5f, waveStrip.getY(), 3.0f, waveStrip.getHeight()));

    const float floorDb = proc.apvts.getRawParameterValue ("floor")->load();
    juce::Path line;
    line.startNewSubPath (area.getX(), yFor (floorDb));
    line.lineTo (area.getRight(), yFor (floorDb));
    juce::Path dashed;
    const float dashes[] = { 4.0f, 4.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dashes, 2);
    g.setColour (Palette::micro);
    g.fillPath (dashed);

    const auto label = "FLOOR " + minus (juce::String (juce::roundToInt (floorDb)));
    const auto lf = f.mono (9.0f, 1);
    const auto lr = juce::Rectangle<float> (waveStrip.getRight() - textW (lf, label) - 12.0f, waveStrip.getY() + 4.0f, textW (lf, label) + 6.0f, 12.0f);
    g.setColour (Palette::chrome);
    g.fillRect (lr);
    text (g, label, lf, juce::Colours::black, lr, juce::Justification::centred);
}

void Content::paintPayloadHeader (juce::Graphics& g)
{
    const auto& f = Fonts::get();
    text (g, "PAYLOAD", f.wide (15.0f), Palette::text, { 740.0f, 56.0f, 120.0f, 22.0f });
    int loaded = 0;
    for (int s = 0; s < numSlots; ++s)
        if (proc.slotHasAudio (s) && proc.apvts.getRawParameterValue (slotParamId (s, "on"))->load() > 0.5f) ++loaded;
    const auto tag = juce::String (loaded) + " / 4 LOADED";
    const auto tf = f.mono (10.0f, 1);
    const auto r = juce::Rectangle<float> (740.0f + textW (f.wide (15.0f), "PAYLOAD") + 10.0f, 59.0f, textW (tf, tag) + 12.0f, 16.0f);
    g.setColour (juce::Colours::white);
    g.fillRect (r);
    text (g, tag, tf, juce::Colours::black, r, juce::Justification::centred);
}

void Content::paintBlend (juce::Graphics& g)
{
    const auto& f = Fonts::get();
    g.setColour (Palette::panel);
    g.fillRect (blendStrip);
    g.setColour (Palette::steel);
    g.fillRect (blendStrip.withHeight (1.0f));

    text (g, "BLEND", f.wide (15.0f), Palette::text, { 16.0f, 600.0f, 100.0f, 20.0f });

    // output meter
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto bar = juce::Rectangle<float> (meterArea.getX() + ch * 14.0f, meterArea.getY(), 10.0f, meterArea.getHeight());
        g.setColour (Palette::disc);
        g.fillRect (bar);
        const float db = juce::Decibels::gainToDecibels (meter[ch], -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const auto lit = bar.withTop (bar.getBottom() - bar.getHeight() * frac);
        g.setGradientFill (juce::ColourGradient (Palette::green, bar.getX(), bar.getBottom(), juce::Colours::white, bar.getX(), bar.getY(), false));
        g.fillRect (lit);
        if (meter[ch] >= 0.99f)
        {
            g.setColour (Palette::cryo);
            g.fillRect (bar.withHeight (4.0f));
        }
    }

    // signature
    const auto r = designedBottom;
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (Palette::cryo.withAlpha (i == 0 ? 1.0f : (i == 1 ? 0.7f : 0.45f)));
        g.fillEllipse (r.getRight() - 22.0f * (3 - i) - 4.0f * (2 - i), r.getY(), 22.0f, 22.0f);
    }
    text (g, "DESIGNED BY", f.mono (8.0f), Palette::sub, { r.getX(), r.getY() + 30.0f, r.getWidth(), 12.0f }, juce::Justification::centredRight);
    text (g, "Later Works", f.serif (22.0f), Palette::text, { r.getX() - 20.0f, r.getY() + 42.0f, r.getWidth() + 20.0f, 26.0f }, juce::Justification::centredRight);
    text (g, "LATERWORKS.NET " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " v" + juce::String (JucePlugin_VersionString),
          f.mono (7.0f), Palette::micro, { r.getX() - 20.0f, r.getY() + 70.0f, r.getWidth() + 20.0f, 10.0f }, juce::Justification::centredRight);
}

//==============================================================================
ShellShokEditor::ShellShokEditor (ShellShokProcessor& p)
    : AudioProcessorEditor (p), content (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setBounds (0, 0, (int) W, (int) H);
    setResizable (true, true);
    setResizeLimits ((int) (W * 0.7f), (int) (H * 0.7f), (int) (W * 1.6f), (int) (H * 1.6f));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (W / H);
    setSize ((int) W, (int) H);
    startTimerHz (30);
}

ShellShokEditor::~ShellShokEditor()
{
    setLookAndFeel (nullptr);
}

void ShellShokEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::carbon);
}

void ShellShokEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / W));
}

void ShellShokEditor::timerCallback()
{
    content.tick();
}

} // namespace shellshok
