#include "PluginProcessor.h"
#include "PluginEditor.h"

SwarArrangerAudioProcessor::SwarArrangerAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createParameterLayout())
{
    formatManager.registerBasicFormats();
    arrangement = engine.buildArrangement(0, 110.0, swar::Genre::Romantic, 4, 4, swar::PianoStyle::GenrePattern);
}

juce::AudioProcessorValueTreeState::ParameterLayout SwarArrangerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        "bpmMode", "BPM Mode",
        juce::StringArray{ "Auto Vocal BPM", "Manual BPM" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "manualBpm", "Manual BPM",
        juce::NormalisableRange<float>(60.0f, 180.0f, 1.0f), 110.0f));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        "genre", "Genre",
        juce::StringArray{ "Auto Detect", "Dance / Item Song", "Romantic Ballad", "Sad / Dard", "Desi Folk" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        "pianoStyle", "Piano Style",
        juce::StringArray{ "Genre Pattern", "Basic Block Chords", "Basic 2-Beat Chords" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        "preIntro", "Pre-Intro Bars",
        juce::StringArray{ "0 Bars", "4 Bars", "8 Bars" }, 1));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        "outroBars", "Outro Bars",
        juce::StringArray{ "4 Bars", "8 Bars" }, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocalVol", "Vocal Vol", 0.0f, 1.0f, 0.90f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "pianoVol", "Indian Piano Vol", 0.0f, 1.0f, 0.85f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "bassVol", "Bass Vol", 0.0f, 1.0f, 0.75f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "padVol", "Strings/Pad Vol", 0.0f, 1.0f, 0.55f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        "hookVol", "Intro/Mid Hook Vol", 0.0f, 1.0f, 0.75f));

    return { p.begin(), p.end() };
}

void SwarArrangerAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    synth.prepare(currentSampleRate);
}

bool SwarArrangerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

bool SwarArrangerAudioProcessor::loadVocalFile(const juce::File& audioFile, juce::String& statusOut)
{
    if (!audioFile.existsAsFile())
    {
        statusOut = "File not found.";
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(audioFile));
    if (reader == nullptr)
    {
        statusOut = "Unsupported audio format (use WAV, MP3, FLAC, or OGG).";
        return false;
    }

    // Cap at 6 minutes to keep RAM safe on mobile/GameHub
    const int64_t maxSamples = (int64_t)(reader->sampleRate * 360.0);
    const int numSamples = (int)std::min<int64_t>(reader->lengthInSamples, maxSamples);
    if (numSamples <= 0)
    {
        statusOut = "Audio file is empty.";
        return false;
    }

    juce::AudioBuffer<float> tempBuf((int)reader->numChannels, numSamples);
    reader->read(&tempBuf, 0, numSamples, 0, true, true);

    std::vector<float> mono((size_t)numSamples, 0.0f);
    const int chCount = tempBuf.getNumChannels();
    for (int i = 0; i < numSamples; ++i)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < chCount; ++ch)
            sum += tempBuf.getSample(ch, i);
        mono[(size_t)i] = sum / (float)std::max(1, chCount);
    }

    isPlaying.store(false);
    {
        const juce::ScopedLock sl(dataLock);
        synth.allNotesOff();
        vocalMonoData = std::move(mono);
        vocalSampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
        loadedVocalName = audioFile.getFileName();
        engine.analyzeWholeMonoBuffer(vocalMonoData.data(), (int)vocalMonoData.size(), vocalSampleRate);
    }

    regenerateArrangement();
    statusOut = "Analyzed: " + audioFile.getFileName();
    return true;
}

void SwarArrangerAudioProcessor::regenerateArrangement()
{
    int bpmMode = (int)apvts.getRawParameterValue("bpmMode")->load();
    double manualBpm = (double)apvts.getRawParameterValue("manualBpm")->load();
    int genreIdx = (int)apvts.getRawParameterValue("genre")->load();
    int pianoStyleIdx = (int)apvts.getRawParameterValue("pianoStyle")->load();
    int preIntroIdx = (int)apvts.getRawParameterValue("preIntro")->load();
    int outroIdx = (int)apvts.getRawParameterValue("outroBars")->load();

    int preBars = (preIntroIdx == 0) ? 0 : (preIntroIdx == 1 ? 4 : 8);
    int outBars = (outroIdx == 0) ? 4 : 8;

    const juce::ScopedLock sl(dataLock);
    arrangement = engine.buildArrangement(bpmMode, manualBpm,
                                          (swar::Genre)genreIdx, preBars, outBars,
                                          (swar::PianoStyle)pianoStyleIdx);
    synth.allNotesOff();
    currentPlayheadBeat.store(0.0);
}

void SwarArrangerAudioProcessor::togglePlayback()
{
    bool next = !isPlaying.load();
    isPlaying.store(next);
    if (!next)
    {
        const juce::ScopedLock sl(dataLock);
        synth.allNotesOff();
    }
}

void SwarArrangerAudioProcessor::stopPlayback()
{
    isPlaying.store(false);
    currentPlayheadBeat.store(0.0);
    const juce::ScopedLock sl(dataLock);
    synth.allNotesOff();
}

juce::File SwarArrangerAudioProcessor::exportMidiFile(int trackFilter, const juce::File& targetFolder)
{
    auto snap = getArrangementSnapshot();
    juce::String suffix = (trackFilter == 0) ? "Indian_Piano_Chords"
                        : (trackFilter == 1) ? "Indian_Bass"
                        : (trackFilter == 2) ? "Indian_Strings_Pad"
                        : (trackFilter == 3) ? "Indian_Intro_Mid_Hook"
                                             : "Indian_Full_Song";

    if (!targetFolder.exists())
        targetFolder.createDirectory();

    juce::String fileName = "SwarArranger_" + suffix + "_" + juce::String((int)snap.bpm) + "BPM.mid";
    juce::File outFile = targetFolder.getChildFile(fileName);
    swar::IndianMusicEngine::exportMidiFile(snap, trackFilter, outFile);
    return outFile;
}

void SwarArrangerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (!isPlaying.load())
        return;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    const juce::ScopedLock sl(dataLock);

    double activeBpm = arrangement.bpm > 40.0 ? arrangement.bpm : 110.0;
    double beatsPerSample = (activeBpm / 60.0) / currentSampleRate;
    double totalBeats = (double)std::max(4, arrangement.totalBars) * 4.0;

    double startBeat = currentPlayheadBeat.load();
    double endBeat = startBeat + beatsPerSample * (double)numSamples;

    if (endBeat >= totalBeats)
    {
        synth.allNotesOff();
        endBeat = std::fmod(endBeat, totalBeats);
        startBeat = 0.0;
    }

    // 1. Trigger Synth Notes
    for (const auto& n : arrangement.notes)
    {
        double noteEnd = n.startBeat + n.durationBeats;
        int ch = n.track + 1;

        if (n.startBeat >= startBeat && n.startBeat < endBeat)
        {
            synth.noteOn(n.track, n.midiNote, n.velocity);
            midiMessages.addEvent(juce::MidiMessage::noteOn(ch, n.midiNote, n.velocity), 0);
        }
        if (noteEnd >= startBeat && noteEnd < endBeat)
        {
            synth.noteOff(n.track, n.midiNote);
            midiMessages.addEvent(juce::MidiMessage::noteOff(ch, n.midiNote), 0);
        }
    }

    // 2. Mix Loaded Vocal aligned after Pre-Intro Bars
    float vVol = apvts.getRawParameterValue("vocalVol")->load();
    if (!vocalMonoData.empty() && vVol > 0.001f)
    {
        double preIntroBeats = (double)arrangement.preIntroBars * 4.0;
        double secPerBeat = 60.0 / activeBpm;

        for (int s = 0; s < numSamples; ++s)
        {
            double beatNow = startBeat + beatsPerSample * (double)s;
            if (beatNow >= preIntroBeats)
            {
                double vocalSec = (beatNow - preIntroBeats) * secPerBeat;
                int idx = (int)(vocalSec * vocalSampleRate);
                if (idx >= 0 && idx < (int)vocalMonoData.size())
                {
                    float vs = vocalMonoData[(size_t)idx] * vVol;
                    for (int ch = 0; ch < numChannels; ++ch)
                        buffer.addSample(ch, s, vs);
                }
            }
        }
    }

    // 3. Render Music Layers
    float pVol = apvts.getRawParameterValue("pianoVol")->load();
    float bVol = apvts.getRawParameterValue("bassVol")->load();
    float dVol = apvts.getRawParameterValue("padVol")->load();
    float hVol = apvts.getRawParameterValue("hookVol")->load();
    synth.renderAdd(buffer, pVol, bVol, dVol, hVol);

    currentPlayheadBeat.store(endBeat);
}

void SwarArrangerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SwarArrangerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* SwarArrangerAudioProcessor::createEditor()
{
    return new SwarArrangerAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SwarArrangerAudioProcessor();
}
