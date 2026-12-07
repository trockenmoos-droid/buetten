// BÜTTEN — editor
#pragma once
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/SheetView.h"

namespace bt
{
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& label)
        : name (label), param (s.getParameter (id))
    {
        slider.setName (id);
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        addAndMakeVisible (slider);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
        slider.onValueChange = [this] { repaint(); };
        slider.addMouseListener (this, false);
    }
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (18)); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const bool hot = slider.isMouseOverOrDragging();
        g.setColour (hot ? ui::col::green : ui::col::ink);
        g.setFont (ui::font (hot ? 12.5f : 12.0f, hot, 0.03f));
        g.drawText (hot ? param->getCurrentValueAsText() : name, getLocalBounds().removeFromBottom (18), juce::Justification::centred);
    }
    juce::Slider slider;
private:
    juce::String name;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& label) : name (label)
    {
        box.setName (id);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
            box.addItemList (p->choices, 1);
        addAndMakeVisible (box);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, box);
    }
    void resized() override { box.setBounds (getLocalBounds().withTrimmedTop (15)); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (ui::col::inkSoft);
        g.setFont (ui::font (10.5f, false, 0.08f));
        g.drawText (name.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::centredLeft);
    }
    juce::ComboBox box;
private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class Toggle : public juce::TextButton
{
public:
    Toggle (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& label) : juce::TextButton (label)
    {
        setClickingTogglesState (true);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void openImageChooser();
    void showSheetMenu();
    void showPresetMenu();
    void stepPreset (int delta);
    void updateVisibility();

    Processor& proc;
    ui::Look look;
    ui::SheetView sheet;
    juce::Image backdrop;

    struct Group { juce::String title; juce::Rectangle<int> area; };
    std::vector<Group> groups;

    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Choice> choices;
    juce::OwnedArray<Toggle> toggles;
    Knob* rateKnob = nullptr;
    Choice* barsChoice = nullptr;
    Choice* scaleChoice = nullptr;

    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, presetBtn, sheetBtn, loadBtn { "Bild laden" }, lockBtn { "fix" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 600 };
    int presetSeen = -1, sheetSeen = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
}
