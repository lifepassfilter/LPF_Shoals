// Shoals — offline render test: every factory sound, every output format, MIDI gating,
// determinism and a rough CPU figure. Exits non-zero on failure.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include <iostream>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << std::endl;
    if (! ok) ++failures;
}

juce::File makeSample()
{
    const double sr = 44100.0;              // a rate different from the session's
    const int len = (int) (sr * 8.0);
    juce::AudioBuffer<float> b (2, len);
    juce::Random r (7);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / sr;
        const float tone = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * (110.0 + 30.0 * std::floor (t)) * t);
        const float burst = (std::fmod (t, 1.0) < 0.1 ? 0.2f : 0.0f) * (r.nextFloat() * 2.0f - 1.0f);
        b.setSample (0, i, tone + burst);
        b.setSample (1, i, 0.8f * tone - burst);
    }
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("shoals_test_sample.wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, len); }
    return f;
}

struct Result { float peak = 0; std::vector<double> rms; bool finite = true; };

Result render (ShoalsProcessor& p, double seconds, int channels, juce::MidiBuffer* firstBlockMidi = nullptr,
               juce::AudioBuffer<float>* keep = nullptr)
{
    const int block = 512;
    const int blocks = (int) (seconds * 48000.0 / block);
    juce::AudioBuffer<float> buf (channels, block);
    Result r; r.rms.assign ((size_t) channels, 0.0);
    if (keep) keep->setSize (channels, blocks * block);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0 && firstBlockMidi) midi = *firstBlockMidi;
        buf.clear();
        p.processBlock (buf, midi);
        for (int c = 0; c < channels; ++c)
        {
            const float* d = buf.getReadPointer (c);
            for (int i = 0; i < block; ++i)
            {
                if (! std::isfinite (d[i])) r.finite = false;
                r.peak = juce::jmax (r.peak, std::abs (d[i]));
                r.rms[(size_t) c] += (double) d[i] * d[i];
            }
            if (keep) keep->copyFrom (c, b * block, buf, c, 0, block);
        }
    }
    for (auto& v : r.rms) v = std::sqrt (v / (blocks * block));
    return r;
}

int sounding (const Result& r, double thr = 1.0e-4)
{
    int n = 0; for (auto v : r.rms) if (v > thr) ++n; return n;
}

void setP (ShoalsProcessor& p, const juce::String& id, float v) { p.setParam (id, v, false); }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto sampleFile = makeSample();

    ShoalsProcessor proc;
    proc.setPlayConfigDetails (0, shoals::kMaxOut, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    check (proc.loadSample (sampleFile), "loads a 44.1 kHz sample into a 48 kHz session");

    // ---- every factory sound, stereo
    std::cout << "Factory sounds: " << proc.numFactorySounds() << std::endl;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    double rendered = 0.0;
    int silent = 0, bad = 0;
    for (int i = 0; i < proc.numFactorySounds(); ++i)
    {
        proc.chooseFactory (i);
        const auto r = render (proc, 3.0, 2);
        rendered += 3.0;
        if (! r.finite || r.peak > 1.0f) ++bad;
        if (sounding (r) < 1)
        {
            ++silent; std::cout << "     silent: " << proc.currentName << " rms " << r.rms[0] << " grains " << proc.engine.viewActiveGrains << std::endl;
            for (int k = 0; k < 9; ++k)
            {
                auto& v = proc.engine.viewStreams[(size_t) k];
                std::cout << "       s" << k + 1 << " on " << v.on.load() << " lvl " << v.level.load() << " band " << v.band.load()
                          << " motion " << v.motion.load() << " loop " << v.loopStart.load() << "+" << v.loopLen.load() << " read " << v.read.load() << " rate " << v.rate.load() << std::endl;
            }
        }
    }
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    check (bad == 0, "every factory sound: finite, peak <= 1");
    check (silent == 0, "every factory sound makes sound");
    std::cout << "  CPU: " << juce::String (100.0 * ms / 1000.0 / rendered, 1) << " % of one core (48 kHz, stereo, average over the factory)" << std::endl;

    // ---- output formats
    proc.chooseFactory (0);
    setP (proc, "streams", 9);
    setP (proc, "spread", 1.0f);
    setP (proc, "gWidth", 0.5f);
    struct F { int choice; int ch; int minSounding; const char* name; };
    const F formats[] = {
        { 0, 2, 2, "Stereo" }, { 5, 8, 7, "8 speakers" }, { 8, 16, 14, "16 speakers" },
        { 9, 4, 4, "Ambisonics 1st" }, { 11, 16, 14, "Ambisonics 3rd" },
        { 13, 8, 6, "7.1" }, { 17, 12, 10, "7.1.4" }, { 18, 16, 13, "9.1.6" },
        { shoals::kStemsChoice, 20, 20, "Mix + stream stems (20 ch)" },
        { shoals::kPerChannelChoice, 9, 9, "One stream per channel (9 ch)" } };
    for (auto& f : formats)
    {
        setP (proc, "output", (float) f.choice);
        setP (proc, "placeBy", (float) shoals::PlaceEachStream);
        setP (proc, "height", (float) shoals::HSphere);
        setP (proc, "rotate", 45.0f);
        const auto r = render (proc, 6.0, 20);
        int extra = 0;
        for (int c = f.ch; c < 20; ++c) if (r.rms[(size_t) c] > 0.0) ++extra;
        check (r.finite && r.peak <= 1.0f && sounding (r) >= f.minSounding && extra == 0,
               juce::String (f.name) + ": " + juce::String (sounding (r)) + " of " + juce::String (f.ch) + " channels sound, none beyond");
    }
    setP (proc, "output", 0.0f);

    // ---- the heaviest case: dense grains, 3rd order Ambisonics
    {
        setP (proc, "output", 11.0f);
        setP (proc, "grainHz", 120.0f); setP (proc, "density", 6.0f); setP (proc, "glide", 0.0f);
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        render (proc, 4.0, 16);
        const double ms2 = juce::Time::getMillisecondCounterHiRes() - t1;
        std::cout << "  CPU: " << juce::String (100.0 * ms2 / 4000.0, 1) << " % of one core (9 streams, 120 grains/s each, density 6, Ambisonics 3rd order)" << std::endl;
        setP (proc, "grainHz", 0.0f); setP (proc, "density", 0.0f); setP (proc, "glide", 2.0f);
        setP (proc, "output", 0.0f);
    }

    // ---- stems: each stream alone on its own pair
    {
        setP (proc, "output", (float) shoals::kStemsChoice);
        for (int k = 1; k <= 9; ++k) setP (proc, "s" + juce::String (k) + "_level", k == 3 ? 0.0f : -60.0f);
        const auto r = render (proc, 4.0, 20);
        bool onlyThree = r.rms[6] > 1e-4 && r.rms[7] > 1e-4;
        for (int c = 2; c < 20; ++c) if ((c < 6 || c > 7) && r.rms[(size_t) c] > 1e-6) onlyThree = false;
        check (onlyThree && r.rms[0] > 1e-4, "stems: stream 3 alone on 7-8, and in the mix on 1-2");
        for (int k = 1; k <= 9; ++k) setP (proc, "s" + juce::String (k) + "_level", 0.0f);

        // solo: only stream 5 (pair 11-12); then mute stream 5 with no solo: its pair goes quiet, the others play
        setP (proc, "s5_solo", 1.0f);
        render (proc, 0.3, 20);
        auto rs = render (proc, 3.0, 20);
        bool onlyFive = rs.rms[10] > 1e-4 && rs.rms[11] > 1e-4;
        for (int c = 2; c < 20; ++c) if ((c < 10 || c > 11) && rs.rms[(size_t) c] > 1e-6) onlyFive = false;
        check (onlyFive, "solo: stream 5 alone on 11-12");
        setP (proc, "s5_solo", 0.0f);
        setP (proc, "s5_mute", 1.0f);
        render (proc, 0.3, 20);
        auto rm = render (proc, 3.0, 20);
        check (rm.rms[10] < 1e-6 && rm.rms[11] < 1e-6 && sounding (rm) >= 10, "mute: stream 5 silent, the others play");
        setP (proc, "s5_mute", 0.0f);
        setP (proc, "output", 0.0f);
    }

    // ---- Drone off: silent and resting without notes; a note wakes it; releasing fades out
    {
        setP (proc, "drone", 0.0f);
        setP (proc, "fadeOut", 0.2f);
        render (proc, 0.5, 2);                       // the fade out
        auto quiet = render (proc, 1.5, 2);
        check (sounding (quiet, 1.0e-6) == 0, "Drone off, no note: silent");
        check (proc.engine.viewAsleep.load(), "Drone off, no note: the engine rests");
        juce::MidiBuffer on; on.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0);
        auto played = render (proc, 2.0, 2, &on);
        check (sounding (played) == 2, "a note wakes it (G3 = a fifth up)");
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
        render (proc, 0.5, 2, &off);
        auto after = render (proc, 1.0, 2);
        check (sounding (after, 1.0e-6) == 0, "after Fade out: silent again");
        setP (proc, "drone", 1.0f);
    }

    // ---- extremes: everything at its limits stays finite
    {
        setP (proc, "speed", 100.0f); setP (proc, "jitter", 2.0f); setP (proc, "jump", 60.0f);
        setP (proc, "grainHz", 2000.0f); setP (proc, "density", 6.0f); setP (proc, "age", 100.0f);
        setP (proc, "distPM", 1.0f); setP (proc, "distance", 60.0f); setP (proc, "locAmount", 200.0f);
        setP (proc, "scan", -4.0f); setP (proc, "edges", (float) shoals::EdgeFold);
        setP (proc, "l1_on", 1.0f); setP (proc, "l1_depth", 48.0f); setP (proc, "l1_rate", 100.0f); setP (proc, "pitchCont", 1.0f);
        setP (proc, "glide", 0.0f);
        const auto r = render (proc, 3.0, 2);
        check (r.finite && r.peak <= 1.0f, "every control at its limit: finite, peak <= 1");
        setP (proc, "edges", (float) shoals::EdgeClamp); setP (proc, "speed", -100.0f);
        const auto r2 = render (proc, 2.0, 2);
        check (r2.finite && r2.peak <= 1.0f, "clamp edges, full speed backwards: finite");
    }

    // ---- the pad: nothing happens before a STORE; then it morphs between the stored corners
    {
        proc.chooseFactory (proc.findStart());
        setP (proc, "glide", 0.0f);
        setP (proc, "mRate", 1.0f);
        setP (proc, "padX", 0.3f); setP (proc, "padY", 0.3f);
        proc.updatePadNow();
        check (std::abs (proc.getParam ("mRate") - 1.0f) < 0.001f && ! proc.anyCornerStored(), "pad: nothing stored, moving it changes nothing");
        setP (proc, "padX", 0.0f); setP (proc, "padY", 0.0f);
        proc.updatePadNow();
        proc.storeCorner (0);                     // A: motion rate 1
        setP (proc, "mRate", 8.0f);
        setP (proc, "s2_rate", 50.0f);
        proc.storeCorner (3);                     // D: motion rate 8
        setP (proc, "padX", 0.0f); setP (proc, "padY", 0.0f);
        proc.updatePadNow();                      // (no move: stays)
        setP (proc, "padX", 0.001f);
        proc.updatePadNow();
        check (std::abs (proc.getParam ("mRate") - 1.0f) < 0.05f, "pad near A plays what was stored in A (motion rate " + juce::String (proc.getParam ("mRate"), 2) + ")");
        setP (proc, "lockPitch", 1.0f);
        setP (proc, "s1_semi", 5.0f);
        setP (proc, "padX", 1.0f); setP (proc, "padY", 1.0f);
        proc.updatePadNow();
        check (std::abs (proc.getParam ("mRate") - 8.0f) < 0.05f && std::abs (proc.getParam ("s2_rate") - 50.0f) < 0.5f, "pad in D plays what was stored in D");
        setP (proc, "padX", 0.5f); setP (proc, "padY", 0.5f);
        proc.updatePadNow();
        const float mid = proc.getParam ("mRate");
        check (mid > 1.0f && mid < 8.0f, "pad in the middle morphs between the stored corners (motion rate " + juce::String (mid, 2) + ")");
        check ((int) proc.getParam ("s1_semi") == 5, "Lock pitch: the pad leaves the streams' pitch alone");
        setP (proc, "lockPitch", 0.0f);
        proc.clearCorners();
        setP (proc, "glide", 2.0f);
        render (proc, 1.0, 2);
    }

    // ---- per stream Freeze and Hold; Tape pitch mode; LFO phase spread
    {
        proc.chooseFactory (proc.findStart());
        for (auto id : { "glide", "mvScan", "wSpeed", "wDens", "jitter", "jump" }) setP (proc, id, 0.0f);
        setP (proc, "streams", 4.0f);
        setP (proc, "speed", 60.0f);                  // the playhead travels
        setP (proc, "s1_frz", (float) shoals::FrzFreeze);
        setP (proc, "s2_frz", (float) shoals::FrzHold);
        render (proc, 1.0, 2);
        auto& v1 = proc.engine.viewStreams[0];
        auto& v2 = proc.engine.viewStreams[1];
        auto& v3 = proc.engine.viewStreams[2];
        const float a1 = v1.loopStart.load(), a3 = v3.loopStart.load(), r2 = v2.read.load(), r1 = v1.read.load();
        render (proc, 1.0, 2);
        const float d1 = std::abs (v1.loopStart.load() - a1), d3 = std::abs (v3.loopStart.load() - a3);
        check (d1 < 0.002f && d3 > 0.01f, "Freeze: stream 1's loop stays put (" + juce::String (d1, 4) + ") while stream 3 travels (" + juce::String (d3, 3) + ")");
        check (std::abs (v2.read.load() - r2) < 1.0e-5f && std::abs (v1.read.load() - r1) > 1.0e-4f, "Hold: stream 2's reading point stands still; stream 1 still scans");
        for (int k = 1; k <= 2; ++k) setP (proc, "s" + juce::String (k) + "_frz", 0.0f);
        setP (proc, "speed", 0.0f);

        // Tape: an octave down reads the loop at half speed
        setP (proc, "s3_oct", -1.0f);
        setP (proc, "pitchMode", (float) shoals::PitchWarp);
        render (proc, 0.5, 2);
        const float warpRatio = v3.scan.load() / juce::jmax (1.0e-6f, v1.scan.load()) * proc.getParam ("s1_scan") / juce::jmax (1.0e-6f, proc.getParam ("s3_scan"));
        setP (proc, "pitchMode", (float) shoals::PitchTape);
        render (proc, 0.5, 2);
        const float tapeRatio = v3.scan.load() / juce::jmax (1.0e-6f, v1.scan.load()) * proc.getParam ("s1_scan") / juce::jmax (1.0e-6f, proc.getParam ("s3_scan"));
        check (std::abs (warpRatio - 1.0f) < 0.02f && std::abs (tapeRatio - 0.5f) < 0.02f,
               "Tape: an octave down scans at half speed (warp " + juce::String (warpRatio, 2) + ", tape " + juce::String (tapeRatio, 2) + ")");
        const auto r = render (proc, 1.0, 2);
        check (r.finite && sounding (r) == 2, "Tape mode sounds");
        setP (proc, "pitchMode", 0.0f); setP (proc, "s3_oct", 0.0f);

        // Playhead LFO in Pos mode: phase 0 moves the streams together, phase 100 % moves them apart
        setP (proc, "l2_on", 1.0f); setP (proc, "phMode", 1.0f); setP (proc, "l2_posDepth", 0.5f); setP (proc, "l2_rate", 2.0f);
        setP (proc, "fitSample", 0.0f);
        auto spread = [&]
        {
            float lo = 1e9f, hi = -1e9f;
            for (int i = 0; i < 12; ++i)
            {
                render (proc, 0.05, 2);
                const float d = v2.loopStart.load() - v1.loopStart.load();
                lo = juce::jmin (lo, d); hi = juce::jmax (hi, d);
            }
            return hi - lo;
        };
        setP (proc, "l2_phase", 0.0f);
        render (proc, 0.3, 2);
        const float together = spread();
        setP (proc, "l2_phase", 100.0f);
        render (proc, 0.3, 2);
        const float apart = spread();
        check (together < 0.002f && apart > 0.01f, "LFO phase: streams move together at 0 %, apart at 100 % (" + juce::String (together, 4) + " / " + juce::String (apart, 3) + ")");
        setP (proc, "l2_on", 0.0f); setP (proc, "l2_phase", 0.0f); setP (proc, "fitSample", 1.0f);
        setP (proc, "streams", 9.0f); setP (proc, "glide", 2.0f);
    }

    // ---- Fit to sample: a 0.6 s sample with a sound spread over seconds
    {
        const double sr = 48000.0;
        const int len = (int) (sr * 0.6);
        juce::AudioBuffer<float> b (1, len);
        for (int i = 0; i < len; ++i) b.setSample (0, i, 0.4f * (float) std::sin (0.05 * i));
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("shoals_short.wav");
        f.deleteFile();
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
            if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, len); }
        }
        auto spanOf = [&proc]
        {
            float lo = 1e9f, hi = -1e9f;
            const int n = (int) proc.getParam ("streams");
            for (int k = 0; k < n; ++k)
            {
                auto& v = proc.engine.viewStreams[(size_t) k];
                lo = juce::jmin (lo, v.loopStart.load()); hi = juce::jmax (hi, v.loopStart.load() + v.loopLen.load());
            }
            return hi - lo;
        };
        proc.loadSample (f);
        for (int i = 0; i < proc.numFactorySounds(); ++i) if (proc.factoryCell (i).name == "Drift Wide Fifths") proc.chooseFactory (i);
        setP (proc, "glide", 0.0f);
        setP (proc, "fitSample", 0.0f);
        render (proc, 1.0, 2);
        const float spanOff = spanOf();
        setP (proc, "fitSample", 1.0f);
        const auto r = render (proc, 2.0, 2);
        const float spanOn = spanOf();
        check (spanOff > 1.5f && spanOn <= 1.0f, "Fit to sample: the streams' span goes from " + juce::String (spanOff, 1)
               + " to " + juce::String (spanOn, 2) + " sample lengths (fitted " + juce::String (proc.engine.viewFit.load(), 2) + " x)");
        check (r.finite && sounding (r) == 2, "Fit to sample: a 0.6 s sample sounds");
        f.deleteFile();
        proc.loadSample (sampleFile);
        setP (proc, "glide", 2.0f);
    }

    // ---- determinism: the same settings render the same samples
    {
        auto make = [&sampleFile] (juce::AudioBuffer<float>& out)
        {
            ShoalsProcessor p2;
            p2.setPlayConfigDetails (0, shoals::kMaxOut, 48000.0, 512);
            p2.prepareToPlay (48000.0, 512);
            p2.loadSample (sampleFile);
            p2.chooseFactory (3);
            render (p2, 2.0, 2, nullptr, &out);
        };
        juce::AudioBuffer<float> a, b;
        make (a); make (b);
        bool same = a.getNumSamples() == b.getNumSamples();
        for (int c = 0; c < 2 && same; ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
                if (std::abs (a.getSample (c, i) - b.getSample (c, i)) > 0.0f) { same = false; break; }
        check (same, "two instances with the same settings render the same samples");
    }

    sampleFile.deleteFile();
    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
