#pragma once

#include "PluginProcessor.h"
#include "ChefView.h"

class ChefLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ChefLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class BassChefAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit BassChefAudioProcessorEditor (BassChefAudioProcessor&);
    ~BassChefAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    BassChefAudioProcessor& processor;
    ChefLookAndFeel lnf;
    ChefView chef;
    std::array<Knob, 5> knobs;
    double lastTime = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassChefAudioProcessorEditor)
};
