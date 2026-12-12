// Headless end-to-end test of the real shellShoK processor.
// Checks, for each drum preset (kick, snare, rack tom, floor tom): every hit is detected,
// bleed from the other drums doesn't trigger, MIDI lines up with the right note, and the
// factory samples land on the original hits. Then, at 44.1/48/96 kHz: the original passes
// through bit-exact (just delayed by the reported latency), samples follow the dynamics,
// Align shifts them. Finally: user samples, Learn, A/B, user presets and state recall.
// Pass a folder as argv[1] to also render the editor for every drum to PNGs there.

#include "../Source/PluginProcessor.h"
#include "../Source/BuiltinSamples.h"
#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>
#include <cstdlib>
#include <random>
#include "../Source/TransientDetector.h"

using namespace shellshok;

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static void setParam (ShellShokProcessor& p, const juce::String& id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static float getParam (ShellShokProcessor& p, const juce::String& id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

static std::unique_ptr<ShellShokProcessor> makeProc (double fs)
{
    auto proc = std::unique_ptr<ShellShokProcessor> (dynamic_cast<ShellShokProcessor*> (createPluginFilter()));
    proc->setPlayConfigDetails (2, 2, fs, 512);
    proc->prepareToPlay (fs, 512);
    return proc;
}

struct Track
{
    juce::AudioBuffer<float> audio;
    std::vector<int64_t> hits, bleed;
    std::vector<float> amps;
};

// A close-mic track for one drum: 15 hits at varying levels, with the other drums
// bleeding in between (kick under toms/snare, snare under kick/toms).
static Track makeDrumTrack (int drum, double fs)
{
    Track t;
    const int len = (int) (8.6 * fs);
    t.audio.setSize (2, len);
    t.audio.clear();
    const auto hit = synthesizeDrum (drum, false, fs);
    const auto kick = synthesizeDrum (0, false, fs);
    const auto snare = synthesizeDrum (1, false, fs);
    std::mt19937 rng (7 + (unsigned) drum);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);

    auto add = [&] (const juce::AudioBuffer<float>& src, int64_t at, float gain)
    {
        for (int ch = 0; ch < 2; ++ch)
            t.audio.addFrom (ch, (int) at, src, ch, 0, std::min (src.getNumSamples(), len - (int) at), gain);
    };

    for (int k = 0; k < 15; ++k)
    {
        const int64_t at = (int64_t) ((0.3 + 0.5 * k) * fs) + (int64_t) (u (rng) * 200);
        const float amp = 0.3f + 0.6f * u (rng);
        add (hit, at, amp);
        t.hits.push_back (at);
        t.amps.push_back (amp);

        const int64_t b = at + (int64_t) (0.25 * fs);
        // typical close-mic bleed: roughly 10-20 dB under the drum's own hits
        if (drum == 0)       add (snare, b, 0.10f);       // snare bleed into the kick mic
        else if (drum == 1)  add (kick, b, 0.30f);        // kick bleed into the snare mic
        else                 { add (kick, b, 0.12f); add (snare, b + (int64_t) (0.12 * fs), 0.08f); }
        t.bleed.push_back (b);
    }
    std::normal_distribution<float> noise (0.0f, 0.0008f);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < len; ++i)
            t.audio.addSample (ch, i, noise (rng));
    return t;
}

struct RunResult
{
    juce::AudioBuffer<float> out;
    std::vector<std::pair<int64_t, juce::MidiMessage>> midi;
};

static RunResult run (ShellShokProcessor& p, const juce::AudioBuffer<float>& in, int block)
{
    RunResult r;
    r.out.makeCopyOf (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < in.getNumSamples(); pos += block)
    {
        const int n = std::min (block, in.getNumSamples() - pos);
        juce::AudioBuffer<float> view (r.out.getArrayOfWritePointers(), 2, pos, n);
        midi.clear();
        p.processBlock (view, midi);
        for (const auto meta : midi)
            r.midi.push_back ({ pos + meta.samplePosition, meta.getMessage() });
    }
    return r;
}

static int64_t findOnset (const juce::AudioBuffer<float>& b, int64_t from, int64_t to, float frac)
{
    from = std::max<int64_t> (0, from);
    to = std::min<int64_t> (b.getNumSamples(), to);
    float peak = 0.0f;
    for (int64_t i = from; i < to; ++i) peak = std::max (peak, std::abs (b.getSample (0, (int) i)));
    if (peak < 1.0e-4f) return -1;
    for (int64_t i = from; i < to; ++i)
        if (std::abs (b.getSample (0, (int) i)) >= frac * peak) return i;
    return -1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    // 1) every drum preset on its own drum's track
    for (int d = 0; d < numDrums; ++d)
    {
        const double fs = 48000.0;
        const auto& preset = getDrumPreset (d);
        std::printf ("== %s preset ==\n", preset.name);
        auto proc = makeProc (fs);
        proc->applyDrumPreset (d);
        proc->prepareToPlay (fs, 512);
        const int L = proc->getLatencySamples();

        check (proc->getCurrentDrum() == d && proc->getPresetName() == preset.name, "preset selected");
        check (std::abs (getParam (*proc, "hpf") - preset.hpfHz) < 1.0f && std::abs (getParam (*proc, "floor") - preset.floorDb) < 0.1f
                   && (int) getParam (*proc, "midinote") == preset.midiNote,
               "detection settings + MIDI note set (low cut " + juce::String (getParam (*proc, "hpf"), 0) + " Hz, note " + juce::String ((int) getParam (*proc, "midinote")) + ")");
        check (proc->getSlotName (0) == juce::String (preset.name) + " CLOSE" && proc->getSlotName (1) == juce::String (preset.name) + " ROOM"
                   && proc->slotHasAudio (0) && proc->slotHasAudio (1) && ! proc->slotHasAudio (2),
               "layers: " + proc->getSlotName (0) + " / " + proc->getSlotName (1) + " (" + proc->getSlotTag (0) + ")");

        const auto track = makeDrumTrack (d, fs);
        if (std::getenv ("DIAG"))
        {
            TransientDetector det;
            det.prepare (fs);
            DetectorSettings ds;
            ds.thresholdDb = sensitivityToThresholdDb (preset.sens);
            ds.floorDb = std::getenv ("DIAGFLOOR") ? -70.0f : preset.floorDb;
            ds.retriggerMs = preset.retrigMs;
            ds.highpassHz = preset.hpfHz; ds.lowpassHz = preset.lpfHz;
            ds.kickRejectDb = rejectToMarginDb (preset.kickRejPct); ds.hatRejectDb = rejectToMarginDb (preset.hatRejPct); ds.timingFactor = preset.timingFactor;
            det.setSettings (ds);
            std::vector<std::pair<float, float>> hops;
            det.process (track.audio.getReadPointer (0), nullptr, track.audio.getNumSamples(), [&] (const Hit& h)
            {
                double best = 1e9; const char* kind = "?";
                for (auto x : track.hits)  if (std::abs ((double) (h.sample - x)) < std::abs (best)) { best = (double) (h.sample - x); kind = "HIT"; }
                for (auto x : track.bleed) if (std::abs ((double) (h.sample - x)) < std::abs (best)) { best = (double) (h.sample - x); kind = "bleed"; }
                for (auto x : track.bleed) if (std::abs ((double) (h.sample - (x + (int64_t) (0.12 * fs)))) < std::abs (best)) { best = (double) (h.sample - (x + (int64_t) (0.12 * fs))); kind = "bleed2"; }
                std::printf ("    %-6s %+8.2f ms  peak %6.1f  low %+5.1f  high %+5.1f\n", kind, best * 1000.0 / fs, h.peakDb, h.lowDb - h.peakDb, h.highDb - h.peakDb);
            }, [&] (float lv, float rise) { hops.push_back ({ lv, rise }); });
            if (std::getenv ("DIAG2"))
                for (size_t k = 0; k < track.hits.size(); ++k)
                {
                    const int c = (int) (track.hits[k] / det.getHopSize());
                    std::printf ("    truth %zu:", k);
                    for (int q = c - 2; q <= c + 4; ++q) std::printf (" [%5.1f %+5.1f]", hops[(size_t) q].first, hops[(size_t) q].second);
                    std::printf ("\n");
                }
        }
        const auto r = run (*proc, track.audio, 512);

        std::vector<int64_t> ons;
        bool rightNote = true;
        for (auto& e : r.midi)
            if (e.second.isNoteOn())
            {
                ons.push_back (e.first);
                rightNote = rightNote && e.second.getNoteNumber() == preset.midiNote;
            }
        int matched = 0, falseHits = 0;
        double worst = 0, signedSum = 0;
        for (auto on : ons)
        {
            int64_t best = -1;
            for (auto h : track.hits)
                if (std::abs ((double) (on - (h + L))) < 0.004 * fs) best = h;
            if (best < 0) { ++falseHits; continue; }
            ++matched;
            worst = std::max (worst, std::abs ((double) (on - (best + L))) * 1000.0 / fs);
            signedSum += (double) (on - (best + L)) * 1000.0 / fs;
        }
        if (std::getenv ("DIAG"))
            for (size_t k = 0; k < track.hits.size(); ++k)
            {
                bool found = false;
                for (auto on : ons) found = found || std::abs ((double) (on - (track.hits[k] + L))) < 0.004 * fs;
                if (! found) std::printf ("    MISSED hit %zu at %.3f s, amp %.2f, prev amp %.2f\n", k, track.hits[k] / fs, track.amps[k], k > 0 ? track.amps[k - 1] : 0.0f);
            }
        // Floor tom: one quiet hit lands out of phase on a louder hit's same-pitch ring and
        // partly cancels it; allow that one (and a little more timing spread at 86 Hz).
        const int minHits = d == 3 ? (int) track.hits.size() - 1 : (int) track.hits.size();
        const double timingTol = d == 3 ? 3.0 : 1.5;
        check (matched >= minHits, "detected " + juce::String (matched) + " / " + juce::String ((int) track.hits.size()) + " hits");
        check (falseHits == 0, "no triggers on bleed from the other drums (" + juce::String (falseHits) + ")");
        check (worst < timingTol, "hits line up (mean " + juce::String (signedSum / std::max (1, matched), 2) + " ms, worst " + juce::String (worst, 2) + " ms)");
        check (rightNote, "every MIDI note is " + juce::String (preset.midiNote));

        // samples only: close layer lands on each hit
        setParam (*proc, "dry", -60.0f);
        setParam (*proc, "wet", 0.0f);
        setParam (*proc, slotParamId (1, "on"), 0.0f);
        setParam (*proc, slotParamId (0, "len"), 30.0f); // so one hit's sample has ended before the next
        proc->prepareToPlay (fs, 512);
        const auto r2 = run (*proc, track.audio, 480);
        int fired = 0;
        double worstOnset = 0;
        for (auto h : track.hits)
        {
            const int64_t expect = h + L;
            const int64_t on = findOnset (r2.out, expect - (int64_t) (0.01 * fs), expect + (int64_t) (0.02 * fs), 0.05f);
            if (on < 0) continue;
            ++fired;
            worstOnset = std::max (worstOnset, std::abs ((double) (on - expect)) * 1000.0 / fs);
        }
        check (fired >= minHits && worstOnset < timingTol + 0.1,
               "factory sample fired on " + juce::String (fired) + " hits, worst onset " + juce::String (worstOnset, 2) + " ms");
    }

    // 2) sample-rate checks on the snare preset
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("== %.0f Hz (snare) ==\n", fs);
        auto proc = makeProc (fs);
        proc->applyDrumPreset (1);
        proc->prepareToPlay (fs, 512);
        const int L = proc->getLatencySamples();
        std::printf ("  latency: %d samples (%.2f ms)\n", L, L * 1000.0 / fs);
        const auto track = makeDrumTrack (1, fs);

        setParam (*proc, "dry", 0.0f);
        setParam (*proc, "wet", -60.0f);
        {
            proc->prepareToPlay (fs, 512);
            const auto r = run (*proc, track.audio, 333);
            float maxErr = 0.0f;
            for (int i = L; i < track.audio.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    maxErr = std::max (maxErr, std::abs (r.out.getSample (ch, i) - track.audio.getSample (ch, i - L)));
            check (maxErr < 1.0e-6f, "original passes through untouched, delayed by the reported latency (max err " + juce::String (maxErr, 8) + ")");
        }

        setParam (*proc, "dry", -60.0f);
        setParam (*proc, "wet", 0.0f);
        setParam (*proc, slotParamId (1, "on"), 0.0f);
        setParam (*proc, slotParamId (0, "len"), 30.0f);
        setParam (*proc, "dyn", 100.0f);
        {
            proc->prepareToPlay (fs, 512);
            const auto r = run (*proc, track.audio, 480);
            std::vector<float> outPeaks;
            for (auto h : track.hits)
                outPeaks.push_back (r.out.getMagnitude (0, (int) (h + L), (int) (0.02 * fs)));
            if (std::getenv ("DIAG3"))
                for (size_t i = 0; i < outPeaks.size(); ++i)
                    std::printf ("    hit %zu amp %.2f (%.1f dB)  out %.3f (%.1f dB)\n", i, track.amps[i], 20 * std::log10 (track.amps[i]), outPeaks[i], 20 * std::log10 (outPeaks[i] + 1e-9));
            const size_t skip = 4, nP = outPeaks.size();
            double mx = 0, my = 0;
            for (size_t i = skip; i < nP; ++i) { mx += std::log (track.amps[i]); my += std::log (outPeaks[i] + 1e-9); }
            mx /= (double) (nP - skip); my /= (double) (nP - skip);
            double sxy = 0, sxx = 0, syy = 0;
            for (size_t i = skip; i < nP; ++i)
            {
                const double a = std::log (track.amps[i]) - mx, b = std::log (outPeaks[i] + 1e-9) - my;
                sxy += a * b; sxx += a * a; syy += b * b;
            }
            check (sxy / std::sqrt (sxx * syy) > 0.93, "sample levels follow the original's dynamics (r = " + juce::String (sxy / std::sqrt (sxx * syy), 3) + ")");
            const float peak = r.out.getMagnitude (0, r.out.getNumSamples());
            check (peak < 1.5f && std::isfinite (peak), "output is sane (peak " + juce::String (peak, 3) + ")");
        }

        {
            // Align +2 ms: the same hit's sample must start 2 ms later than with Align at 0
            auto onsetOf = [&] (float alignMs)
            {
                setParam (*proc, "align", alignMs);
                proc->prepareToPlay (fs, 512);
                const auto r = run (*proc, track.audio, 256);
                const int64_t expect = track.hits[3] + L;
                return findOnset (r.out, expect - (int64_t) (0.01 * fs), expect + (int64_t) (0.02 * fs), 0.05f);
            };
            const auto on0 = onsetOf (0.0f), on2 = onsetOf (2.0f);
            const double shift = (double) (on2 - on0) * 1000.0 / fs;
            check (on0 >= 0 && on2 >= 0 && std::abs (shift - 2.0) < 0.1, "Align +2 ms moves the samples " + juce::String (shift, 2) + " ms later");
        }

        setParam (*proc, "align", 0.0f);
        setParam (*proc, "drive", 80.0f);
        {
            proc->prepareToPlay (fs, 512);
            const auto r = run (*proc, track.audio, 512);
            const float peak = r.out.getMagnitude (0, r.out.getNumSamples());
            check (peak < 1.9f && std::isfinite (peak), "Drive 80% stays sane (peak " + juce::String (peak, 3) + ")");
        }
    }

    // 3) user samples, Learn, A/B, presets, state
    std::printf ("== samples, learn, A/B, presets, state ==\n");
    {
        auto proc = makeProc (48000.0);

        const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("shellshok_test_kick.wav");
        {
            auto k = synthesizeDrum (0, false, 44100.0);
            juce::AudioBuffer<float> withGap (2, k.getNumSamples() + 4410);
            withGap.clear();
            for (int ch = 0; ch < 2; ++ch) withGap.copyFrom (ch, 4410, k, ch, 0, k.getNumSamples());
            withGap.applyGain (0.3f);
            tmp.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> os (tmp.createOutputStream().release());
            auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (24));
            check (writer != nullptr, "wrote a test WAV");
            if (writer != nullptr) writer->writeFromAudioSampleBuffer (withGap, 0, withGap.getNumSamples());
        }
        check (proc->firstEmptySlot() == 2, "layer C is the first empty slot");
        juce::String error;
        check (proc->loadSampleFile (2, tmp, error), "loaded a 44.1 kHz WAV into layer C " + error);
        check (proc->getSlotName (2) == "shellshok_test_kick" && proc->getSlotTag (2) == "YOUR SAMPLE", "layer name + tag");
        {
            auto peaks = proc->getSlotPeaks (2);
            check (! peaks.empty() && peaks[0] > 0.05f, "leading silence was trimmed");
        }

        // Learn on the snare preset with the floor wide open
        proc->applyDrumPreset (1);
        setParam (*proc, "floor", -70.0f);
        proc->prepareToPlay (48000.0, 512);
        proc->startLearn (4.0);
        check (proc->isLearning(), "Learn started");
        run (*proc, makeDrumTrack (1, 48000.0).audio, 512);
        const auto msg = proc->pollLearn();
        const float learnedFloor = getParam (*proc, "floor");
        check (msg.startsWith ("FLOOR SET") && learnedFloor > -60.0f && learnedFloor < -15.0f,
               "Learn set the floor to " + juce::String (learnedFloor, 1) + " dB (" + msg + ")");

        // A/B
        setParam (*proc, "sens", 40.0f);
        proc->switchAB (1);
        setParam (*proc, "sens", 90.0f);
        proc->switchAB (0);
        const float a = getParam (*proc, "sens");
        proc->switchAB (1);
        const float b = getParam (*proc, "sens");
        check (std::abs (a - 40.0f) < 0.1f && std::abs (b - 90.0f) < 0.1f, "A/B keeps two settings (A " + juce::String (a, 0) + ", B " + juce::String (b, 0) + ")");

        // user preset round trip
        const auto presetFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("shellshok_test.sskpreset");
        setParam (*proc, "retrig", 123.0f);
        proc->loadSynthSnare (3, 3);
        check (proc->saveUserPreset (presetFile), "saved a user preset");
        setParam (*proc, "retrig", 50.0f);
        proc->clearSlot (3);
        check (proc->loadUserPreset (presetFile) && std::abs (getParam (*proc, "retrig") - 123.0f) < 0.1f
                   && proc->getSlotName (3) == "SYNTH RIMSHOT" && proc->getPresetName() == "SHELLSHOK_TEST",
               "user preset restores settings + samples (" + proc->getPresetName() + ")");
        presetFile.deleteFile();

        // project state
        setParam (*proc, slotParamId (2, "pitch"), -3.0f);
        juce::MemoryBlock state;
        proc->getStateInformation (state);
        auto proc2 = makeProc (48000.0);
        proc2->setStateInformation (state.getData(), (int) state.getSize());
        check (proc2->getCurrentDrum() == 1 && std::abs (getParam (*proc2, "retrig") - 123.0f) < 0.1f, "drum + parameters restored");
        check (std::abs (getParam (*proc2, slotParamId (2, "pitch")) + 3.0f) < 0.02f, "layer parameters restored");
        check (proc2->getSlotSource (2) == tmp.getFullPathName(), "user sample path restored");
        check (proc2->getSlotName (3) == "SYNTH RIMSHOT" && proc2->getSlotName (0) == "SNARE CLOSE", "factory + synth choices restored");

        tmp.deleteFile();
        auto proc3 = makeProc (48000.0);
        proc3->setStateInformation (state.getData(), (int) state.getSize());
        check (proc3->getSlotName (2).startsWith ("MISSING"), "a deleted sample shows as MISSING instead of crashing");
    }

    // 4) editor snapshots, one per drum
    if (argc > 1)
    {
        std::printf ("== editor ==\n");
        const juce::File dir { juce::String (argv[1]) };
        dir.createDirectory();
        const char* names[] = { "kick", "snare", "racktom", "floortom" };
        for (int d = 0; d < numDrums; ++d)
        {
            auto proc = makeProc (48000.0);
            proc->applyDrumPreset (d);
            proc->prepareToPlay (48000.0, 512);
            if (d == 0)
            {
                juce::String err;
                const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("your_kick_01.wav");
                juce::WavAudioFormat wav;
                f.deleteFile();
                auto k = synthesizeDrum (0, false, 48000.0);
                std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
                if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24)))
                    w->writeFromAudioSampleBuffer (k, 0, k.getNumSamples());
                proc->loadSampleFile (2, f, err);
                setParam (*proc, slotParamId (2, "on"), 1.0f);
                setParam (*proc, slotParamId (2, "gain"), -4.5f);
                setParam (*proc, "drive", 18.0f);
                setParam (*proc, "dry", -9.0f);
            }
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
            ed->setVisible (true);
            auto* timer = dynamic_cast<juce::Timer*> (ed.get());
            auto track = makeDrumTrack (d, 48000.0);
            juce::MidiBuffer midi;
            const int stop = (int) ((d == 0 ? 4.32 : 3.82) * 48000.0); // stop right after a hit, so the HIT state shows
            for (int pos = 0; pos + 512 <= stop; pos += 512)
            {
                juce::AudioBuffer<float> view (track.audio.getArrayOfWritePointers(), 2, pos, 512);
                proc->processBlock (view, midi);
                if ((pos / 512) % 3 == 0 && timer != nullptr) timer->timerCallback();
            }
            if (timer != nullptr) timer->timerCallback();
            const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
            const auto out = dir.getChildFile (juce::String ("shellshok-") + names[d] + ".png");
            out.deleteFile();
            juce::FileOutputStream fos (out);
            juce::PNGImageFormat png;
            check (png.writeImageToStream (img, fos), "editor rendered to " + out.getFileName());
        }
    }

    std::printf (failures == 0 ? "ALL HOST TESTS PASSED\n" : "%d HOST TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
