#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class MidiExportTile : public juce::Component
{
public:
    MidiExportTile(juce::String titleText, juce::Colour accentCol,
                   std::function<juce::File()> exportFn,
                   std::function<void(const juce::File&)> onSavedFn)
        : title(std::move(titleText)), accent(accentCol),
          onExport(std::move(exportFn)), onSaved(std::move(onSavedFn)) {}

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(isHovered ? accent.withAlpha(0.28f) : juce::Colour(0xFF1F2430));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(accent);
        g.drawRoundedRectangle(r, 8.0f, 1.5f);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText(title, r.removeFromTop(r.getHeight() * 0.56f), juce::Justification::centredBottom);

        g.setColour(juce::Colour(0xFF9CA3AF));
        g.setFont(juce::Font(10.5f));
        g.drawText("Click to Save / Drag MIDI", r, juce::Justification::centredTop);
    }

    void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override  { isHovered = false; repaint(); }

    void mouseDown(const juce::MouseEvent&) override { dragStarted = false; }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (!dragStarted && e.getDistanceFromDragStart() <= 6 && onExport)
        {
            auto f = onExport();
            if (f.existsAsFile() && onSaved)
                onSaved(f);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragStarted && e.getDistanceFromDragStart() > 6 && onExport)
        {
            dragStarted = true;
            auto f = onExport();
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
        }
    }

private:
    juce::String title;
    juce::Colour accent;
    std::function<juce::File()> onExport;
    std::function<void(const juce::File&)> onSaved;
    bool isHovered = false;
    bool dragStarted = false;
};

class SwarArrangerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit SwarArrangerAudioProcessorEditor(SwarArrangerAudioProcessor&);
    ~SwarArrangerAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupSlider(juce::Slider& s, juce::Label& l, const juce::String& name);
    void openVocalChooser();
    juce::File getMidiExportFolder() const;

    SwarArrangerAudioProcessor& processor;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::TextButton loadVocalBtn { "1. Load Vocal (WAV / MP3)" };
    juce::TextButton generateBtn { "2. Re-Generate Music" };
    juce::TextButton playBtn { "Play" };
    juce::TextButton stopBtn { "Stop" };
    juce::TextButton openFolderBtn { "Open MIDI Folder" };

    juce::ComboBox genreBox, pianoStyleBox, bpmModeBox, preIntroBox, outroBox;
    juce::Label genreLbl, pianoStyleLbl, bpmModeLbl, manualBpmLbl, preIntroLbl, outroLbl;
    juce::Slider manualBpmSlider;

    juce::Slider vocalSlider, pianoSlider, bassSlider, padSlider, hookSlider;
    juce::Label vocalLbl, pianoLbl, bassLbl, padLbl, hookLbl;

    std::unique_ptr<MidiExportTile> tilePiano, tileBass, tileHook, tileFull;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAtt, pianoStyleAtt, bpmModeAtt, preIntroAtt, outroAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> manualBpmAtt, vocalAtt, pianoAtt, bassAtt, padAtt, hookAtt;

    swar::ArrangementData cachedArr;
    juce::String statusMessage { "Ready: Click '1. Load Vocal (WAV / MP3)' to analyze your vocal." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SwarArrangerAudioProcessorEditor)
};
