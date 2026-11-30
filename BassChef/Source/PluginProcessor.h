#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

namespace ParamIDs
{
    inline constexpr const char* boost  = "boost";   // dB of low-shelf boost
    inline constexpr const char* freq   = "freq";    // shelf / bass band frequency
    inline constexpr const char* drive  = "drive";   // bass harmonic saturation
    inline constexpr const char* output = "output";  // output gain dB
    inline constexpr const char* mix    = "mix";     // dry / wet
}

class BassChefAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr float maxBoostDb = 18.0f;

    BassChefAudioProcessor();
    ~BassChefAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // --- Values read by the editor (GUI thread) for the chef animation ---
    std::atomic<float> bassLevel   { 0.0f };  // linear envelope of the boosted low band
    std::atomic<float> appliedGain { 0.0f };  // dB the low band is actually being raised right now

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    using ArrayCoeffs = juce::dsp::IIR::ArrayCoefficients<float>;

    void updateFilters (float boostDb, float freqHz);

    double currentSampleRate = 44100.0;
    float lastBoostDb = -1000.0f, lastFreq = -1.0f;

    std::array<Filter, 2> shelf;     // the actual bass boost
    std::array<Filter, 2> driveLP;   // isolates the low band for saturation
    Filter meterInLP, meterOutLP;    // mono low band before / after, for the animation

    juce::SmoothedValue<float> boostSmooth, outGain, mixSmooth, driveSmooth;
    juce::AudioBuffer<float> dryBuffer;

    float envIn = 0.0f, envOut = 0.0f;
    float envAttack = 0.0f, envRelease = 0.0f;

    std::atomic<float>* pBoost  = nullptr;
    std::atomic<float>* pFreq   = nullptr;
    std::atomic<float>* pDrive  = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pMix    = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassChefAudioProcessor)
};
