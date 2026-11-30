#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

/**
    The animated chef. The more the bass is boosted (and the harder the bass hits),
    the bigger the action:

        CHILL  -> idle / shrug
        STROLL -> walking
        COOKING-> tossing the pan
        RUSH!  -> running
        JUMP!! -> jumping on every kick
*/
class ChefView : public juce::Component
{
public:
    enum Stage { Chill = 0, Stroll, Cooking, Rush, Jump, NumStages };

    ChefView();

    /** Call ~60x per second from the editor's timer.
        @param dt          seconds since last call
        @param bassLevel   linear envelope of the (boosted) low band
        @param boost01     boost knob position 0..1
        @param appliedDb   how many dB the bass is currently being raised
    */
    void update (float dt, float bassLevel, float boost01, float appliedDb);

    void paint (juce::Graphics&) override;

    float getIntensity() const noexcept { return intensity; }
    int   getStage() const noexcept     { return stage; }

private:
    static std::vector<juce::Image> loadStrip (const void* data, int size, int frameSize);
    const juce::Image& currentFrame() const;

    std::array<std::vector<juce::Image>, NumStages> anims;

    float intensity = 0.0f;     // smoothed 0..1 (decides the stage)
    float level01   = 0.0f;     // instant bass level 0..1
    float prevLevel = 0.0f;
    float pulse     = 0.0f;     // kick-drum hit detector 0..1
    float shownDb   = 0.0f;
    float boostKnob = 0.0f;

    int   stage = Chill;
    float phase = 0.0f;
    int   frame = 0;

    // jump physics
    float jumpY = 0.0f, jumpVel = 0.0f, crouchTimer = 0.0f, groundTimer = 0.0f;
    bool  airborne = false;

    float hitCooldown = 0.0f;
    float time = 0.0f;
    juce::Point<float> shake;

    struct Ring { float radius, alpha; };
    std::vector<Ring> rings;

    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChefView)
};
