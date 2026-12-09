#include "PluginProcessor.h"
#if ! SHOALS_NO_EDITOR
 #include "PluginEditor.h"
#endif

using namespace shoals;

namespace
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using API = juce::AudioParameterInt;
    using NR  = juce::NormalisableRange<float>;

    NR skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        NR r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }
    NR symmetric (float lo, float hi, float skew, float step = 0.0f)
    {
        NR r (lo, hi, step);
        r.skew = skew; r.symmetricSkew = true;
        return r;
    }
    juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }

    juce::String secondsText (float v, int)
    {
        const float a = std::abs (v);
        if (a < 1.0f) return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
        return juce::String (v, a < 10.0f ? 2 : 1) + " s";
    }
    auto secAttr()  { return juce::AudioParameterFloatAttributes().withStringFromValueFunction (secondsText).withLabel ("s"); }
    auto pctAttr()  { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " %"; }); }
    auto xAttr()    { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " x"; }); }
    auto hzAttr()   { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, v < 10 ? 2 : 1) + " Hz"; }); }
    auto dbAttr()   { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -59.9f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; }); }
    auto numAttr (int d) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([d] (float v, int) { return juce::String (v, d); }); }
    auto stAttr()   { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " st"; }); }
    auto octAttr()  { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " oct"; }); }
    auto degAttr()  { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); }); }
    auto speedAttr()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return juce::String (v, 1) + " % (" + juce::String (shoals::speedFromPercent (v), 2) + " x)";
        });
    }

    // Parameters that do not belong to a sound: kept with the session only.
    const juce::StringArray& sessionOnlyIDs()
    {
        static const juce::StringArray ids = []
        {
            juce::StringArray a { "drone", "fadeIn", "fadeOut", "padX", "padY", "glide", "lockLoc", "lockPitch", "out",
                                  "freezeAll", "fitSample", "output", "placeBy", "height", "spWidth", "scatter", "rotate",
                                  "frontCentre", "useCentre", "lfe" };
            for (int k = 1; k <= kStreams; ++k)
                for (auto f : { "level", "az", "el", "mute", "solo" }) a.add ("s" + juce::String (k) + "_" + f);
            return a;
        }();
        return ids;
    }
    bool isLocationParam (const juce::String& id)
    {
        static const juce::StringArray a { "location", "distance", "locAmount", "distribution", "locSeed" };
        return a.contains (id) || id.endsWith ("_offset");
    }
    bool isPitchParam (const juce::String& id)
    {
        return id.endsWith ("_semi") || id.endsWith ("_oct") || id.endsWith ("_cents");
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ShoalsProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto add = [&p] (auto* x) { p.emplace_back (x); };

    // Play
    add (new APB (pid ("drone"), "Drone", true));
    add (new APF (pid ("fadeIn"), "Fade In", skewed (0.0f, 10.0f, 1.0f, 0.001f), 0.05f, secAttr()));
    add (new APF (pid ("fadeOut"), "Fade Out", skewed (0.0f, 20.0f, 2.0f, 0.001f), 0.5f, secAttr()));
    add (new APF (pid ("padX"), "Pad X", NR (0.0f, 1.0f, 0.0001f), 1.0f, numAttr (2)));
    add (new APF (pid ("padY"), "Pad Y", NR (0.0f, 1.0f, 0.0001f), 1.0f, numAttr (2)));
    add (new APF (pid ("glide"), "Glide", skewed (0.0f, 30.0f, 3.0f, 0.001f), 2.0f, secAttr()));
    add (new APB (pid ("lockLoc"), "Lock Locations", false));
    add (new APB (pid ("lockPitch"), "Lock Pitch", false));
    add (new APF (pid ("out"), "Out", NR (-60.0f, 6.0f, 0.1f), 0.0f, dbAttr()));

    // All streams
    add (new APB (pid ("freeze"), "Freeze", false));
    add (new APB (pid ("freezeAll"), "Freeze All", false));
    add (new API (pid ("streams"), "Streams", 1, kStreams, kStreams));
    add (new APF (pid ("location"), "Location", NR (0.0f, 100.0f, 0.01f), 0.0f, pctAttr()));
    add (new APF (pid ("speed"), "Speed", NR (-100.0f, 100.0f, 0.1f), 0.0f, speedAttr()));
    add (new APF (pid ("jitter"), "Jitter", NR (0.0f, 2.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("jump"), "Jump", skewed (0.0f, 60.0f, 2.0f, 0.001f), 0.0f, secAttr()));
    add (new APF (pid ("distPM"), "Distance +/-", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("density"), "Density (all)", NR (0.0f, 6.0f, 0.01f), 0.0f, numAttr (2)));
    add (new APF (pid ("grainHz"), "Grain Hz", skewed (0.0f, 2000.0f, 40.0f, 0.01f), 0.0f, hzAttr()));
    add (new APF (pid ("scan"), "Scan +/-", NR (-4.0f, 4.0f, 0.001f), 1.0f, xAttr()));
    add (new APC (pid ("pitchMode"), "Pitch Mode", pitchModeNames(), PitchWarp));
    add (new APB (pid ("tapeGrains"), "Tape Grains", false));
    add (new APF (pid ("shape"), "Shape (all)", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));

    // Locations
    add (new APF (pid ("distance"), "Distance", skewed (0.0f, 60.0f, 5.0f, 0.001f), 0.5f, secAttr()));
    add (new APF (pid ("locWidth"), "Loop Width", NR (0.0f, 1.0f, 0.001f), 0.5f, numAttr (2)));
    add (new APF (pid ("locAmount"), "Locations Amount", NR (0.0f, 200.0f, 0.1f), 0.0f, pctAttr()));
    add (new APC (pid ("distribution"), "Distribution", distributionNames(), 0));
    add (new API (pid ("locSeed"), "Locations Seed", 1, 9999, 1));
    add (new APC (pid ("scanShape"), "Scan Shape", scanShapeNames(), 0));
    add (new APC (pid ("edges"), "Edges", edgesNames(), 1));
    add (new APB (pid ("fitSample"), "Fit To Sample", true));

    // Per stream rows: Wander
    add (new APF (pid ("wTone"), "Wander Tone", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
    add (new APF (pid ("wVol"), "Wander Volume", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
    add (new APF (pid ("wDens"), "Wander Density", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
    add (new APF (pid ("wSpeed"), "Wander Speed", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));

    // Motion
    add (new APC (pid ("mType"), "Motion Type", motionTypeNames(), 0));
    add (new APF (pid ("mAmount"), "Motion Amount", NR (0.0f, 1.0f, 0.001f), 1.0f, numAttr (2)));
    add (new APF (pid ("mDrift"), "Motion Drift", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("mRate"), "Motion Rate", skewed (0.06f, 64.0f, 1.0f, 0.001f), 1.0f, numAttr (2)));
    add (new APF (pid ("mRest"), "Rest", skewed (0.0f, 30.0f, 5.0f, 0.01f), 0.0f, secAttr()));
    add (new APF (pid ("couple"), "Couple", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("cplVoices"), "Couple Voices", NR (0.0f, 1.0f, 0.001f), 0.5f, numAttr (2)));
    add (new APC (pid ("coupleAs"), "Couple As", coupleAsNames(), 0));
    add (new APF (pid ("waveW"), "Wave Width", NR (2.0f, 9.0f, 0.01f), 4.0f, numAttr (2)));
    add (new APF (pid ("waveDir"), "Wave Direction", NR (-1.0f, 1.0f, 0.001f), 0.5f, numAttr (2)));
    add (new APF (pid ("floor"), "Swell Floor", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
    add (new APC (pid ("mSize"), "Motion Size", sizeNames(), 1));
    add (new APF (pid ("mvVol"), "Motion Moves Volume", NR (-1.0f, 1.0f, 0.001f), 1.0f, numAttr (2)));
    add (new APF (pid ("mvScan"), "Motion Moves Scan", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("mvDens"), "Motion Moves Density", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("mvTone"), "Motion Moves Tone", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));

    // Space · Tone
    add (new APF (pid ("spread"), "Spread", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("gWidth"), "Grain Width", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("tone"), "Tone", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("age"), "Age", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));

    // LFOs: 1 Pitch, 2 Playhead, 3 Bottom drift, 4 Top drift
    static const char* lfoNames[] = { "Pitch", "Playhead", "Bottom Drift", "Top Drift" };
    for (int i = 1; i <= kLfos; ++i)
    {
        const juce::String id = "l" + juce::String (i) + "_";
        const juce::String n = juce::String ("LFO ") + lfoNames[i - 1] + " ";
        add (new APB (pid (id + "on"), n + "On", false));
        add (new APC (pid (id + "shape"), n + "Shape", lfoShapeNames(), 0));
        add (new APF (pid (id + "rate"), n + "Rate", skewed (0.0f, 100.0f, 1.0f, 0.001f), 1.0f, hzAttr()));
        add (new APF (pid (id + "phase"), n + "Phase", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
        add (new APF (pid (id + "ratevar"), n + "Rate Var", NR (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));
        add (new API (pid (id + "mask"), n + "Streams", 0, 511, 511));
        if (i == 1)
        {
            add (new APF (pid (id + "depth"), n + "Depth", NR (-48.0f, 48.0f, 0.01f), 0.0f, stAttr()));
            add (new APF (pid (id + "centre"), n + "Centre", NR (-48.0f, 48.0f, 0.01f), 0.0f, stAttr()));
        }
        else if (i == 2)
        {
            add (new APF (pid (id + "depth"), n + "Depth", NR (-6.0f, 6.0f, 0.01f), 0.0f, octAttr()));
            add (new APF (pid (id + "centre"), n + "Centre", skewed (0.0f, 64.0f, 2.0f, 0.001f), 0.0f, xAttr()));
            add (new APF (pid (id + "posDepth"), n + "Pos Depth", NR (-4.0f, 4.0f, 0.001f), 0.0f, secAttr()));
            add (new APF (pid (id + "posCentre"), n + "Pos Centre", NR (-10.0f, 10.0f, 0.001f), 0.0f, secAttr()));
        }
        else
        {
            add (new APF (pid (id + "depth"), n + "Depth", NR (-6.0f, 6.0f, 0.01f), 0.0f, octAttr()));
            add (new APF (pid (id + "centre"), n + "Offset", NR (-6.0f, 6.0f, 0.01f), 0.0f, octAttr()));
        }
    }
    add (new APB (pid ("pitchCont"), "Pitch Continuous", false));
    add (new APC (pid ("phMode"), "Playhead LFO Mode", playheadModeNames(), 0));
    add (new APF (pid ("lfoSmooth"), "LFO Smooth", skewed (0.0f, 40.0f, 2.0f, 0.001f), 0.0f, secAttr()));

    // Streams
    for (int k = 1; k <= kStreams; ++k)
    {
        const juce::String id = "s" + juce::String (k) + "_";
        const juce::String n = "S" + juce::String (k) + " ";
        add (new API (pid (id + "semi"), n + "Pitch", -24, 24, 0));
        add (new API (pid (id + "oct"), n + "Octave", -3, 3, 0));
        add (new APF (pid (id + "cents"), n + "Cents", NR (-50.0f, 50.0f, 0.1f), 0.0f, numAttr (1)));
        add (new APF (pid (id + "rate"), n + "Own Speed", skewed (0.05f, 2000.0f, 20.0f, 0.001f), 10.0f, hzAttr()));
        add (new APF (pid (id + "dens"), n + "Density", skewed (0.1f, 10.0f, 2.0f, 0.001f), 2.0f, numAttr (2)));
        add (new APF (pid (id + "jit"), n + "Jitter", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
        add (new APF (pid (id + "jump"), n + "Jump", skewed (0.0f, 60.0f, 2.0f, 0.001f), 0.0f, secAttr()));
        add (new APF (pid (id + "width"), n + "Loop Width", skewed (0.005f, 60.0f, 1.0f, 0.0001f), 1.0f, secAttr()));
        add (new APF (pid (id + "offset"), n + "Offset", symmetric (-60.0f, 60.0f, 0.35f, 0.0001f), 0.0f, secAttr()));
        add (new APF (pid (id + "tone"), n + "Tone", NR (-1.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
        add (new APF (pid (id + "vol"), n + "Volume", NR (0.0f, 1.0f, 0.001f), 0.8f, numAttr (2)));
        add (new APF (pid (id + "shape"), n + "Shape", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
        add (new APF (pid (id + "scan"), n + "Scan", NR (-4.0f, 4.0f, 0.001f), 1.0f, xAttr()));
        add (new APF (pid (id + "level"), n + "Fader", NR (-60.0f, 6.0f, 0.1f), 0.0f, dbAttr()));
        add (new APF (pid (id + "az"), n + "Direction", NR (-180.0f, 180.0f, 0.1f),
                      Spatial::defaultSoundAz (k - 1, kStreams), degAttr()));
        add (new APF (pid (id + "el"), n + "Height", NR (-90.0f, 90.0f, 0.1f), 0.0f, degAttr()));
        add (new APB (pid (id + "mute"), n + "Mute", false));
        add (new APB (pid (id + "solo"), n + "Solo", false));
        add (new APC (pid (id + "frz"), n + "Freeze", freezeNames(), FrzOff));
    }

    // Space: multichannel (kept with the session, never in sounds)
    add (new APC (pid ("output"), "Output", outputNames(), 0));
    add (new APC (pid ("placeBy"), "Place By", placeByNames(), PlaceSpread));
    add (new APC (pid ("height"), "Height", heightNames(), HFlat));
    add (new APF (pid ("spWidth"), "Spatial Width", NR (0.0f, 1.0f, 0.001f), 1.0f, numAttr (2)));
    add (new APF (pid ("scatter"), "Scatter", NR (0.0f, 1.0f, 0.001f), 0.0f, numAttr (2)));
    add (new APF (pid ("rotate"), "Rotation Speed", symmetric (-360.0f, 360.0f, 0.5f, 0.1f), 0.0f,
                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " deg/s"; })));
    add (new APB (pid ("frontCentre"), "Speaker 1 In Front", false));
    add (new APB (pid ("useCentre"), "Use Centre Speaker", true));
    add (new APB (pid ("lfe"), "Feed The LFE", false));

    return { p.begin(), p.end() };
}

// VST3 cannot describe a bus of "N discrete channels" (JUCE has no VST3 speaker
// arrangement for it), so a host such as Reaper falls back to stereo. An Ambisonics bus
// of the same size (or the next size up) is describable and gives the host plain
// channels 1..N, in order. AU and the standalone app keep plain discrete channels.
static juce::AudioChannelSet defaultOutputBus (int channels)
{
    if (juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_VST3)
        for (int order = 1; order <= 7; ++order)
            if ((order + 1) * (order + 1) >= channels)
                return juce::AudioChannelSet::ambisonic (order);
    return juce::AudioChannelSet::discreteChannels (channels);
}

//==============================================================================
ShoalsProcessor::ShoalsProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", defaultOutputBus (kMaxOut), true)),
      apvts (*this, nullptr, "SHOALS", createLayout())
{
    formatManager.registerBasicFormats();
    for (auto& c : ccMap) c.store (-1);

    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (isSoundParam (rp->getParameterID())) soundIDs.add (rp->getParameterID());

    // factory sounds are built on the default values of every sound parameter
    Sound defaults;
    for (auto& id : soundParamIDs())
        if (auto* prm = apvts.getParameter (id)) defaults[id] = prm->convertFrom0to1 (prm->getDefaultValue());
    factory = buildFactory (defaults);
    for (int b = 0; b < (int) factory.size(); ++b)
        for (int c = 0; c < (int) factory[(size_t) b].cells.size(); ++c) factoryFlat.push_back ({ b, c });

    // pad corners: nothing stored yet (the pad does nothing until a STORE)
    for (int c = 0; c < 4; ++c) { cornerNames[(size_t) c] = {}; cornerStored[(size_t) c] = false; }

    // the starting sound
    chooseFactory (findStart());
    previousSound.clear(); previousName.clear();
    lastPadX = getParam ("padX"); lastPadY = getParam ("padY");
    lastBlend.clear();
    padDirty = false;

    startTimerHz (30);
}

const shoals::Cell& ShoalsProcessor::factoryCell (int index) const
{
    const auto [b, c] = factoryFlat[(size_t) juce::jlimit (0, (int) factoryFlat.size() - 1, index)];
    return factory[(size_t) b].cells[(size_t) c];
}

bool ShoalsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    // up to 25: in VST3 the 20 outputs sit on a 25-channel (4th-order Ambisonics) bus, the last 5 stay silent
    if (out.isDisabled() || out.size() > 25 || ! layouts.getMainInputChannelSet().isDisabled()) return false;
    // VST3: keep the full-width bus. Reaper asks for stereo when the plugin is inserted; if we
    // accepted, the plugin would stay at 2 outputs. Refusing keeps the default bus, and the
    // host routes outputs 1..N to the track channels.
    if (wrapperType == wrapperType_VST3 && out != defaultOutputBus (kMaxOut)) return false;
    return true;
}

void ShoalsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

//==============================================================================
void ShoalsProcessor::readParams (Params& p) const
{
    auto f = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    auto b = [&f] (const juce::String& id) { return f (id) > 0.5f; };
    auto i = [&f] (const juce::String& id) { return (int) std::lround (f (id)); };

    auto& g = p.g;
    g.speed = (float) speedFromPercent (f ("speed"));
    g.jitter = f ("jitter"); g.jump = f ("jump"); g.distPM = f ("distPM"); g.density = f ("density");
    g.grainHz = f ("grainHz"); g.scan = f ("scan"); g.shape = f ("shape");
    g.distance = f ("distance"); g.locWidth = f ("locWidth"); g.locAmount = f ("locAmount") * 0.01f;
    g.mAmount = f ("mAmount"); g.mDrift = f ("mDrift"); g.mRate = f ("mRate"); g.mRest = f ("mRest");
    g.couple = f ("couple"); g.cplVoices = f ("cplVoices"); g.waveW = f ("waveW"); g.waveDir = f ("waveDir");
    g.floor = f ("floor") * 0.01f;
    g.mvVol = f ("mvVol"); g.mvScan = f ("mvScan"); g.mvDens = f ("mvDens"); g.mvTone = f ("mvTone");
    g.spread = f ("spread"); g.gWidth = f ("gWidth"); g.tone = f ("tone"); g.age = f ("age") * 0.01f;
    g.wTone = f ("wTone") * 0.01f; g.wVol = f ("wVol") * 0.01f; g.wDens = f ("wDens") * 0.01f; g.wSpeed = f ("wSpeed") * 0.01f;
    for (int l = 0; l < kLfos; ++l)
    {
        const juce::String id = "l" + juce::String (l + 1) + "_";
        g.lfoRate[l] = f (id + "rate"); g.lfoDepth[l] = f (id + "depth"); g.lfoCentre[l] = f (id + "centre");
        p.lfoPhaseSpread[l] = f (id + "phase") * 0.01f; p.lfoRateVar[l] = f (id + "ratevar") * 0.01f; p.lfoMask[l] = i (id + "mask");
        p.lfoOn[l] = b (id + "on"); p.lfoShape[l] = i (id + "shape");
    }
    g.lfoPosDepth = f ("l2_posDepth"); g.lfoPosCentre = f ("l2_posCentre");

    int idx = 0;
    for (int k = 0; k < kStreams; ++k)
    {
        auto& s = g.s[k];
        auto v = [&] () { return streamRaw[(size_t) idx++]->load(); };
        s.semi = v(); s.oct = v(); s.cents = v(); s.rate = v(); s.dens = v(); s.jit = v(); s.jump = v();
        s.width = v(); s.offset = v(); s.tone = v(); s.vol = v(); s.shape = v(); s.scan = v();
        p.levelDb[k] = v(); p.az[k] = v(); p.el[k] = v();
        p.mute[k] = v() > 0.5f; p.solo[k] = v() > 0.5f;
        p.frz[k] = (int) std::lround (v());
    }

    p.drone = b ("drone"); p.freeze = b ("freeze"); p.freezeAll = b ("freezeAll");
    p.fadeIn = f ("fadeIn"); p.fadeOut = f ("fadeOut"); p.glide = f ("glide"); p.outDb = f ("out");
    p.streams = i ("streams"); p.location = f ("location") * 0.01f;
    p.distribution = i ("distribution"); p.locSeed = i ("locSeed"); p.scanShape = i ("scanShape"); p.edges = i ("edges");
    p.mType = i ("mType"); p.coupleAs = i ("coupleAs"); p.mSize = i ("mSize");
    p.pitchMode = i ("pitchMode"); p.tapeGrains = b ("tapeGrains");
    p.pitchCont = b ("pitchCont"); p.playheadMode = i ("phMode"); p.lfoSmooth = f ("lfoSmooth");
    p.output = i ("output"); p.placeBy = i ("placeBy"); p.height = i ("height");
    p.spWidth = f ("spWidth"); p.scatter = f ("scatter"); p.rotate = f ("rotate");
    p.fitSample = b ("fitSample");
    p.frontCentre = b ("frontCentre"); p.useCentre = b ("useCentre"); p.lfe = b ("lfe");
}

void ShoalsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    if (streamRaw[0] == nullptr)
    {
        static const char* fields[] = { "semi", "oct", "cents", "rate", "dens", "jit", "jump", "width", "offset",
                                        "tone", "vol", "shape", "scan", "level", "az", "el", "mute", "solo", "frz" };
        int idx = 0;
        for (int k = 1; k <= kStreams; ++k)
            for (auto fld : fields) streamRaw[(size_t) idx++] = apvts.getRawParameterValue ("s" + juce::String (k) + "_" + fld);
    }

    // MIDI learn / CC mapping
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isController()) continue;
        const int cc = msg.getControllerNumber();
        const int learn = learnIndex.exchange (-1);
        if (learn >= 0)
        {
            for (auto& c : ccMap) if (c.load() == learn) c.store (-1);
            ccMap[(size_t) cc].store (learn);
        }
        const int target = ccMap[(size_t) cc].load();
        if (target >= 0)
        {
            const auto scope = ccFifo.write (1);
            if (scope.blockSize1 > 0) ccQueue[(size_t) scope.startIndex1] = { target, msg.getControllerValue() / 127.0f };
        }
    }

    readParams (params);
    engine.process (buffer, midi, params);
}

//==============================================================================
// Sounds
//==============================================================================
bool ShoalsProcessor::isSoundParam (const juce::String& id)
{
    return ! sessionOnlyIDs().contains (id);
}

ShoalsProcessor::Sound ShoalsProcessor::captureSound() const
{
    Sound s;
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (isSoundParam (rp->getParameterID()))
                s[rp->getParameterID()] = rp->convertFrom0to1 (rp->getValue());
    return s;
}

void ShoalsProcessor::applySound (const Sound& s, bool respectLocks, bool asPadBlend)
{
    juce::ignoreUnused (asPadBlend);
    const bool lockLoc = getParam ("lockLoc") > 0.5f, lockPitch = getParam ("lockPitch") > 0.5f;
    for (auto* prm : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr) continue;
        const auto id = rp->getParameterID();
        if (! isSoundParam (id)) continue;
        if (respectLocks && ((lockLoc && isLocationParam (id)) || (lockPitch && isPitchParam (id)))) continue;
        const auto it = s.find (id);
        const float real = it != s.end() ? it->second : rp->convertFrom0to1 (rp->getDefaultValue());
        const float norm = rp->convertTo0to1 (real);
        if (std::abs (norm - rp->getValue()) > 1.0e-6f)
            rp->setValueNotifyingHost (norm);
    }
}

void ShoalsProcessor::chooseSound (const Sound& s, const juce::String& name, int factoryIndex)
{
    currentUserBank = currentUserCell = -1;
    previousSound = { captureSound() };
    previousName = { currentName };
    applySound (s);
    currentName = name;
    if (factoryIndex >= 0) currentFactory = factoryIndex;
    if (onSoundChanged) onSoundChanged();
}

void ShoalsProcessor::chooseFactory (int index)
{
    index = juce::jlimit (0, numFactorySounds() - 1, index);
    const auto& c = factoryCell (index);
    chooseSound (c.sound, c.name, index);
}

void ShoalsProcessor::stepSound (int direction)
{
    const int n = numFactorySounds();
    chooseFactory (((currentFactory + direction) % n + n) % n);
}

void ShoalsProcessor::browserUndo()
{
    if (previousSound.empty()) return;
    const auto back = previousSound.front();
    const auto backName = previousName.front();
    previousSound = { captureSound() };
    previousName = { currentName };
    applySound (back);
    currentName = backName;
    if (onSoundChanged) onSoundChanged();
}

//==============================================================================
// XY pad
//==============================================================================
std::array<float, 4> ShoalsProcessor::padWeights() const
{
    const float x = getParam ("padX"), y = getParam ("padY");
    return { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };   // A bottom left, B bottom right, C top left, D top right
}

ShoalsProcessor::Sound ShoalsProcessor::blendCorners (float x, float y) const
{
    const float w[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
    int strongest = 0;
    for (int c = 1; c < 4; ++c) if (w[c] > w[strongest]) strongest = c;
    Sound out;
    for (auto* prm : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr || ! isSoundParam (rp->getParameterID())) continue;
        const auto id = rp->getParameterID();
        auto valueOf = [&] (int c)
        {
            const auto it = corners[(size_t) c].find (id);
            return it != corners[(size_t) c].end() ? it->second : rp->convertFrom0to1 (rp->getDefaultValue());
        };
        const bool discrete = dynamic_cast<juce::AudioParameterChoice*> (rp) != nullptr
                           || dynamic_cast<juce::AudioParameterBool*> (rp) != nullptr
                           || (dynamic_cast<juce::AudioParameterInt*> (rp) != nullptr && ! isPitchParam (id));
        if (discrete) { out[id] = valueOf (strongest); continue; }
        // blend in the dial's own scale (so rates blend musically)
        float norm = 0.0f;
        for (int c = 0; c < 4; ++c) norm += w[c] * rp->convertTo0to1 (valueOf (c));
        out[id] = rp->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm));
    }
    return out;
}

void ShoalsProcessor::applyPad (bool force)
{
    const float x = getParam ("padX"), y = getParam ("padY");
    const bool moved = std::abs (x - lastPadX) > 1.0e-5f || std::abs (y - lastPadY) > 1.0e-5f;
    if (! anyCornerStored()) { lastPadX = x; lastPadY = y; padMovingNow = false; offsetsExist = false; return; }
    if (moved || force)
    {
        lastPadX = x; lastPadY = y;
        lastBlend = blendCorners (x, y);
        applySound (lastBlend, true, true);
        padMovingNow = true;
        padIdleTicks = 0;
        offsetsExist = false;
        return;
    }
    if (++padIdleTicks > 15) padMovingNow = false;

    // offsets: the sound has been moved away from what the blend gives
    if (padIdleTicks % 10 == 0 && ! lastBlend.empty())
    {
        const bool lockLoc = getParam ("lockLoc") > 0.5f, lockPitch = getParam ("lockPitch") > 0.5f;
        bool diff = false;
        for (auto& [id, v] : lastBlend)
        {
            if ((lockLoc && isLocationParam (id)) || (lockPitch && isPitchParam (id))) continue;
            if (auto* rp = apvts.getParameter (id))
                if (std::abs (rp->getValue() - rp->convertTo0to1 (v)) > 0.002f) { diff = true; break; }
        }
        offsetsExist = diff;
    }
}

void ShoalsProcessor::padBack()
{
    if (! anyCornerStored()) return;
    lastBlend = blendCorners (getParam ("padX"), getParam ("padY"));
    applySound (lastBlend, true, true);
    offsetsExist = false;
    currentName = "Pad blend";
    if (onSoundChanged) onSoundChanged();
}

void ShoalsProcessor::setCorner (int corner, const Sound& s, const juce::String& name)
{
    corner = juce::jlimit (0, 3, corner);
    if (! anyCornerStored())
        for (int c = 0; c < 4; ++c) corners[(size_t) c] = s;     // the first store fills every corner
    corners[(size_t) corner] = s;
    cornerNames[(size_t) corner] = name;
    cornerStored[(size_t) corner] = true;
    lastPadX = getParam ("padX"); lastPadY = getParam ("padY");
    lastBlend = blendCorners (lastPadX, lastPadY);
    offsetsExist = false;
}

void ShoalsProcessor::storeCorner (int corner)
{
    // named after the sound; the time is added when another corner already has that name
    juce::String name = currentName.isNotEmpty() && currentName != "Pad blend" ? currentName : juce::String ("Stored");
    for (int c = 0; c < 4; ++c)
        if (c != corner && cornerStored[(size_t) c] && cornerNames[(size_t) c] == name)
            name << " " << juce::Time::getCurrentTime().formatted ("%H:%M:%S");
    setCorner (corner, captureSound(), name);
}

void ShoalsProcessor::renameCorner (int corner, const juce::String& name)
{
    corner = juce::jlimit (0, 3, corner);
    if (cornerStored[(size_t) corner] && name.trim().isNotEmpty()) cornerNames[(size_t) corner] = name.trim();
}

void ShoalsProcessor::clearCorners()
{
    for (int c = 0; c < 4; ++c) { corners[(size_t) c].clear(); cornerNames[(size_t) c] = {}; cornerStored[(size_t) c] = false; }
    lastBlend.clear();
    offsetsExist = false;
}

bool ShoalsProcessor::anyCornerStored() const
{
    for (auto b : cornerStored) if (b) return true;
    return false;
}

juce::String ShoalsProcessor::cornerLabel (int c) const
{
    return cornerStored[(size_t) c] ? cornerNames[(size_t) c] : juce::String ("empty");
}

void ShoalsProcessor::savePadSet (const juce::String& name)
{
    PadSet ps;
    ps.name = library.uniquePadSetName (name);
    for (int c = 0; c < 4; ++c) ps.corners[(size_t) c] = { cornerStored[(size_t) c] ? cornerNames[(size_t) c] : juce::String(), cornerStored[(size_t) c] ? corners[(size_t) c] : Sound() };
    library.remember ("Save pad set");
    library.padSets.push_back (ps);
    library.save();
}

void ShoalsProcessor::loadPadSet (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) library.padSets.size())) return;
    const auto ps = library.padSets[(size_t) index];
    clearCorners();
    for (int c = 0; c < 4; ++c)
        if (! ps.corners[(size_t) c].sound.empty()) setCorner (c, ps.corners[(size_t) c].sound, ps.corners[(size_t) c].name);
    padDirty = true;        // play the blend where the dot is
}

juce::String ShoalsProcessor::padReadout() const
{
    if (! anyCornerStored()) return "STORE a sound in A-D to morph";
    if (getParam ("lockLoc") > 0.5f && getParam ("lockPitch") > 0.5f && ! padMovingNow) return "locations and pitch held";
    if (padMovingNow) return "moving";
    if (offsetsExist) return "offsets: Back returns to the blend";
    auto w = padWeights();
    int a = 0; for (int c = 1; c < 4; ++c) if (w[(size_t) c] > w[(size_t) a]) a = c;
    int b = a == 0 ? 1 : 0; for (int c = 0; c < 4; ++c) if (c != a && w[(size_t) c] > w[(size_t) b]) b = c;
    static const char* L = "ABCD";
    juce::String s; s << L[a] << " " << juce::roundToInt (w[(size_t) a] * 100.0f) << " %";
    if (w[(size_t) b] > 0.01f) s << "  " << L[b] << " " << juce::roundToInt (w[(size_t) b] * 100.0f) << " %";
    return s;
}

//==============================================================================
// Actions
//==============================================================================
bool ShoalsProcessor::streamAudible (int k) const
{
    bool anySolo = false;
    const int n = (int) getParam ("streams");
    for (int i = 0; i < n; ++i) anySolo = anySolo || getParam ("s" + juce::String (i + 1) + "_solo") > 0.5f;
    const auto id = "s" + juce::String (k + 1) + "_";
    return anySolo ? getParam (id + "solo") > 0.5f : getParam (id + "mute") < 0.5f;
}

float ShoalsProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void ShoalsProcessor::setParam (const juce::String& id, float real, bool gesture)
{
    if (auto* prm = apvts.getParameter (id))
    {
        if (gesture) prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
        if (gesture) prm->endChangeGesture();
    }
}

void ShoalsProcessor::shuffle()
{
    setParam ("locSeed", (float) ((int) getParam ("locSeed") % 9999 + 1));
    if ((int) getParam ("distribution") != DistRandom) setParam ("distribution", (float) DistRandom);
    if (getParam ("locAmount") <= 0.0f) setParam ("locAmount", 120.0f);
}

void ShoalsProcessor::allSameShape()
{
    const int n = (int) getParam ("streams");
    float sum = 0.0f;
    for (int k = 1; k <= n; ++k) sum += getParam ("s" + juce::String (k) + "_shape");
    const float v = juce::jlimit (0.0f, 1.0f, sum / (float) n + getParam ("shape"));
    for (int k = 1; k <= kStreams; ++k) setParam ("s" + juce::String (k) + "_shape", v);
    setParam ("shape", 0.0f);
}

void ShoalsProcessor::pushLoopUndo()
{
    std::vector<std::pair<float, float>> snap;
    for (int k = 1; k <= kStreams; ++k)
        snap.push_back ({ getParam ("s" + juce::String (k) + "_offset"), getParam ("s" + juce::String (k) + "_width") });
    loopUndo.push_back (snap);
    if (loopUndo.size() > 60) loopUndo.erase (loopUndo.begin());
}

bool ShoalsProcessor::undoLoops()
{
    if (loopUndo.empty()) return false;
    const auto snap = loopUndo.back();
    loopUndo.pop_back();
    for (int k = 0; k < kStreams; ++k)
    {
        setParam ("s" + juce::String (k + 1) + "_offset", snap[(size_t) k].first);
        setParam ("s" + juce::String (k + 1) + "_width", snap[(size_t) k].second);
    }
    return true;
}

void ShoalsProcessor::loopsToMacros()
{
    pushLoopUndo();
    const int n = (int) getParam ("streams");
    double logSum = 0.0;
    for (int k = 1; k <= n; ++k) logSum += std::log (getParam ("s" + juce::String (k) + "_width"));
    const float w = (float) std::exp (logSum / n);
    for (int k = 1; k <= kStreams; ++k)
    {
        setParam ("s" + juce::String (k) + "_offset", 0.0f);
        setParam ("s" + juce::String (k) + "_width", w);
    }
}

//==============================================================================
// Timer: MIDI-learned CCs, the pad, the shared library
//==============================================================================
void ShoalsProcessor::timerCallback()
{
    const auto scope = ccFifo.read (ccFifo.getNumReady());
    auto apply = [this] (int start, int size)
    {
        auto& ps = getParameters();
        for (int i = 0; i < size; ++i)
        {
            const auto [idx, v] = ccQueue[(size_t) (start + i)];
            if (juce::isPositiveAndBelow (idx, ps.size()))
                ps[idx]->setValueNotifyingHost (v);
        }
    };
    apply (scope.startIndex1, scope.blockSize1);
    apply (scope.startIndex2, scope.blockSize2);

    applyPad (padDirty);
    padDirty = false;

    static int libTicks = 0;
    if (++libTicks >= 60)
    {
        libTicks = 0;
        if (library.reloadIfChanged() && onSoundChanged) onSoundChanged();
    }
}

//==============================================================================
// MIDI learn
//==============================================================================
int ShoalsProcessor::paramIndex (const juce::String& id) const
{
    if (auto* p = apvts.getParameter (id)) return p->getParameterIndex();
    return -1;
}
void ShoalsProcessor::startMidiLearn (const juce::String& id) { learnIndex.store (paramIndex (id)); }
void ShoalsProcessor::clearMidiLearn (const juce::String& id)
{
    const int idx = paramIndex (id);
    for (auto& c : ccMap) if (c.load() == idx) c.store (-1);
}
bool ShoalsProcessor::isLearning (const juce::String& id) const
{
    return learnIndex.load() >= 0 && learnIndex.load() == paramIndex (id);
}
juce::String ShoalsProcessor::midiLearnInfo (const juce::String& id) const
{
    const int idx = paramIndex (id);
    for (int cc = 0; cc < 128; ++cc) if (ccMap[(size_t) cc].load() == idx) return "CC " + juce::String (cc);
    return {};
}

//==============================================================================
// Sample
//==============================================================================
bool ShoalsProcessor::loadSample (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 16) return false;

    const auto maxLen = (juce::int64) (600.0 * reader->sampleRate);     // up to 10 minutes
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    juce::AudioBuffer<float> data ((int) juce::jlimit (1u, 2u, reader->numChannels), len);
    reader->read (&data, 0, len, 0, true, data.getNumChannels() > 1);

    // overview: min / max per bin
    const int bins = 2048;
    peaks.assign ((size_t) bins * 2, 0.0f);
    for (int bIdx = 0; bIdx < bins; ++bIdx)
    {
        const int s0 = (int) ((juce::int64) bIdx * len / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (bIdx + 1) * len / bins));
        float lo = 0.0f, hi = 0.0f;
        for (int c = 0; c < data.getNumChannels(); ++c)
        {
            const auto r = data.findMinMax (c, s0, juce::jmin (s1, len) - s0);
            lo = juce::jmin (lo, r.getStart()); hi = juce::jmax (hi, r.getEnd());
        }
        peaks[(size_t) bIdx * 2] = lo; peaks[(size_t) bIdx * 2 + 1] = hi;
    }

    sampleSeconds = (float) (len / reader->sampleRate);
    sampleRateOfFile = (int) reader->sampleRate;
    engine.setSample (std::move (data), reader->sampleRate);
    sampleName = file.getFileName();
    samplePath = file.getFullPathName();
    apvts.state.setProperty ("samplePath", samplePath, nullptr);
    if (onSoundChanged) onSoundChanged();
    return true;
}

//==============================================================================
// State
//==============================================================================
void ShoalsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("samplePath", samplePath, nullptr);
    state.setProperty ("soundName", currentName, nullptr);
    state.setProperty ("soundIndex", currentFactory, nullptr);
    juce::Array<juce::var> cs;
    for (int c = 0; c < 4; ++c)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", cornerNames[(size_t) c]);
        o->setProperty ("stored", cornerStored[(size_t) c]);
        o->setProperty ("sound", soundToVar (corners[(size_t) c]));
        cs.add (juce::var (o));
    }
    state.setProperty ("corners", juce::JSON::toString (cs, true), nullptr);

    juce::ValueTree map ("MIDIMAP");
    auto& ps = getParameters();
    for (int cc = 0; cc < 128; ++cc)
    {
        const int idx = ccMap[(size_t) cc].load();
        if (idx < 0 || idx >= ps.size()) continue;
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (ps[idx]))
        {
            juce::ValueTree e ("CC");
            e.setProperty ("cc", cc, nullptr);
            e.setProperty ("param", rp->getParameterID(), nullptr);
            map.appendChild (e, nullptr);
        }
    }
    state.removeChild (state.getChildWithName ("MIDIMAP"), nullptr);
    state.appendChild (map, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ShoalsProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);

    for (auto& c : ccMap) c.store (-1);
    for (const auto& e : state.getChildWithName ("MIDIMAP"))
    {
        const int cc = e.getProperty ("cc");
        const int idx = paramIndex (e.getProperty ("param").toString());
        if (juce::isPositiveAndBelow (cc, 128) && idx >= 0) ccMap[(size_t) cc].store (idx);
    }

    const auto cornerVar = juce::JSON::parse (state.getProperty ("corners").toString());
    if (auto* arr = cornerVar.getArray())
        for (int c = 0; c < juce::jmin (4, arr->size()); ++c)
        {
            corners[(size_t) c] = varToSound ((*arr)[c]["sound"]);
            cornerNames[(size_t) c] = (*arr)[c]["name"].toString();
            cornerStored[(size_t) c] = (bool) (*arr)[c].getProperty ("stored", true) && ! corners[(size_t) c].empty();
        }
    currentName = state.getProperty ("soundName", currentName).toString();
    currentFactory = (int) state.getProperty ("soundIndex", currentFactory);

    apvts.replaceState (state);
    // the session keeps the sound that plays: the pad does not overwrite it on load
    lastPadX = getParam ("padX"); lastPadY = getParam ("padY");
    if (anyCornerStored()) lastBlend = blendCorners (lastPadX, lastPadY); else lastBlend.clear();
    padDirty = false;

    const juce::File f (state.getProperty ("samplePath").toString());
    if (f.existsAsFile()) loadSample (f);
    if (onSoundChanged) onSoundChanged();
}

juce::AudioProcessorEditor* ShoalsProcessor::createEditor()
{
   #if SHOALS_NO_EDITOR
    return nullptr;
   #else
    return new ShoalsEditor (*this);
   #endif
}

#if ! SHOALS_NO_EDITOR
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShoalsProcessor(); }
#endif
