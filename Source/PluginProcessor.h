#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "ShoalsEngine.h"
#include "Library.h"
#include "Factory.h"

class ShoalsProcessor : public juce::AudioProcessor,
                          private juce::Timer
{
public:
    ShoalsProcessor();
    ~ShoalsProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Used by the editor (message thread)
    bool loadSample (const juce::File&);
    juce::String sampleName, samplePath;
    std::vector<float> peaks;                      // min/max pairs over the whole sample
    float sampleSeconds = 0.0f;
    int   sampleRateOfFile = 0;

    // Sounds: everything a sound holds, as parameter ID -> value
    using Sound = shoals::Sound;
    Sound captureSound() const;
    void  applySound (const Sound&, bool respectLocks = false, bool asPadBlend = false);
    const juce::StringArray& soundParamIDs() const { return soundIDs; }
    static bool isSoundParam (const juce::String& id);

    // the sound browser (factory sounds)
    void  stepSound (int direction);
    void  chooseFactory (int index);
    void  chooseSound (const Sound&, const juce::String& name, int factoryIndex = -1);
    void  browserUndo();
    bool  canBrowserUndo() const { return ! previousSound.empty(); }
    int   currentFactory = 0;
    juce::String currentName;
    std::vector<shoals::FactoryBank> factory;
    std::vector<std::pair<int, int>> factoryFlat;     // bank, cell for each factory sound
    int   numFactorySounds() const { return (int) factoryFlat.size(); }
    const shoals::Cell& factoryCell (int index) const;
    juce::String libraryMessage;                       // shown in the Banks title row for a while
    juce::uint32 libraryMessageTime = 0;

    // XY pad: four corners, each a whole sound
    std::array<Sound, 4> corners;
    std::array<juce::String, 4> cornerNames;
    void setCorner (int corner, const Sound&, const juce::String& name);
    void resetCorner (int corner);
    void padBack();                                // clear offsets: back to the blend
    bool padHasOffsets() const { return offsetsExist; }
    juce::String padReadout() const;
    std::array<float, 4> padWeights() const;
    bool padMoving() const { return padMovingNow; }
    void updatePadNow() { applyPad (false); }      // the timer does this 30 times a second

    // actions
    void shuffle();
    void allSameShape();
    void loopsToMacros();
    void pushLoopUndo();
    bool undoLoops();
    bool canUndoLoops() const { return ! loopUndo.empty(); }
    void setParam (const juce::String& id, float realValue, bool gesture = true);
    float getParam (const juce::String& id) const;
    bool  streamAudible (int k) const;           // after mute / solo

    // MIDI learn
    void startMidiLearn (const juce::String& paramID);
    void clearMidiLearn (const juce::String& paramID);
    juce::String midiLearnInfo (const juce::String& paramID) const;
    bool isLearning (const juce::String& paramID) const;

    juce::AudioProcessorValueTreeState apvts;
    shoals::Engine engine;
    shoals::Library library;
    std::function<void()> onSoundChanged;        // editor refresh

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readParams (shoals::Params&) const;
    int  paramIndex (const juce::String& id) const;
    void timerCallback() override;
    void applyPad (bool force);
    Sound blendCorners (float x, float y) const;

    juce::AudioFormatManager formatManager;
    juce::StringArray soundIDs;
    shoals::Params params;
    std::array<std::atomic<float>*, shoals::kStreams * 18> streamRaw {};

    std::vector<Sound> previousSound;
    std::vector<juce::String> previousName;
    std::vector<std::vector<std::pair<float, float>>> loopUndo;

    float lastPadX = -1.0f, lastPadY = -1.0f;
    Sound lastBlend;
    bool  offsetsExist = false, padMovingNow = false, padDirty = true;
    int   padIdleTicks = 0;

    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnIndex { -1 };
    juce::AbstractFifo ccFifo { 512 };
    std::array<std::pair<int, float>, 512> ccQueue;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShoalsProcessor)
};
