// Shoals (Life Pass Filter) — granular engine: nine streams read one sample, each from its
// own small loop around a travelling playhead, moved by a motion system (swell, breathe, pulse,
// wave), Couple, Rest, Wander and four LFOs. Output from stereo to 20 channels.
// Original implementation. Header-only; depends on juce_audio_basics and Spatial.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <type_traits>
#include <vector>
#include "Spatial.h"

namespace shoals
{
constexpr int kStreams    = 9;
constexpr int kMaxGrains  = 128;
constexpr int kMaxOut     = 20;                              // mix 1-2 + nine stream pairs
constexpr int kLfos       = 4;
constexpr int kControl    = 32;                              // samples per control tick
constexpr int kStemsChoice      = Spatial::numOutputChoices; // mix on 1-2 + stream stems on 3-20
constexpr int kPerChannelChoice = kStemsChoice + 1;          // one stream per channel (9 ch)
constexpr int kNumOutputChoices = kStemsChoice + 2;
constexpr int kTableSize  = 1024;

enum MotionType   { MSwell = 0, MBreathe, MPulse, MWave };
enum Distribution { DistEven = 0, DistCluster, DistRandom };
enum ScanShape    { ScanRamp = 0, ScanTriangle, ScanRandom };
enum Edges        { EdgeClamp = 0, EdgeWrap, EdgeFold };
enum LfoShape     { LSine = 0, LPulse, LSaw, LSampleHold };
enum LfoIndex     { LfoPitch = 0, LfoPlayhead, LfoBottom, LfoTop };
enum PlaceBy      { PlaceSpread = 0, PlaceEachStream, PlaceLoop, PlaceReading, PlacePitch, PlaceTone };
enum Height       { HFlat = 0, HDome, HSphere, HPitch, HLevel, HOrder };
enum MotionSize   { SizeShort = 0, SizeMedium, SizeLong };
enum StreamFreeze { FrzOff = 0, FrzFreeze, FrzHold };
enum PitchMode    { PitchWarp = 0, PitchTape };

inline juce::StringArray motionTypeNames()   { return { "swell", "breathe", "pulse", "wave" }; }
inline juce::StringArray distributionNames() { return { "even", "cluster", "random" }; }
inline juce::StringArray scanShapeNames()    { return { "ramp", "triangle", "random" }; }
inline juce::StringArray edgesNames()        { return { "clamp", "wrap", "fold" }; }
inline juce::StringArray lfoShapeNames()     { return { "sine", "pulse", "saw", "s/h" }; }
inline juce::StringArray coupleAsNames()     { return { "object", "texture" }; }
inline juce::StringArray sizeNames()         { return { "short", "medium", "long" }; }
inline juce::StringArray playheadModeNames() { return { "Speed", "Pos" }; }
inline juce::StringArray freezeNames()       { return { "Off", "Freeze", "Hold" }; }
inline juce::StringArray pitchModeNames()    { return { "Warp", "Tape" }; }
inline juce::StringArray placeByNames()      { return { "Spread", "Each stream", "Loop position", "Reading point", "Pitch", "Tone" }; }
inline juce::StringArray heightNames()       { return { "Flat", "Dome", "Sphere", "Pitch", "Motion level", "Stream order" }; }
inline juce::StringArray outputNames()
{
    juce::StringArray a;
    for (int i = 0; i < Spatial::numOutputChoices; ++i) a.add (Spatial::outputNames[i]);
    a.add ("Mix + stream stems (20 ch)");
    a.add ("One stream per channel (9 ch)");
    return a;
}
inline int outputChannels (int choice)
{
    if (choice == kStemsChoice) return 20;
    if (choice == kPerChannelChoice) return 9;
    return Spatial::channelsFor (choice);
}

// Speed dial (-100..100 %) -> x the sample's own speed: 0 near the top, 1 x half way, 80 x at the end.
inline double speedFromPercent (double pct)
{
    const double a = std::abs (pct);
    if (a < 3.0) return 0.0;
    return (pct < 0 ? -1.0 : 1.0) * std::pow (80.0, (a - 50.0) / 50.0);
}

// Deterministic hashing (repeatable layouts from a seed)
inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float hash01 (int a, int b, int salt)
{
    return (float) (hash32 ((uint32_t) a * 0x9E3779B9U ^ hash32 ((uint32_t) b * 0x85ebca6bU + (uint32_t) salt * 0xc2b2ae35U)) >> 8)
           * (1.0f / 16777216.0f);
}

//==============================================================================
// Grain windows: 0 hann, 1 gauss, 2 triangle, 3 trapezoid, 4 perc. Shape 0..1 moves through them.
inline float windowBasis (int s, float x)
{
    const float pi = juce::MathConstants<float>::pi;
    switch (s)
    {
        case 1:
        {
            const float e = std::exp (-0.5f * (0.5f / 0.16f) * (0.5f / 0.16f));
            return juce::jmax (0.0f, (std::exp (-0.5f * ((x - 0.5f) / 0.16f) * ((x - 0.5f) / 0.16f)) - e) / (1.0f - e));
        }
        case 2: return 1.0f - std::abs (2.0f * x - 1.0f);
        case 3: return juce::jmin (1.0f, juce::jmin (x, 1.0f - x) / 0.12f);
        case 4: return x < 0.02f ? x / 0.02f : std::pow (1.0f - (x - 0.02f) / 0.98f, 3.0f);
        default: return 0.5f - 0.5f * std::cos (2.0f * pi * x);
    }
}
inline float windowShape (float x, float shape)
{
    const float sp = juce::jlimit (0.0f, 1.0f, shape) * 4.0f;
    const int s0 = juce::jmin ((int) sp, 3);
    const float f = sp - (float) s0;
    return windowBasis (s0, x) * (1.0f - f) + windowBasis (s0 + 1, x) * f;
}
inline juce::String shapeName (float shape)
{
    static const char* n[] = { "hann", "gauss", "triangle", "trapezoid", "perc" };
    return n[juce::jlimit (0, 4, juce::roundToInt (juce::jlimit (0.0f, 1.0f, shape) * 4.0f))];
}

//==============================================================================
// Everything that glides (Glide time) is a float in these two structs.
struct StreamGlide
{
    float semi = 0, oct = 0, cents = 0;
    float rate = 10, dens = 2, jit = 0, jump = 0;
    float width = 1, offset = 0, tone = 0, vol = 0.8f, shape = 0, scan = 1;
};

struct Glide
{
    float speed = 0, jitter = 0, jump = 0, distPM = 0, density = 0, grainHz = 0, scan = 1, shape = 0;
    float distance = 0.5f, locWidth = 0.5f, locAmount = 0;
    float mAmount = 1, mDrift = 0, mRate = 1, mRest = 0, couple = 0, cplVoices = 0.5f;
    float waveW = 4, waveDir = 0.5f, floor = 0;
    float mvVol = 1, mvScan = 0, mvDens = 0, mvTone = 0;
    float spread = 0, gWidth = 0, tone = 0, age = 0;
    float wTone = 0, wVol = 0, wDens = 0, wSpeed = 0;
    float lfoRate[kLfos] {}, lfoDepth[kLfos] {}, lfoCentre[kLfos] {};
    float lfoPosDepth = 0, lfoPosCentre = 0;
    StreamGlide s[kStreams];
};
static_assert (std::is_standard_layout<Glide>::value && sizeof (Glide) % sizeof (float) == 0, "Glide must be floats only");
constexpr int kGlideFloats = (int) (sizeof (Glide) / sizeof (float));

struct Params
{
    Glide g;
    bool  drone = true, freeze = false, freezeAll = false;
    float fadeIn = 0.05f, fadeOut = 0.5f, glide = 2.0f, outDb = 0.0f;
    int   streams = 9;
    float location = 0.0f;
    int   distribution = DistEven, locSeed = 1, scanShape = ScanRamp, edges = EdgeWrap;
    int   mType = MSwell, coupleAs = 0, mSize = SizeMedium;
    bool  lfoOn[kLfos] { false, false, false, false };
    int   lfoShape[kLfos] { 0, 0, 0, 0 };
    bool  pitchCont = false;
    int   playheadMode = 0;               // 0 Speed, 1 Pos
    float lfoSmooth = 0.0f;
    float levelDb[kStreams] {};
    bool  mute[kStreams] {}, solo[kStreams] {};
    int   frz[kStreams] {};                       // Off / Freeze (loop stays put) / Hold (reading point too)
    int   pitchMode = PitchWarp;
    bool  tapeGrains = false;                     // Tape: the grain clock follows the pitch too
    float lfoPhaseSpread[kLfos] {}, lfoRateVar[kLfos] {};
    int   lfoMask[kLfos] { 511, 511, 511, 511 };
    float az[kStreams] {}, el[kStreams] {};
    int   output = 0, placeBy = PlaceSpread, height = HFlat;
    float spWidth = 1.0f, scatter = 0.0f, rotate = 0.0f;
    bool  frontCentre = false, useCentre = true, lfe = false;
    bool  fitSample = true;
};

//==============================================================================
class Engine
{
public:
    Engine()
    {
        for (auto& a : viewGrainStream) a.store (-1);
        heldNotes.reserve (128);
        contRateMulK.fill (1.0f);
        buildTables();
    }

    void prepare (double sampleRate, int)
    {
        sr = sampleRate > 0 ? sampleRate : 48000.0;
        for (auto& g : grains) g.active = false;
        snapNext = true;
    }

    // Message thread: give the engine a new sample (any rate; plays at its own pitch).
    void setSample (juce::AudioBuffer<float>&& data, double fileRate)
    {
        juce::AudioBuffer<float> st (2, juce::jmax (1, data.getNumSamples()));
        st.clear();
        if (data.getNumChannels() > 0 && data.getNumSamples() > 0)
        {
            st.copyFrom (0, 0, data, 0, 0, data.getNumSamples());
            st.copyFrom (1, 0, data, juce::jmin (1, data.getNumChannels() - 1), 0, data.getNumSamples());
        }
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        sample = std::move (st);
        fileSr = fileRate > 0 ? fileRate : 44100.0;
        len = data.getNumSamples() > 4 ? data.getNumSamples() : 0;
        for (auto& g : grains) g.active = false;
        playhead = (double) lastLocation * len;
        hasSample.store (len > 0);
    }

    void reseed (uint32_t s) { rng = s ? s : 1u; }

    //--------------------------------------------------------------------------
    void process (juce::AudioBuffer<float>& io, const juce::MidiBuffer& midi, const Params& p)
    {
        const int n = io.getNumSamples();
        const int nch = io.getNumChannels();
        io.clear();
        const juce::SpinLock::ScopedTryLockType sl (sampleLock);
        if (! sl.isLocked() || len == 0)
        {
            handleMidiOnly (midi, p);
            return;
        }

        // ---- output format ------------------------------------------------
        if (p.output != lastOutput || p.frontCentre != lastFront || p.useCentre != lastCentre || p.lfe != lastLfe)
        {
            for (auto& g : grains) g.active = false;
            lastOutput = p.output; lastFront = p.frontCentre; lastCentre = p.useCentre; lastLfe = p.lfe;
        }
        const bool stems = p.output == kStemsChoice, perCh = p.output == kPerChannelChoice;
        if (! stems && ! perCh) format = Spatial::formatFor (p.output, p.frontCentre, p.useCentre, p.lfe);
        else format = Spatial::formatFor (0, false);       // stereo panning for the mix / stems
        const int fmtCh = stems ? 20 : perCh ? 9 : format.channels;
        nOut = juce::jlimit (1, kMaxOut, juce::jmin (fmtCh, nch));
        lfeCh = (! stems && ! perCh && format.kind == Spatial::Kind::surround && format.lfe && format.layout != nullptr)
                    ? format.layout->lfeChannel : -1;
        viewOutChannels.store (fmtCh);
        viewTrackChannels.store (nch);

        float* out[kMaxOut] {};
        for (int c = 0; c < nOut; ++c) out[c] = io.getWritePointer (c);

        auto midiIt = midi.begin();
        const float outGain = p.outDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (p.outDb);
        const float lfeA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 120.0 / sr));

        for (int i = 0; i < n; ++i)
        {
            // MIDI, sample accurate
            while (midiIt != midi.end() && (*midiIt).samplePosition <= i)
            {
                handleMidi ((*midiIt).getMessage(), p);
                ++midiIt;
            }

            // gate: Drone, or notes with Fade in / Fade out
            const bool open = p.drone || ! heldNotes.empty();
            if (open)  gateEnv = juce::jmin (1.0f, gateEnv + (p.fadeIn  <= 0.0005f ? 1.0f : (float) (1.0 / (p.fadeIn  * sr))));
            else       gateEnv = juce::jmax (0.0f, gateEnv - (p.fadeOut <= 0.0005f ? 1.0f : (float) (1.0 / (p.fadeOut * sr))));

            if (gateEnv <= 0.0f && ! open)
            {
                // resting: nothing runs, clocks wait; the next note wakes it without a click
                if (! asleep) { asleep = true; for (auto& g : grains) g.active = false; }
                continue;
            }
            if (asleep)
            {
                asleep = false;
                snapNext = true;          // a sound chosen during the pause is fully in place
                tickCounter = 0;
            }

            if (tickCounter <= 0) { controlTick (p); tickCounter = kControl; }
            --tickCounter;
            const float tickFrac = 1.0f - (float) tickCounter / (float) kControl;

            // spawn grains
            for (int k = 0; k < kStreams; ++k)
            {
                auto& st = streams[(size_t) k];
                if (! st.running) continue;
                // grain clock as a phase, so a rate change takes effect at once
                st.clock += (double) st.grainRate / sr;
                if (st.clock >= st.nextAt)
                {
                    spawnGrain (k, p);
                    st.clock -= st.nextAt;
                    if (st.clock > 1.0) st.clock = 0.0;
                    const double jit = juce::jlimit (0.0, 1.0, (double) st.jitTotal);
                    st.nextAt = juce::jmax (0.02, 1.0 + jit * 0.95 * (nextRand() * 2.0 - 1.0));
                }
            }

            // stream gains, interpolated across the tick
            float sg[kStreams];
            for (int k = 0; k < kStreams; ++k)
            {
                const auto& st = streams[(size_t) k];
                sg[k] = st.gainPrev + (st.gain - st.gainPrev) * tickFrac;
            }

            // continuous pitch (Pitch LFO / notes in "continuous") and Age wow & flutter

            float acc[kMaxOut] {};
            int active = 0;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                ++active;
                const float x = (float) g.age / (float) g.len;
                const float env = window (x, g.shape) * g.gain * sg[g.stream];
                float sL, sR;
                read (g.pos, p.edges, sL, sR);
                // tone: one-pole low-pass (darker) or high-pass (thinner, brighter)
                g.zL += (sL - g.zL) * g.toneA;
                g.zR += (sR - g.zR) * g.toneA;
                if (g.toneHp) { sL = (sL - g.zL) * g.toneGain; sR = (sR - g.zR) * g.toneGain; }
                else          { sL = g.zL; sR = g.zR; }
                sL *= env; sR *= env;
                for (int c = 0; c < nOut; ++c)
                    acc[c] += sL * g.gL[c] + sR * g.gR[c];
                g.pos += g.rate * (g.cont ? contRateMulK[(size_t) g.stream] * ageRateMul : ageRateMul);
                if (++g.age >= g.len) g.active = false;
            }
            viewActiveGrains = active;

            // Age: dropouts, scrape, darkening; then gate, output, LFE, safety limiter
            ageSample (p);
            const float gEnv = gateEnv * gateEnv * (3.0f - 2.0f * gateEnv);     // smooth fade curve
            const float post = gEnv * outGain * ageGain;
            float o[kMaxOut] {};
            float pk = 0.0f;
            for (int c = 0; c < nOut; ++c)
            {
                float v = acc[c];
                if (ageDark > 0.0f) { darkZ[c] += (v - darkZ[c]) * ageDarkA; v = v + (darkZ[c] - v) * ageDark; }
                v *= post;
                if (c == lfeCh)
                {
                    lfeZ1 += (v - lfeZ1) * lfeA;
                    lfeZ2 += (lfeZ1 - lfeZ2) * lfeA;
                    v = lfeZ2;
                }
                if (! std::isfinite (v)) v = 0.0f;
                o[c] = v;
                pk = juce::jmax (pk, std::abs (v));
            }
            const float lt = pk > 0.97f ? 0.97f / pk : 1.0f;
            limGain = lt < limGain ? lt : limGain + (1.0f - limGain) * limRel;
            viewLimiting = limGain < 0.95f;
            for (int c = 0; c < nOut; ++c) out[c][i] = o[c] * limGain;
            peakOut = juce::jmax (peakOut * 0.99995f, pk);
        }
        while (midiIt != midi.end()) { handleMidi ((*midiIt).getMessage(), p); ++midiIt; }
        viewAsleep.store (asleep);
        if (! asleep && ! p.freezeAll) rotation = (float) std::fmod (rotation + p.rotate * n / sr, 360.0);
        publishView (p);
    }

    //--------------------------------------------------------------------------
    // Display state (written by the audio thread, read by the editor)
    struct StreamView
    {
        std::atomic<float> loopStart { 0 }, loopLen { 0 }, read { 0 }, level { 0 }, motion { 0 }, band { 0 };
        std::atomic<float> az { 0 }, el { 0 }, scan { 0 }, widthSec { 0 }, rate { 0 };
        std::atomic<bool>  on { false };
        std::atomic<int>   frz { 0 };
    };
    std::array<StreamView, kStreams> viewStreams;
    std::array<std::atomic<int>, kMaxGrains>   viewGrainStream;   // -1 = free
    std::array<std::atomic<float>, kMaxGrains> viewGrainPos, viewGrainAz, viewGrainEl;
    std::array<std::atomic<float>, kLfos>      viewLfo;
    std::atomic<float> viewPlayhead { 0 }, viewSpeedX { 0 }, viewScanMin { 0 }, viewScanMax { 0 };
    std::atomic<float> viewSampleSeconds { 0 }, viewFit { 1 };
    std::atomic<int>   viewOutChannels { 2 }, viewTrackChannels { 2 }, viewNote { -1 };
    std::atomic<bool>  viewAsleep { false }, hasSample { false };
    std::atomic<float> viewPeak { 0 };
    int  viewActiveGrains = 0;
    bool viewLimiting = false;

private:
    //--------------------------------------------------------------------------
    struct Grain
    {
        bool   active = false, cont = false, toneHp = false;
        int    stream = 0, age = 0, len = 1;
        double pos = 0.0, rate = 1.0;
        float  gain = 1.0f, shape = 0.0f, toneA = 1.0f, toneGain = 1.0f, zL = 0, zR = 0, az = 0, el = 0;
        float  gL[kMaxOut] {}, gR[kMaxOut] {};
    };

    struct Noise   // smooth random walk in -1..1 (interpolated random targets)
    {
        float a = 0, b = 0, t = 1.0f, period = 3.0f;
        float value() const { const float s = t * t * (3.0f - 2.0f * t); return a + (b - a) * s; }
    };

    struct Stream
    {
        bool   running = false;
        double clock = 0.0, nextAt = 1.0;
        double centre = 0.0;          // loop centre, samples (may be outside the sample: edges decide)
        double offsetSm = 0.0;        // smoothed offset from the playhead (seconds) - streams slide
        bool   offsetInit = false;
        double anchor = 0.0;          // per stream Freeze: where the loop stays
        float  anchorMix = 0.0f;
        bool   frozen = false, anchorInit = false, holding = false, holdInit = false;
        double heldRead = 0.0;
        double loopLen = 1.0;         // samples
        double phase = 0.0, triPhase = 0.0, randPos = 0.5, randTarget = 0.5;
        double readPos = 0.0;         // samples
        double mPhase = 0.0;          // motion
        float  driftV = 0.0f;
        bool   resting = false;
        float  restLeft = 0.0f, restGain = 1.0f;
        float  raw = 0.0f, band = 0.0f, lvl = 0.0f;
        float  gain = 0.0f, gainPrev = 0.0f;
        float  grainRate = 10.0f, grainLen = 0.2f, jitTotal = 0.0f, jumpSec = 0.0f, scanX = 0.0f;
        float  toneNow = 0.0f, pitchNow = 0.0f, shapeNow = 0.0f, scanMul = 1.0f, densMul = 1.0f;
        float  azNow = 0.0f, elNow = 0.0f, msGain = 1.0f;
        Noise  wn[4];                 // wander: tone, volume, density, speed
        Noise  drift;
    };

    //--------------------------------------------------------------------------
    double nextRand() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (double) (rng >> 8) * (1.0 / 16777216.0); }
    float  nextRandF() { return (float) nextRand(); }

    void stepNoise (Noise& nz, float dt, float speed = 1.0f)
    {
        nz.t += dt * speed / nz.period;
        if (nz.t >= 1.0f)
        {
            nz.a = nz.b;
            nz.b = nextRandF() * 2.0f - 1.0f;
            nz.t = 0.0f;
            nz.period = 1.5f + 3.5f * nextRandF();
        }
    }

    //--------------------------------------------------------------------------
    void buildTables()
    {
        for (int i = 0; i <= kTableSize; ++i)
            for (int sh = 0; sh < 5; ++sh)
                table[(size_t) sh][(size_t) i] = windowBasis (sh, (float) i / (float) kTableSize);
    }

    float window (float x, float shape) const
    {
        const float fi = juce::jlimit (0.0f, 1.0f, x) * (float) kTableSize;
        const int   i0 = juce::jmin ((int) fi, kTableSize - 1);
        const float fr = fi - (float) i0;
        const float sp = juce::jlimit (0.0f, 1.0f, shape) * 4.0f;
        const int   s0 = juce::jmin ((int) sp, 3);
        const float sf = sp - (float) s0;
        const auto& a = table[(size_t) s0];
        const auto& b = table[(size_t) s0 + 1];
        const float va = a[(size_t) i0] + (a[(size_t) i0 + 1] - a[(size_t) i0]) * fr;
        const float vb = b[(size_t) i0] + (b[(size_t) i0 + 1] - b[(size_t) i0]) * fr;
        return va + (vb - va) * sf;
    }

    // map a sample index through the edge mode
    int64_t mapIndex (int64_t i, int edges) const
    {
        const int64_t L = len;
        if (i >= 0 && i < L) return i;
        if (edges == EdgeWrap)  { int64_t r = i % L; return r < 0 ? r + L : r; }
        if (edges == EdgeClamp) return i < 0 ? 0 : L - 1;
        const int64_t P = 2 * (L - 1);
        int64_t r = i % P; if (r < 0) r += P;
        return r < L ? r : P - r;
    }

    double mapPos (double x, int edges) const
    {
        const double L = (double) len;
        if (x >= 0.0 && x < L) return x;
        if (edges == EdgeWrap)  { double r = std::fmod (x, L); return r < 0 ? r + L : r; }
        if (edges == EdgeClamp) return juce::jlimit (0.0, L - 1.0, x);
        const double P = 2.0 * (L - 1.0);
        double r = std::fmod (x, P); if (r < 0) r += P;
        return r < L ? r : P - r;
    }

    void read (double pos, int edges, float& l, float& r) const
    {
        const double fl = std::floor (pos);
        const float t = (float) (pos - fl);
        const int64_t i1 = (int64_t) fl;
        const float* L = sample.getReadPointer (0);
        const float* R = sample.getReadPointer (1);
        int64_t i0, i2, i3, j1;
        if (i1 >= 1 && i1 < len - 2) { i0 = i1 - 1; i2 = i1 + 1; i3 = i1 + 2; j1 = i1; }
        else { i0 = mapIndex (i1 - 1, edges); j1 = mapIndex (i1, edges); i2 = mapIndex (i1 + 1, edges); i3 = mapIndex (i1 + 2, edges); }
        auto herm = [t] (float y0, float y1, float y2, float y3)
        {
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        };
        l = herm (L[i0], L[j1], L[i2], L[i3]);
        r = herm (R[i0], R[j1], R[i2], R[i3]);
    }

    //--------------------------------------------------------------------------
    void handleMidiOnly (const juce::MidiBuffer& midi, const Params& p)
    {
        for (const auto m : midi) handleMidi (m.getMessage(), p);
    }

    void handleMidi (const juce::MidiMessage& m, const Params&)
    {
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
            const bool wasSilent = heldNotes.empty() && gateEnv <= 0.0f;
            if (heldNotes.size() < 128) heldNotes.push_back (note);
            noteTarget = (float) (note - 60);           // C3 (MIDI 60) = original pitch
            if (wasSilent || asleep) notePitch = noteTarget;   // after a pause: start at its own pitch
            viewNote.store (note);
        }
        else if (m.isNoteOff())
        {
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
            if (! heldNotes.empty()) noteTarget = (float) (heldNotes.back() - 60);
            if (heldNotes.empty()) viewNote.store (-1);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            heldNotes.clear();
            viewNote.store (-1);
        }
    }

    //--------------------------------------------------------------------------
    static float lfoValue (int shape, float ph, float holdValue)
    {
        switch (shape)
        {
            case LPulse:      return ph < 0.5f ? 1.0f : -1.0f;
            case LSaw:        return 2.0f * ph - 1.0f;
            case LSampleHold: return holdValue;
            default:          return std::sin (ph * juce::MathConstants<float>::twoPi);
        }
    }

    void controlTick (const Params& p)
    {
        const float dt = (float) kControl / (float) sr;
        const bool hold = p.freezeAll;

        // ---- glide: every sound value moves toward its target in about Glide seconds
        {
            const float* tgt = reinterpret_cast<const float*> (&p.g);
            float* now = reinterpret_cast<float*> (&cur);
            const float a = (snapNext || p.glide <= 0.0005f) ? 1.0f : 1.0f - std::exp (-dt / (p.glide * 0.25f));
            // "0 = each stream's own" overrides: glide the weight, never the value through 0
            if (p.g.grainHz > 0.0f && hzW <= 0.0001f) cur.grainHz = p.g.grainHz;
            if (p.g.density > 0.0f && densW <= 0.0001f) cur.density = p.g.density;
            for (int i = 0; i < kGlideFloats; ++i)
            {
                now[i] += (tgt[i] - now[i]) * a;
                if (std::abs (tgt[i] - now[i]) < 1.0e-6f + 1.0e-5f * std::abs (tgt[i])) now[i] = tgt[i];
            }
            if (p.g.grainHz <= 0.0f) cur.grainHz = hzHold; else hzHold = cur.grainHz;
            if (p.g.density <= 0.0f) cur.density = densHold; else densHold = cur.density;
            hzW   += ((p.g.grainHz > 0.0f ? 1.0f : 0.0f) - hzW) * a;
            densW += ((p.g.density > 0.0f ? 1.0f : 0.0f) - densW) * a;
            if (hzW < 1.0e-4f) hzW = 0.0f;
            if (densW < 1.0e-4f) densW = 0.0f;
            notePitch += (noteTarget - notePitch) * a;
        }
        const bool snapped = snapNext;
        snapNext = false;

        // ---- LFOs: one shared clock (view, Playhead in Speed mode) and one per stream,
        // spread in phase (Phase) and in speed (Rate var), only on the streams chosen (mask)
        float lfo[kLfos] {};
        const float smA = p.lfoSmooth <= 0.001f ? 1.0f : 1.0f - std::exp (-dt / (p.lfoSmooth * 0.3f));
        const int nStreams = juce::jlimit (1, kStreams, p.streams);
        for (int i = 0; i < kLfos; ++i)
        {
            const int shape = p.lfoShape[i];
            float ph = lfoPhase[(size_t) i] + cur.lfoRate[i] * dt;
            if (ph >= 1.0f) { ph -= std::floor (ph); lfoHold[(size_t) i] = nextRandF() * 2.0f - 1.0f; }
            lfoPhase[(size_t) i] = ph;
            const float raw = p.lfoOn[i] ? lfoValue (shape, ph, lfoHold[(size_t) i]) : 0.0f;
            lfoSm[(size_t) i] += (raw - lfoSm[(size_t) i]) * smA;
            lfo[i] = lfoSm[(size_t) i];
            viewLfo[(size_t) i].store (p.lfoOn[i] ? lfo[i] : -2.0f);

            for (int k = 0; k < kStreams; ++k)
            {
                const float dev = (hash01 (k, i, 41) * 2.0f - 1.0f) * 0.5f;          // up to +/-50 %
                float& pk = lfoPhaseS[(size_t) i][(size_t) k];
                pk += cur.lfoRate[i] * (1.0f + p.lfoRateVar[i] * dev) * dt;
                if (pk >= 1.0f) { pk -= std::floor (pk); lfoHoldS[(size_t) i][(size_t) k] = nextRandF() * 2.0f - 1.0f; }
                float phk = pk + p.lfoPhaseSpread[i] * (float) k / (float) nStreams;
                phk -= std::floor (phk);
                const bool target = p.lfoOn[i] && ((p.lfoMask[i] >> k) & 1) != 0;
                const float rk = target ? lfoValue (shape, phk, lfoHoldS[(size_t) i][(size_t) k]) : 0.0f;
                float& sk = lfoSmS[(size_t) i][(size_t) k];
                sk += (rk - sk) * smA;
            }
        }
        // Pitch LFO per stream: swings around Centre by Depth; Bottom / Top drift move the low and high ends (octaves)
        for (int k = 0; k < kStreams; ++k)
        {
            float pitchLfo = 0.0f;
            if (p.lfoOn[LfoPitch] && ((p.lfoMask[LfoPitch] >> k) & 1) != 0)
            {
                const float v = lfoSmS[LfoPitch][(size_t) k];
                float lowEnd = -cur.lfoDepth[LfoPitch], highEnd = cur.lfoDepth[LfoPitch];
                if (p.lfoOn[LfoBottom]) lowEnd  += 12.0f * (cur.lfoDepth[LfoBottom] * lfoSmS[LfoBottom][(size_t) k] + cur.lfoCentre[LfoBottom]);
                if (p.lfoOn[LfoTop])    highEnd += 12.0f * (cur.lfoDepth[LfoTop] * lfoSmS[LfoTop][(size_t) k] + cur.lfoCentre[LfoTop]);
                pitchLfo = cur.lfoCentre[LfoPitch] + (v >= 0.0f ? v * highEnd : -v * lowEnd);
            }
            pitchLfoK[(size_t) k] = pitchLfo;
            contRateMulK[(size_t) k] = p.pitchCont ? std::pow (2.0f, (pitchLfo + notePitch) / 12.0f) : 1.0f;
        }

        // ---- playhead
        const double L = (double) len;
        if (std::abs (p.location - lastLocation) > 1.0e-6f || (snapped && ! playheadInit))
        {
            playhead = (double) p.location * L;
            lastLocation = p.location;
            playheadInit = true;
        }
        double speedX = cur.speed;
        if (p.pitchMode == PitchTape) speedX *= std::pow (2.0, (double) notePitch / 12.0);   // notes slow the tape down too
        if (p.lfoOn[LfoPlayhead] && p.playheadMode == 0)
            speedX = speedX * std::pow (2.0, (double) (cur.lfoDepth[LfoPlayhead] * lfo[LfoPlayhead])) + cur.lfoCentre[LfoPlayhead];
        if (p.freeze || hold) speedX = 0.0;
        playhead += speedX * fileSr * dt;
        playhead = std::fmod (playhead, L);
        if (playhead < 0.0) playhead += L;
        viewSpeedX.store ((float) speedX);
        const bool posLfo = p.lfoOn[LfoPlayhead] && p.playheadMode == 1;

        // ---- where the loops sit
        const int nAct = juce::jlimit (1, kStreams, p.streams);
        const float dpm = cur.distPM;
        const double distScale = dpm < 0.0f ? 1.0 + dpm : 1.0 + 3.0 * dpm;
        const double spacing = cur.distance;                  // seconds between neighbours
        const double amount = juce::jlimit (0.0f, 2.0f, cur.locAmount);
        const double lenSec = L / fileSr;
        for (int k = 0; k < kStreams; ++k)
        {
            const auto& sp = cur.s[k];
            const double fan = ((double) k - (nAct - 1) * 0.5) * spacing;
            double target = fan;
            if (p.distribution == DistCluster)
            {
                const double c1 = (hash01 (p.locSeed, 1, 11) * 2.0 - 1.0) * spacing * nAct * 0.5;
                const double c2 = (hash01 (p.locSeed, 2, 11) * 2.0 - 1.0) * spacing * nAct * 0.5;
                target = ((k % 2) ? c1 : c2) + (hash01 (p.locSeed, k, 12) * 2.0 - 1.0) * spacing * 0.25;
            }
            else if (p.distribution == DistRandom)
                target = (hash01 (p.locSeed, k, 13) * 2.0 - 1.0) * spacing * juce::jmax (1, nAct - 1) * 0.5;
            double off = fan + juce::jmin (1.0, amount) * (target - fan);
            if (amount > 1.0)   // reach beyond: anywhere across the whole sample at 200 %
            {
                const double anywhere = hash01 (p.locSeed, k, 14) * lenSec - playhead / fileSr;
                off += (amount - 1.0) * (anywhere - off);
            }
            const double posLfoSec = posLfo ? (double) (cur.lfoPosDepth * lfoSmS[LfoPlayhead][(size_t) k] + cur.lfoPosCentre) : 0.0;
            off = (off + sp.offset) * distScale + posLfoSec;

            // loop width: 0.5 = the streams' own sizes, lower toward a point, higher toward the whole sample
            double w = juce::jmax (0.002, (double) sp.width);
            const double lw = juce::jlimit (0.0f, 1.0f, cur.locWidth);
            if (lw < 0.5) w *= juce::jmax (0.004, lw / 0.5);
            else { const double u = (lw - 0.5) / 0.5; w += (lenSec - w) * u * u; }
            offRaw[k] = off;
            wRaw[k] = juce::jmin (w, lenSec);
        }

        // Fit to sample: when the streams reach further than the sample is long, everything
        // (places, loop widths, jumps) shrinks in proportion, so a short sample is read the way
        // a long one would be, never wrapping streams over each other.
        {
            double reach = 0.0;
            for (int k = 0; k < nAct; ++k)
                reach = juce::jmax (reach, std::abs (offRaw[k]) + wRaw[k] * 0.5 + (double) (cur.jump + cur.s[k].jump));
            const double room = lenSec * 0.95;
            const double target = (p.fitSample && reach * 2.0 > room) ? room / (reach * 2.0) : 1.0;
            const double fa = 1.0 - std::exp (-dt / 0.25);
            fitScale = snapped ? target : fitScale + (target - fitScale) * fa;
            viewFit.store ((float) fitScale);
        }
        for (int k = 0; k < kStreams; ++k)
        {
            auto& st = streams[(size_t) k];
            const double off = offRaw[k] * fitScale;
            const double slideA = 1.0 - std::exp (-dt / juce::jmax (0.08, (double) p.glide * 0.25));
            if (! st.offsetInit || snapped) { st.offsetSm = off; st.offsetInit = true; }
            else if (! hold) st.offsetSm += (off - st.offsetSm) * slideA;
            st.loopLen = juce::jlimit (16.0, L, juce::jmax (0.002, wRaw[k] * fitScale) * fileSr);
            const double follow = playhead + st.offsetSm * fileSr;
            // per stream Freeze / Hold: the loop stays where it is in the sample
            const bool frozen = p.frz[k] != FrzOff;
            if (frozen && ! st.frozen) st.anchor = st.anchorInit ? st.centre : follow;
            st.frozen = frozen;
            st.anchorInit = true;
            // freezing is immediate (the anchor is where the loop is); unfreezing slides back
            const float fzA = snapped ? 1.0f : 1.0f - std::exp (-dt / 0.3f);
            if (frozen) st.anchorMix = 1.0f;
            else st.anchorMix -= st.anchorMix * fzA;
            if (st.anchorMix < 1.0e-4f) st.anchorMix = 0.0f;
            double diff = st.anchor - follow;
            if (p.edges == EdgeWrap) { diff = std::fmod (diff, L); if (diff > L * 0.5) diff -= L; if (diff < -L * 0.5) diff += L; }
            st.centre = follow + diff * st.anchorMix;
            viewStreams[(size_t) k].frz.store (p.frz[k]);
        }

        // ---- motion: every stream rises and falls on its own
        static const double sizePeriod[3] = { 3.0, 9.0, 27.0 };
        const double basePeriod = sizePeriod[juce::jlimit (0, 2, p.mSize)];
        if (! hold) wavePos += (double) cur.waveDir * cur.mRate * 0.5 * dt;
        float raws[kStreams] {}, lv[kStreams] {};
        for (int k = 0; k < kStreams; ++k)
        {
            auto& st = streams[(size_t) k];
            if (! hold)
            {
                stepNoise (st.drift, dt, 1.0f + 4.0f * cur.mDrift);
                const double ratio = 0.62 + 0.76 * hash01 (k, 7, 21);       // each stream its own loop length
                const double f = cur.mRate / (basePeriod * ratio) * std::pow (2.0, 1.5 * cur.mDrift * st.drift.value());
                st.mPhase += f * dt;
                st.mPhase -= std::floor (st.mPhase);
            }
            const double ph = st.mPhase + hash01 (k, 3, 22);                  // spread the start phases
            const float c = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * ph));
            float m = 1.0f;
            switch (p.mType)
            {
                case MSwell:   m = std::pow (c, 1.5f); break;
                case MBreathe: m = 0.3f + 0.7f * c; break;
                case MPulse:
                {
                    const float x = (float) (ph - std::floor (ph));
                    m = x < 0.06f ? x / 0.06f : std::exp (-(x - 0.06f) * 9.0f);
                    break;
                }
                case MWave:
                {
                    double d = std::fmod ((double) k - wavePos, (double) nAct);
                    if (d < 0) d += nAct;
                    d = juce::jmin (d, nAct - d);
                    const double half = juce::jmax (0.5, (double) cur.waveW * 0.5);
                    m = d < half ? (float) (0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * d / half)) : 0.0f;
                    break;
                }
                default: break;
            }
            raws[k] = m;
        }
        // Floor (swell): fill the valleys, lifting the streams nearest their peak
        if (p.mType == MSwell && cur.floor > 0.001f)
        {
            float sum = 0.0f, wsum = 0.0f, wts[kStreams] {};
            for (int k = 0; k < nAct; ++k)
            {
                sum += raws[k];
                const double ph = streams[(size_t) k].mPhase + hash01 (k, 3, 22);
                const float c = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * ph));
                wts[k] = c * c * c * c + 1.0e-4f; wsum += wts[k];
            }
            const float want = cur.floor * (float) nAct * 0.45f;
            if (sum < want)
                for (int k = 0; k < nAct; ++k) raws[k] = juce::jmin (1.0f, raws[k] + (want - sum) * wts[k] / wsum);
        }
        for (int k = 0; k < kStreams; ++k)
        {
            auto& st = streams[(size_t) k];
            float m = 1.0f - cur.mAmount * (1.0f - raws[k]);
            // Rest: quiet stretches
            if (! hold)
            {
                if (cur.mRest > 0.01f)
                {
                    if (st.resting) { st.restLeft -= dt; if (st.restLeft <= 0.0f) st.resting = false; }
                    else if (nextRandF() < dt / (cur.mRest * 2.5f + 1.0f))
                    {
                        st.resting = true;
                        st.restLeft = cur.mRest * (0.4f + 1.2f * nextRandF());
                    }
                }
                else st.resting = false;
                st.restGain += ((st.resting ? 0.0f : 1.0f) - st.restGain) * (1.0f - std::exp (-dt / 0.4f));
            }
            st.raw = m;
            lv[k] = k < nAct ? m * st.restGain : 0.0f;
        }
        // Couple: fill toward / thin to Cpl voices streams
        if (std::abs (cur.couple) > 0.001f && nAct > 1)
        {
            const float target = 1.0f + cur.cplVoices * (float) (nAct - 1);
            float sum = 0.0f;
            for (int k = 0; k < nAct; ++k) sum += lv[k];
            int order[kStreams];
            for (int k = 0; k < nAct; ++k) order[k] = k;
            if (cur.couple > 0.0f && sum < target)
            {
                float deficit = (target - sum) * cur.couple;
                if (p.coupleAs == 0)   // object: the strongest quiet streams come up, one after another
                {
                    std::sort (order, order + nAct, [&] (int a, int b) { return lv[a] > lv[b]; });
                    for (int j = 0; j < nAct && deficit > 0.0f; ++j)
                    {
                        const int k = order[j];
                        const float add = juce::jmin (1.0f - lv[k], deficit);
                        lv[k] += add; deficit -= add;
                    }
                }
                else for (int k = 0; k < nAct; ++k) lv[k] = juce::jmin (1.0f, lv[k] + deficit / (float) nAct);
            }
            else if (cur.couple < 0.0f && sum > target)
            {
                float excess = (sum - target) * -cur.couple;
                if (p.coupleAs == 0)   // object: the quieter loud streams are held down, the loudest stay
                {
                    std::sort (order, order + nAct, [&] (int a, int b) { return lv[a] < lv[b]; });
                    for (int j = 0; j < nAct && excess > 0.0f; ++j)
                    {
                        const int k = order[j];
                        const float cut = juce::jmin (lv[k], excess);
                        lv[k] -= cut; excess -= cut;
                    }
                }
                else { const float s = (sum - excess) / sum; for (int k = 0; k < nAct; ++k) lv[k] *= s; }
            }
        }

        // ---- per stream values for this tick
        bool audible[kStreams], anySolo = false;
        for (int k = 0; k < nAct; ++k) anySolo = anySolo || p.solo[k];
        for (int k = 0; k < kStreams; ++k) audible[k] = anySolo ? p.solo[k] : ! p.mute[k];
        const float msA = 1.0f - std::exp (-dt / 0.012f);
        const float jitGlobal = cur.jitter;
        float scanMin = 1.0e9f, scanMax = -1.0e9f;
        for (int k = 0; k < kStreams; ++k)
        {
            auto& st = streams[(size_t) k];
            const auto& sp = cur.s[k];
            const bool on = k < nAct;
            st.band += (lv[k] - st.band) * (1.0f - std::exp (-dt / 0.06f));
            const float lvl = st.band;

            if (! hold) for (int w = 0; w < 4; ++w) stepNoise (st.wn[w], dt, 0.35f);
            const float wTone = cur.wTone * st.wn[0].value();
            const float wVol  = cur.wVol  * 0.8f * st.wn[1].value();
            const float wDens = std::pow (4.0f, cur.wDens * st.wn[2].value());
            const float wSpd  = cur.wSpeed * 2.0f * st.wn[3].value();

            float motionGain = cur.mvVol >= 0.0f ? 1.0f - cur.mvVol * (1.0f - lvl) : 1.0f + cur.mvVol * lvl;
            if (cur.mvVol < 0.0f) motionGain *= st.restGain;
            const float lev = p.levelDb[k] <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (p.levelDb[k]);
            st.gainPrev = st.gain;
            // mute / solo: a quick fade, and the stream keeps running underneath so it comes back in place
            st.msGain += ((audible[k] ? 1.0f : 0.0f) - st.msGain) * msA;
            if (st.msGain < 1.0e-4f) st.msGain = 0.0f;
            const float preGain = on ? juce::jlimit (0.0f, 1.5f, sp.vol + wVol) * juce::jmax (0.0f, motionGain) * lev : 0.0f;
            st.gain = preGain * st.msGain;

            st.scanMul = std::pow (2.0f, cur.mvScan * (2.0f * lvl - 1.0f));
            st.densMul = std::pow (2.0f, 1.5f * cur.mvDens * (2.0f * lvl - 1.0f)) * wDens;
            st.toneNow = juce::jlimit (-1.0f, 1.0f, sp.tone + cur.tone + cur.mvTone * (1.0f - lvl) + wTone);
            st.shapeNow = juce::jlimit (0.0f, 1.0f, sp.shape + cur.shape);
            st.pitchNow = sp.semi + 12.0f * sp.oct + sp.cents * 0.01f;
            const float own = juce::jmax (0.01f, sp.rate);
            st.grainRate = hzW > 0.0f ? std::exp (std::log (own) + (std::log (juce::jmax (0.01f, hzHold)) - std::log (own)) * hzW) : own;
            const float baseDens = sp.dens + (densHold - sp.dens) * densW;
            const float dens = juce::jlimit (0.05f, 12.0f, baseDens * st.densMul);
            st.grainLen = juce::jlimit (0.002f, 8.0f, dens / st.grainRate);
            st.jitTotal = juce::jmin (1.0f, jitGlobal) + sp.jit;
            st.jumpSec  = (float) ((cur.jump + sp.jump) * fitScale);
            st.scanX    = hold ? 0.0f : cur.scan * sp.scan * st.scanMul + wSpd;
            if (p.pitchMode == PitchTape)
            {
                // Tape: the stream reads its loop slower when it plays lower, like a slowed-down tape
                const float ratio = std::pow (2.0f, (st.pitchNow + notePitch + pitchLfoK[(size_t) k]) / 12.0f);
                st.scanX *= ratio;
                if (p.tapeGrains) st.grainRate *= ratio;
            }
            st.lvl = lvl;

            // reading point through the loop
            if (! hold && p.frz[k] != FrzHold && st.loopLen > 1.0)
            {
                const double inc = (double) st.scanX * fileSr * dt / st.loopLen;
                switch (p.scanShape)
                {
                    case ScanTriangle:
                        st.triPhase = std::fmod (st.triPhase + inc, 2.0); if (st.triPhase < 0) st.triPhase += 2.0;
                        st.phase = st.triPhase < 1.0 ? st.triPhase : 2.0 - st.triPhase;
                        break;
                    case ScanRandom:
                    {
                        const double step = std::abs (inc);
                        if (std::abs (st.randTarget - st.randPos) <= step) { st.randPos = st.randTarget; st.randTarget = nextRand(); }
                        else st.randPos += st.randTarget > st.randPos ? step : -step;
                        st.phase = st.randPos;
                        break;
                    }
                    default:
                        st.phase += inc; st.phase -= std::floor (st.phase);
                        break;
                }
            }
            double start = st.centre - st.loopLen * 0.5;
            if (p.edges == EdgeClamp) start = juce::jlimit (0.0, juce::jmax (0.0, L - st.loopLen), start);
            const double scanned = start + st.phase * st.loopLen;
            // Hold: the reading point stays exactly where it was
            if (p.frz[k] == FrzHold) { if (! st.holding) { st.heldRead = st.holdInit ? st.readPos : scanned; st.holding = true; } st.readPos = st.heldRead; }
            else { st.holding = false; st.readPos = scanned; }
            st.holdInit = true;

            // start / stop
            const bool want = on && preGain > 0.0f;
            if (want && ! st.running) { st.running = true; st.clock = nextRand(); st.nextAt = 1.0; }
            if (! want && st.running && st.gain <= 0.0f && st.gainPrev <= 0.0f) st.running = false;

            if (on) { scanMin = juce::jmin (scanMin, st.scanX); scanMax = juce::jmax (scanMax, st.scanX); }

            // view
            auto& v = viewStreams[(size_t) k];
            v.on.store (on);
            v.loopStart.store ((float) (start / L));
            v.loopLen.store ((float) (st.loopLen / L));
            v.read.store ((float) (mapPos (st.readPos, p.edges) / L));
            v.level.store (st.gain);
            v.motion.store (st.raw);
            v.band.store (lvl);
            v.scan.store (st.scanX);
            v.widthSec.store ((float) (st.loopLen / fileSr));
            v.rate.store (st.grainRate);
        }
        viewScanMin.store (scanMin > scanMax ? 0.0f : scanMin);
        viewScanMax.store (scanMin > scanMax ? 0.0f : scanMax);
        viewPlayhead.store ((float) (playhead / L));
        viewSampleSeconds.store ((float) lenSec);

        // ---- Age: wear like an old tape, growing slowly at first
        const float a = cur.age * cur.age;
        ageAmount = a;
        if (a > 0.0001f && ! hold)
        {
            wowPh   = std::fmod (wowPh + dt * 0.7f, 1.0f);
            flutPh  = std::fmod (flutPh + dt * 11.0f, 1.0f);
            stepNoise (ageDrift, dt, 0.5f);
        }
        const float tw = juce::MathConstants<float>::twoPi;
        const float wow  = 0.006f * a * std::sin (tw * wowPh);
        const float flut = 0.0018f * a * std::sin (tw * flutPh);
        const float drf  = 0.01f * a * ageDrift.value();
        ageRateMul = 1.0f + wow + flut + drf;
        ageDark = 0.7f * a;
        ageDarkA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 2500.0f / (float) sr);
        if (a > 0.0001f && ! hold && dropLeft <= 0 && nextRandF() < dt * 2.5f * a)
        {
            dropLeft = (int) ((0.02f + 0.2f * nextRandF()) * sr);
            dropDepth = 0.3f + 0.6f * nextRandF() * a;
        }
        if (a <= 0.0001f) { ageRateMul = 1.0f; ageDark = 0.0f; }
    }

    void ageSample (const Params&)
    {
        float target = 1.0f;
        if (dropLeft > 0) { --dropLeft; target = 1.0f - dropDepth; }
        if (ageAmount > 0.0001f)
        {
            // scrape: fast, rough level flicker
            scrapeZ += ((nextRandF() * 2.0f - 1.0f) - scrapeZ) * 0.02f;
            target *= 1.0f - 0.25f * ageAmount * std::abs (scrapeZ) * 4.0f;
        }
        ageGain += (target - ageGain) * 0.004f;
    }

    //--------------------------------------------------------------------------
    void spawnGrain (int k, const Params& p)
    {
        int slot = -1, oldest = -1, oldestAge = -1;
        for (int g = 0; g < kMaxGrains; ++g)
        {
            if (! grains[(size_t) g].active) { slot = g; break; }
            const int rem = grains[(size_t) g].len - grains[(size_t) g].age;
            if (oldest < 0 || rem < oldestAge) { oldest = g; oldestAge = rem; }
        }
        if (slot < 0) slot = oldest;     // steal the one closest to its end
        auto& g = grains[(size_t) slot];
        const auto& st = streams[(size_t) k];

        // start: the reading point, with a random jump around it
        double pos = st.readPos;
        if (st.jumpSec > 0.0f) pos += (nextRand() * 2.0 - 1.0) * st.jumpSec * fileSr;
        pos = mapPos (pos, p.edges);

        float st12 = st.pitchNow;
        if (cur.jitter > 1.0f) st12 += (nextRandF() * 2.0f - 1.0f) * (cur.jitter - 1.0f) * 12.0f;
        g.cont = p.pitchCont;
        if (! g.cont) st12 += notePitch + pitchLfoK[(size_t) k];
        g.rate = std::pow (2.0, st12 / 12.0) * fileSr / sr;
        g.pos = pos;
        g.len = juce::jmax (8, (int) (st.grainLen * sr));
        g.age = 0;
        g.stream = k;
        g.shape = st.shapeNow;
        g.gain = 0.9f / std::sqrt (juce::jmax (1.0f, st.grainLen * st.grainRate));
        g.zL = g.zR = 0.0f;

        // tone
        const float t = st.toneNow;
        if (t < -0.01f)
        {
            const float fc = 18000.0f * std::pow (250.0f / 18000.0f, -t);
            g.toneHp = false; g.toneA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
        }
        else if (t > 0.01f)
        {
            const float fc = 30.0f * std::pow (3500.0f / 30.0f, t);
            g.toneHp = true; g.toneA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
            g.toneGain = 1.0f + 1.2f * t;
            g.zL = g.zR = 0.0f;
        }
        else { g.toneHp = false; g.toneA = 1.0f; }
        if (! g.toneHp) { float l, r; read (pos, p.edges, l, r); g.zL = l; g.zR = r; }   // no click on start

        place (g, k, p, pos, st12);
        g.active = true;
    }

    void place (Grain& g, int k, const Params& p, double pos, float semis)
    {
        std::fill (std::begin (g.gL), std::end (g.gL), 0.0f);
        std::fill (std::begin (g.gR), std::end (g.gR), 0.0f);
        const int nAct = juce::jlimit (1, kStreams, p.streams);
        const auto& st = streams[(size_t) k];
        const bool stereoLike = p.output == kStemsChoice || p.output == kPerChannelChoice || format.kind == Spatial::Kind::stereo;
        const float grainScatter = (nextRandF() * 2.0f - 1.0f) * cur.gWidth;    // Width: around its stream

        if (p.output == kPerChannelChoice)
        {
            // one stream per channel, mono
            if (k < nOut) g.gL[k] = g.gR[k] = 0.70710678f;
            g.az = Spatial::defaultSoundAz (k, kStreams); g.el = 0.0f;
            return;
        }

        float az = 0.0f, el = 0.0f;
        if (stereoLike || p.placeBy == PlaceSpread)
        {
            // Spread: fans the active streams across the stereo field (or around the room)
            const float u = nAct > 1 ? (float) k / (float) (nAct - 1) * 2.0f - 1.0f : 0.0f;
            if (stereoLike)
            {
                const float pan = juce::jlimit (-1.0f, 1.0f, cur.spread * u + grainScatter * 0.6f);
                az = juce::radiansToDegrees (std::asin (pan));
            }
            else
                az = cur.spread * ((float) k / (float) nAct * 360.0f - 180.0f + 180.0f / (float) nAct) * p.spWidth
                   + grainScatter * 60.0f;
        }
        if (! stereoLike)
        {
            const float lenF = (float) juce::jmax (1, len);
            switch (p.placeBy)
            {
                case PlaceEachStream: az = p.az[k] * p.spWidth; break;
                case PlaceLoop:       az = (float) (mapPos (st.centre, p.edges) / lenF) * 360.0f * p.spWidth - 180.0f * p.spWidth; break;
                case PlaceReading:    az = (float) (pos / lenF) * 360.0f * p.spWidth - 180.0f * p.spWidth; break;
                case PlacePitch:      az = juce::jlimit (-1.0f, 1.0f, semis / 24.0f) * 180.0f * p.spWidth; break;
                case PlaceTone:       az = st.toneNow * 180.0f * p.spWidth; break;
                default: break;
            }
            if (p.placeBy != PlaceSpread) az += grainScatter * 60.0f;
            az += (hash01 (p.locSeed, k, 31) * 2.0f - 1.0f) * p.scatter * 180.0f + rotation;

            const float u = nextRandF();
            switch (p.height)
            {
                case HDome:   el = juce::radiansToDegrees (std::asin (u)); break;
                case HSphere: el = juce::radiansToDegrees (std::asin (2.0f * u - 1.0f)); break;
                case HPitch:  el = juce::jlimit (-1.0f, 1.0f, semis / 24.0f) * 90.0f; break;
                case HLevel:  el = (st.lvl * 2.0f - 1.0f) * 80.0f; break;
                case HOrder:  el = nAct > 1 ? ((float) k / (float) (nAct - 1) * 2.0f - 1.0f) * 80.0f : 0.0f; break;
                default: break;
            }
            if (p.placeBy == PlaceEachStream) el += p.el[k];
            el = juce::jlimit (-90.0f, 90.0f, el);
            az = std::fmod (az + 540.0f, 360.0f) - 180.0f;
        }

        Spatial::Place pl;
        pl.az = az; pl.el = el; pl.dist = 1.0f; pl.ambiDist = 1.0f;
        float gl[Spatial::maxChannels], gr[Spatial::maxChannels];
        Spatial::gains (format, pl, true, gl, gr);
        const int fch = stereoLike ? 2 : juce::jmin (Spatial::maxChannels, nOut);
        for (int c = 0; c < fch; ++c) { g.gL[c] = gl[c]; g.gR[c] = gr[c]; }
        if (p.output == kStemsChoice)
        {
            // the same stereo picture on the stream's own pair (3-4 for stream 1 ... 19-20 for stream 9)
            const int cl = 2 + 2 * k, cr = cl + 1;
            if (cr < nOut) { g.gL[cl] = gl[0]; g.gR[cl] = gr[0]; g.gL[cr] = gl[1]; g.gR[cr] = gr[1]; }
        }
        g.az = az; g.el = el;
        auto& sv = viewStreams[(size_t) k];
        sv.az.store (az); sv.el.store (el);
    }

    void publishView (const Params&)
    {
        const float L = (float) juce::jmax (1, len);
        for (int i = 0; i < kMaxGrains; ++i)
        {
            const auto& g = grains[(size_t) i];
            if (! g.active) { viewGrainStream[(size_t) i].store (-1); continue; }
            viewGrainPos[(size_t) i].store ((float) (g.pos / L));
            viewGrainAz[(size_t) i].store (g.az);
            viewGrainEl[(size_t) i].store (g.el);
            viewGrainStream[(size_t) i].store (g.stream);
        }
        viewPeak.store (peakOut);
    }

    //--------------------------------------------------------------------------
    juce::SpinLock sampleLock;
    juce::AudioBuffer<float> sample { 2, 1 };
    int    len = 0;
    double sr = 48000.0, fileSr = 44100.0;

    Glide  cur;
    bool   snapNext = true, asleep = false, playheadInit = false;
    int    tickCounter = 0;
    double playhead = 0.0, wavePos = 0.0;
    float  lastLocation = 0.0f;
    std::array<Stream, kStreams> streams;
    std::array<Grain, kMaxGrains> grains;
    std::array<std::array<float, kTableSize + 1>, 5> table {};
    uint32_t rng = 0x2545F491u;

    std::vector<int> heldNotes = std::vector<int> (0);
    float  noteTarget = 0.0f, notePitch = 0.0f, gateEnv = 0.0f;

    std::array<float, kLfos> lfoPhase {}, lfoSm {}, lfoHold {};
    std::array<std::array<float, kStreams>, kLfos> lfoPhaseS {}, lfoSmS {}, lfoHoldS {};
    std::array<float, kStreams> pitchLfoK {}, contRateMulK {};
    float  hzHold = 0.0f, hzW = 0.0f, densHold = 0.0f, densW = 0.0f;
    double fitScale = 1.0, offRaw[kStreams] {}, wRaw[kStreams] {};

    float  ageAmount = 0.0f, ageRateMul = 1.0f, ageDark = 0.0f, ageDarkA = 0.3f, ageGain = 1.0f;
    float  wowPh = 0.0f, flutPh = 0.0f, scrapeZ = 0.0f, dropDepth = 0.0f;
    int    dropLeft = 0;
    Noise  ageDrift;
    float  darkZ[kMaxOut] {};

    Spatial::Format format;
    int    nOut = 2, lfeCh = -1, lastOutput = -1;
    bool   lastFront = false, lastCentre = true, lastLfe = false;
    float  lfeZ1 = 0.0f, lfeZ2 = 0.0f, limGain = 1.0f, limRel = 0.0005f, peakOut = 0.0f;
    float  rotation = 0.0f;
};

} // namespace shoals
