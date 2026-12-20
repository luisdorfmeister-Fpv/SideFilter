#pragma once
#include "PluginProcessor.h"
#include "NeonUI.h"
#include <map>

class ChoiceRow : public juce::Component
{
public:
    ChoiceRow (juce::RangedAudioParameter& p, const juce::StringArray& labels, juce::Colour accent = Neon::cyan)
        : att (p, [this] (float v) { setSel ((int) std::round (v)); })
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = buttons.add (new NeonButton (labels[i], accent));
            b->setClickingTogglesState (false);
            b->onClick = [this, i] { att.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        att.sendInitialUpdate();
    }
    void resized() override
    {
        const int n = buttons.size();
        if (n == 0) return;
        const float w = (float) getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
            buttons[i]->setBounds (juce::Rectangle<float> (w * (float) i, 0.f, w, (float) getHeight()).reduced (1.f).toNearestInt());
    }
private:
    void setSel (int s) { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == s, juce::dontSendNotification); }
    juce::OwnedArray<NeonButton> buttons;
    juce::ParameterAttachment att;
};

class SideFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SideFilterEditor (SideFilterProcessor&);
    ~SideFilterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Display;
    void timerCallback() override;
    void knob (const char* id, const juce::String& label, bool bipolar = false);
    void put (const char* id, int cx, int y, int size);
    void refreshRole();

    SideFilterProcessor& proc;
    NeonLookAndFeel laf;
    struct KnobItem { std::unique_ptr<NeonKnob> k; std::unique_ptr<juce::Label> l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::map<juce::String, KnobItem> knobs;
    std::unique_ptr<Display> display;
    std::unique_ptr<ChoiceRow> rowRole, rowSource, rowType;
    NeonButton btnBypass { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aBypass;
    juce::ComboBox chBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aCh;
    juce::Label chLabel, infoLabel;
    std::vector<std::pair<juce::Component*, juce::String>> hostTargets;
    bool sender = false, connected = false;
    juce::Rectangle<int> secFilter, secSc, secOut, secDisp;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SideFilterEditor)
};
