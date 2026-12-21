#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui
{
// Colours taken from the original faceplate: black panel, red tone sources, blue filter, beige sections.
inline const juce::Colour panel    { 0xff171717 };
inline const juce::Colour red      { 0xffd8504a };
inline const juce::Colour blue     { 0xff3f93d6 };
inline const juce::Colour beige    { 0xffd2c3a3 };
inline const juce::Colour text     { 0xffe9e4d8 };
inline const juce::Colour dim      { 0xff9a968c };
inline const juce::Colour cap      { 0xffe6e6e6 };
}

class MG1LookAndFeel : public juce::LookAndFeel_V4
{
public:
    MG1LookAndFeel();
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

// Multi-position panel switch (horizontal or vertical) bound to a choice / bool parameter.
class SwitchControl : public juce::Component
{
public:
    SwitchControl (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int numPositions, bool vertical, bool reversed = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { pick (e2i (e), true); }
    void mouseDrag (const juce::MouseEvent& e) override { pick (e2i (e), false); }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    int positionOf (juce::Point<float>) const;
    int  currentIndex() const { return index; }
private:
    int e2i (const juce::MouseEvent& e) const { return positionOf (e.position); }
    void pick (int idx, bool begin);
    juce::RangedAudioParameter* param;
    juce::ParameterAttachment attachment;
    int n, index = 0; bool vertical, reversed;
};

class MegaGammaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MegaGammaEditor (MegaGammaProcessor&);
    ~MegaGammaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override {}
    static constexpr int kWidth = 1200, kBaseHeight = 650, kDrawerHeight = 214;
    void setDrawer (bool options, bool service);   // used by the screenshot tool too

private:
    struct Box { juce::Rectangle<int> r; juce::Colour c; juce::String title; };
    struct Knob;
    void timerCallback() override;
    void layoutDrawer();
    void refreshPresetMenu();
    void applyPreset (int menuId);
    void stepPreset (int delta);
    void promptSave();

    juce::Slider& addSlider (const juce::String& id, juce::Rectangle<int> r, juce::Slider::SliderStyle = juce::Slider::LinearVertical);
    SwitchControl& addSwitch (const juce::String& id, juce::Rectangle<int> r, int n, bool vertical, bool reversed = false);
    void addCaption (const juce::String& s, juce::Rectangle<int> r, juce::Colour c = ui::text, float size = 10.0f, bool tab = false, juce::Colour tabCol = {});

    struct Caption { juce::String s; juce::Rectangle<int> r; juce::Colour c; float size; bool tab; juce::Colour tabCol; };
    struct Scale { juce::Rectangle<int> r; int kind; };   // kind 0: 10..0, 1: 1..5
    struct Icon { juce::Rectangle<int> r; int type; };    // wave icons

    MegaGammaProcessor& proc;
    MG1LookAndFeel lnf;
    std::vector<Box> boxes; std::vector<Caption> captions; std::vector<Scale> scales; std::vector<Icon> icons;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<SwitchControl> switches;
    juce::OwnedArray<juce::Label> drawerLabels;
    juce::OwnedArray<juce::Component> drawerControls;
    juce::OwnedArray<juce::ComboBox> drawerCombos;
    // attachments must be destroyed BEFORE the components they observe: declared last
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    juce::Rectangle<int> ledRect;
    bool ledOn = false;

    juce::ComboBox presetBox; juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, initBtn { "Init" },
                   optionsBtn { "OPTIONS" }, serviceBtn { "SERVICE" }, resetBtn { "Reset to nominal" };
    juce::MidiKeyboardComponent keyboard;
    bool showOptions = false, showService = false;
    juce::Rectangle<int> optionsArea, serviceArea;
    int lastPresetId = 1;
};
