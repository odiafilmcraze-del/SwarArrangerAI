#pragma once
#include <JuceHeader.h>
#include "IndianMusicEngine.h"
#include "SimpleSynth.h"

class SwarArrangerAudioProcessor : public juce::AudioProcessor
{
public:
    SwarArrangerAudioProcessor();
    ~SwarArrangerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SwarArrangerAI"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Standalone Actions
    bool loadVocalFile(const juce::File& audioFile, juce::String& statusOut);
    void regenerateArrangement();
    void togglePlayback();
    void stopPlayback();
    juce::File exportMidiFile(int trackFilter, const juce::File& targetFolder);

    bool getIsPlaying() const { return isPlaying.load(); }
    double getCurrentPlayheadBeat() const { return currentPlayheadBeat.load(); }
    juce::String getLoadedFileName() const
    {
        const juce::ScopedLock sl(dataLock);
        return loadedVocalName;
    }

    swar::ArrangementData getArrangementSnapshot() const
    {
        const juce::ScopedLock sl(dataLock);
        return arrangement;
    }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    mutable juce::CriticalSection dataLock;
    juce::AudioFormatManager formatManager;
    swar::IndianMusicEngine engine;
    swar::ArrangementData arrangement;
    swar::SimpleSynth synth;

    std::vector<float> vocalMonoData;
    double vocalSampleRate = 44100.0;
    juce::String loadedVocalName { "No vocal loaded (Demo Mode)" };

    std::atomic<bool> isPlaying { false };
    std::atomic<double> currentPlayheadBeat { 0.0 };

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SwarArrangerAudioProcessor)
};
