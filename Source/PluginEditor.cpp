#include "PluginEditor.h"

SwarArrangerAudioProcessorEditor::SwarArrangerAudioProcessorEditor(SwarArrangerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(780, 560);

    // Top Action Buttons
    loadVocalBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFDC2626));
    loadVocalBtn.onClick = [this] { openVocalChooser(); };
    addAndMakeVisible(loadVocalBtn);

    generateBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFD97706));
    generateBtn.onClick = [this]
    {
        processor.regenerateArrangement();
        cachedArr = processor.getArrangementSnapshot();
        statusMessage = "Music updated! Click any MIDI button below to save for FL Studio.";
        repaint();
    };
    addAndMakeVisible(generateBtn);

    playBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF059669));
    playBtn.onClick = [this] { processor.togglePlayback(); };
    addAndMakeVisible(playBtn);

    stopBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4B5563));
    stopBtn.onClick = [this] { processor.stopPlayback(); };
    addAndMakeVisible(stopBtn);

    openFolderBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2563EB));
    openFolderBtn.onClick = [this]
    {
        auto dir = getMidiExportFolder();
        dir.createDirectory();
        dir.revealToUser();
        statusMessage = "MIDI Folder: " + dir.getFullPathName();
        repaint();
    };
    addAndMakeVisible(openFolderBtn);

    // Dropdowns
    auto setupBox = [this](juce::ComboBox& box, juce::Label& lbl, const juce::String& text, const juce::StringArray& items)
    {
        box.addItemList(items, 1);
        addAndMakeVisible(box);
        lbl.setText(text, juce::dontSendNotification);
        lbl.setFont(juce::Font(11.5f, juce::Font::bold));
        lbl.setColour(juce::Label::textColourId, juce::Colour(0xFF9CA3AF));
        addAndMakeVisible(lbl);
    };

    setupBox(genreBox, genreLbl, "GENRE", { "Auto Detect", "Dance / Item Song", "Romantic Ballad", "Sad / Dard", "Desi Folk" });
    setupBox(pianoStyleBox, pianoStyleLbl, "PIANO CHORDS", { "Genre Pattern", "Basic Block Chords", "Basic 2-Beat Chords" });
    setupBox(bpmModeBox, bpmModeLbl, "BPM MODE", { "Auto Vocal BPM", "Manual BPM" });
    setupBox(preIntroBox, preIntroLbl, "INTRO BARS", { "0 Bars", "4 Bars", "8 Bars" });
    setupBox(outroBox, outroLbl, "OUTRO BARS", { "4 Bars", "8 Bars" });

    genreAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "genre", genreBox);
    pianoStyleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "pianoStyle", pianoStyleBox);
    bpmModeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "bpmMode", bpmModeBox);
    preIntroAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "preIntro", preIntroBox);
    outroAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "outroBars", outroBox);

    // Manual BPM Slider
    manualBpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    manualBpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 22);
    addAndMakeVisible(manualBpmSlider);
    manualBpmLbl.setText("MANUAL BPM", juce::dontSendNotification);
    manualBpmLbl.setFont(juce::Font(11.5f, juce::Font::bold));
    manualBpmLbl.setColour(juce::Label::textColourId, juce::Colour(0xFF9CA3AF));
    addAndMakeVisible(manualBpmLbl);
    manualBpmAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "manualBpm", manualBpmSlider);

    // Mixer Knobs
    setupSlider(vocalSlider, vocalLbl, "Loaded Vocal");
    setupSlider(pianoSlider, pianoLbl, "Indian Piano");
    setupSlider(bassSlider, bassLbl, "Bass");
    setupSlider(padSlider, padLbl, "Strings / Pad");
    setupSlider(hookSlider, hookLbl, "Intro/Mid Hook");

    vocalAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "vocalVol", vocalSlider);
    pianoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "pianoVol", pianoSlider);
    bassAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "bassVol", bassSlider);
    padAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "padVol", padSlider);
    hookAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "hookVol", hookSlider);

    // MIDI Export / Drag Tiles
    auto onSaved = [this](const juce::File& f)
    {
        statusMessage = "Saved MIDI: " + f.getFullPathName();
        repaint();
    };

    tilePiano = std::make_unique<MidiExportTile>("Indian Piano Chords", juce::Colour(0xFFF59E0B),
        [this] { return processor.exportMidiFile(0, getMidiExportFolder()); }, onSaved);
    tileBass  = std::make_unique<MidiExportTile>("Bassline MIDI", juce::Colour(0xFF3B82F6),
        [this] { return processor.exportMidiFile(1, getMidiExportFolder()); }, onSaved);
    tileHook  = std::make_unique<MidiExportTile>("Intro / Mid Hook", juce::Colour(0xFFEC4899),
        [this] { return processor.exportMidiFile(3, getMidiExportFolder()); }, onSaved);
    tileFull  = std::make_unique<MidiExportTile>("Full Song MIDI", juce::Colour(0xFF10B981),
        [this] { return processor.exportMidiFile(-1, getMidiExportFolder()); }, onSaved);

    addAndMakeVisible(*tilePiano);
    addAndMakeVisible(*tileBass);
    addAndMakeVisible(*tileHook);
    addAndMakeVisible(*tileFull);

    cachedArr = processor.getArrangementSnapshot();
    startTimerHz(15);
}

juce::File SwarArrangerAudioProcessorEditor::getMidiExportFolder() const
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("SwarArranger_MIDI");
}

void SwarArrangerAudioProcessorEditor::openVocalChooser()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Select Vocal Audio File (WAV, MP3, FLAC, OGG)",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory),
        "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f.existsAsFile())
        {
            juce::String msg;
            processor.loadVocalFile(f, msg);
            cachedArr = processor.getArrangementSnapshot();
            statusMessage = msg + " | Press Play or click a MIDI tile to save.";
            repaint();
        }
    });
}

void SwarArrangerAudioProcessorEditor::setupSlider(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 18);
    s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFFF59E0B));
    s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    addAndMakeVisible(s);

    l.setText(name, juce::dontSendNotification);
    l.setJustificationType(juce::Justification::centred);
    l.setFont(juce::Font(11.5f, juce::Font::bold));
    l.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(l);
}

void SwarArrangerAudioProcessorEditor::timerCallback()
{
    cachedArr = processor.getArrangementSnapshot();
    playBtn.setButtonText(processor.getIsPlaying() ? "Pause" : "Play");
    repaint();
}

void SwarArrangerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF111319));

    // Header bar
    g.setColour(juce::Colour(0xFF1A1E28));
    g.fillRect(0, 0, getWidth(), 64);

    g.setColour(juce::Colour(0xFFF59E0B));
    g.setFont(juce::Font(20.0f, juce::Font::bold));
    g.drawText("SWAR ARRANGER AI", 18, 8, 260, 26, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xFF9CA3AF));
    g.setFont(juce::Font(11.5f));
    g.drawText("Standalone Indian Vocal-to-Music & Piano Chords", 18, 36, 300, 18, juce::Justification::centredLeft);

    // Detected Badges
    auto drawBadge = [&](int x, const juce::String& label, const juce::String& val, juce::Colour col)
    {
        juce::Rectangle<float> box((float)x, 12.0f, 142.0f, 40.0f);
        g.setColour(juce::Colour(0xFF111319));
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(col.withAlpha(0.75f));
        g.drawRoundedRectangle(box, 6.0f, 1.2f);
        g.setColour(juce::Colour(0xFF9CA3AF));
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(label, box.withHeight(14.0f).translated(0, 2), juce::Justification::centred);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText(val, box.withTrimmedTop(14.0f), juce::Justification::centred);
    };

    drawBadge(322, "DETECTED THAAT / SCALE", cachedArr.getScaleName(), juce::Colour(0xFFF59E0B));
    drawBadge(472, "ACTIVE BPM", juce::String((int)cachedArr.bpm) + " BPM", juce::Colour(0xFF3B82F6));
    drawBadge(622, "GENRE VIBE", cachedArr.getGenreName(), juce::Colour(0xFFEC4899));

    // Timeline Visualization Box
    juce::Rectangle<float> tl(18.0f, 200.0f, (float)getWidth() - 36.0f, 80.0f);
    g.setColour(juce::Colour(0xFF1A1E28));
    g.fillRoundedRectangle(tl, 8.0f);
    g.setColour(juce::Colour(0xFF2D3343));
    g.drawRoundedRectangle(tl, 8.0f, 1.0f);

    if (!cachedArr.bars.empty())
    {
        float barW = (tl.getWidth() - 16.0f) / (float)cachedArr.bars.size();
        for (size_t i = 0; i < cachedArr.bars.size(); ++i)
        {
            juce::Colour col = juce::Colour(0xFF3B82F6);
            juce::String tag = "IN";
            if (cachedArr.bars[i].section == swar::SectionType::Vocal)      { col = juce::Colour(0xFF10B981); tag = "VOX"; }
            else if (cachedArr.bars[i].section == swar::SectionType::Mid)   { col = juce::Colour(0xFFEC4899); tag = "MID"; }
            else if (cachedArr.bars[i].section == swar::SectionType::Outro) { col = juce::Colour(0xFF8B5CF6); tag = "OUT"; }

            juce::Rectangle<float> br(tl.getX() + 8.0f + (float)i * barW, tl.getY() + 14.0f, std::max(2.0f, barW - 2.0f), 52.0f);
            g.setColour(col.withAlpha(0.75f));
            g.fillRoundedRectangle(br, 3.0f);

            if (barW >= 24.0f)
            {
                g.setColour(juce::Colours::white);
                g.setFont(juce::Font(9.5f, juce::Font::bold));
                g.drawText(tag, br.withHeight(22.0f), juce::Justification::centred);
                g.setColour(juce::Colour(0xFFFEF08A));
                g.setFont(juce::Font(11.0f, juce::Font::bold));
                g.drawText(cachedArr.bars[i].chordName, br.withTrimmedTop(22.0f), juce::Justification::centred);
            }
        }

        double totalBeats = (double)cachedArr.bars.size() * 4.0;
        if (totalBeats > 0.0)
        {
            float px = tl.getX() + 8.0f + (float)(processor.getCurrentPlayheadBeat() / totalBeats) * (tl.getWidth() - 16.0f);
            g.setColour(juce::Colours::white);
            g.drawLine(px, tl.getY() + 6.0f, px, tl.getBottom() - 6.0f, 2.0f);
        }
    }

    // Bottom Status Bar
    juce::Rectangle<int> statusBar(0, getHeight() - 32, getWidth(), 32);
    g.setColour(juce::Colour(0xFF1A1E28));
    g.fillRect(statusBar);
    g.setColour(juce::Colour(0xFFD1D5DB));
    g.setFont(juce::Font(11.5f));
    g.drawText(statusMessage, statusBar.reduced(16, 0), juce::Justification::centredLeft, true);
}

void SwarArrangerAudioProcessorEditor::resized()
{
    // Row 1: Action Buttons
    loadVocalBtn.setBounds(18, 76, 200, 36);
    generateBtn.setBounds(228, 76, 165, 36);
    playBtn.setBounds(403, 76, 95, 36);
    stopBtn.setBounds(506, 76, 85, 36);
    openFolderBtn.setBounds(602, 76, 160, 36);

    // Row 2: Settings
    genreLbl.setBounds(18, 124, 134, 16);        genreBox.setBounds(18, 142, 134, 28);
    pianoStyleLbl.setBounds(160, 124, 146, 16);  pianoStyleBox.setBounds(160, 142, 146, 28);
    bpmModeLbl.setBounds(314, 124, 126, 16);     bpmModeBox.setBounds(314, 142, 126, 28);
    manualBpmLbl.setBounds(448, 124, 136, 16);   manualBpmSlider.setBounds(448, 142, 136, 28);
    preIntroLbl.setBounds(592, 124, 80, 16);     preIntroBox.setBounds(592, 142, 80, 28);
    outroLbl.setBounds(680, 124, 82, 16);        outroBox.setBounds(680, 142, 82, 28);

    // Row 4: Mixer Knobs (5 Knobs)
    int knobY = 312;
    int knobW = 136;
    int startX = 24;
    int gap = 148;
    vocalLbl.setBounds(startX + gap * 0, knobY - 18, knobW, 18); vocalSlider.setBounds(startX + gap * 0, knobY, knobW, 92);
    pianoLbl.setBounds(startX + gap * 1, knobY - 18, knobW, 18); pianoSlider.setBounds(startX + gap * 1, knobY, knobW, 92);
    bassLbl.setBounds(startX + gap * 2, knobY - 18, knobW, 18);  bassSlider.setBounds(startX + gap * 2, knobY, knobW, 92);
    padLbl.setBounds(startX + gap * 3, knobY - 18, knobW, 18);   padSlider.setBounds(startX + gap * 3, knobY, knobW, 92);
    hookLbl.setBounds(startX + gap * 4, knobY - 18, knobW, 18);  hookSlider.setBounds(startX + gap * 4, knobY, knobW, 92);

    // Row 5: MIDI Save / Drag Tiles
    int tileY = 440;
    int tileW = 176;
    int tileH = 70;
    tilePiano->setBounds(18,  tileY, tileW, tileH);
    tileBass->setBounds(206,  tileY, tileW, tileH);
    tileHook->setBounds(394,  tileY, tileW, tileH);
    tileFull->setBounds(582,  tileY, tileW, tileH);
}
