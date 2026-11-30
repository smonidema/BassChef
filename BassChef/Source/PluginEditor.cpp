#include "PluginEditor.h"

namespace
{
    const juce::Colour panelBg   (0xff15101f);
    const juce::Colour knobFace  (0xfff4f1ea);   // chef-jacket white
    const juce::Colour knobDot   (0xffd6336c);   // jacket-button pink
    const juce::Colour hatYellow (0xffffd23f);   // chef-skin yellow
}

// ============================================================================
ChefLookAndFeel::ChefLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff241a33));
    setColour (juce::Label::textColourId, hatYellow);
}

void ChefLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float r  = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  c  = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // value arc
    juce::Path bg, val;
    bg.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.strokePath (bg, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    g.setColour (hatYellow);
    g.strokePath (val, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    // knob body (chunky outline like the sprite)
    const float kr = r * 0.72f;
    g.setColour (juce::Colours::black);
    g.fillEllipse (c.x - kr - 3.0f, c.y - kr - 3.0f, (kr + 3.0f) * 2.0f, (kr + 3.0f) * 2.0f);
    g.setColour (knobFace);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colour (0xffc9c4d6));
    g.fillEllipse (c.x - kr * 0.8f, c.y - kr * 0.2f, kr * 1.6f, kr * 1.0f);
    g.setColour (knobFace);
    g.fillEllipse (c.x - kr * 0.85f, c.y - kr * 0.9f, kr * 1.7f, kr * 1.4f);

    // pointer = pink button
    const float pr = kr * 0.62f;
    const juce::Point<float> p (c.x + std::sin (angle) * pr, c.y - std::cos (angle) * pr);
    g.setColour (juce::Colours::black);
    g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
    g.setColour (knobDot);
    g.fillEllipse (p.x - 4.5f, p.y - 4.5f, 9.0f, 9.0f);
}

// ============================================================================
BassChefAudioProcessorEditor::BassChefAudioProcessorEditor (BassChefAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (chef);

    const std::array<std::pair<const char*, const char*>, 5> defs { {
        { ParamIDs::boost,  "BOOST"  },
        { ParamIDs::freq,   "FREQ"   },
        { ParamIDs::drive,  "DRIVE"  },
        { ParamIDs::output, "OUTPUT" },
        { ParamIDs::mix,    "MIX"    },
    } };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
        k.slider.setTextValueSuffix ("");
        addAndMakeVisible (k.slider);

        k.label.setText (defs[i].second, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold)));
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, defs[i].first, k.slider);
    }

    // The BOOST knob is the star of the show: make it bigger.
    knobs[0].label.setColour (juce::Label::textColourId, juce::Colour (0xffff4fa0));

    setSize (600, 560);
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

BassChefAudioProcessorEditor::~BassChefAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BassChefAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) ((now - lastTime) * 0.001);
    lastTime = now;

    const float boostDb = processor.apvts.getRawParameterValue (ParamIDs::boost)->load();
    chef.update (dt,
                 processor.bassLevel.load(),
                 boostDb / BassChefAudioProcessor::maxBoostDb,
                 processor.appliedGain.load());
}

void BassChefAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (panelBg);

    auto title = getLocalBounds().removeFromBottom (34);
    g.setColour (juce::Colour (0xff241a33));
    g.fillRect (title);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 16.0f, juce::Font::bold)));
    g.setColour (hatYellow);
    g.drawText ("BASS CHEF", title.reduced (14, 0), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
    g.drawText ("more bass  =  bigger moves", title.reduced (14, 0), juce::Justification::centredRight);
}

void BassChefAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromBottom (34);                        // title bar
    chef.setBounds (area.removeFromTop (380).reduced (10, 10).withTrimmedBottom (-10));

    auto row = area.reduced (10, 4);
    const int big = 140;
    const int small = (row.getWidth() - big) / 4;

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto col = row.removeFromLeft (i == 0 ? big : small);
        knobs[i].label.setBounds (col.removeFromTop (18));
        knobs[i].slider.setBounds (col);
    }
}
