#include "PluginProcessor.h"
#include "PluginEditor.h"

BassChefAudioProcessor::BassChefAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BassChefState", createParameterLayout())
{
    pBoost  = apvts.getRawParameterValue (ParamIDs::boost);
    pFreq   = apvts.getRawParameterValue (ParamIDs::freq);
    pDrive  = apvts.getRawParameterValue (ParamIDs::drive);
    pOutput = apvts.getRawParameterValue (ParamIDs::output);
    pMix    = apvts.getRawParameterValue (ParamIDs::mix);
}

juce::AudioProcessorValueTreeState::ParameterLayout BassChefAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB");

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::boost, 1 }, "Boost",
        NormalisableRange<float> (0.0f, maxBoostDb, 0.1f), 6.0f, dbAttr));

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::freq, 1 }, "Frequency",
        NormalisableRange<float> (30.0f, 250.0f, 1.0f, 0.5f), 90.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::drive, 1 }, "Drive",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::output, 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, dbAttr));

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    return { p.begin(), p.end() };
}

bool BassChefAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void BassChefAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32) samplesPerBlock, 1 };

    for (auto* f : { &shelf[0], &shelf[1], &driveLP[0], &driveLP[1], &meterInLP, &meterOutLP })
    {
        f->coefficients = Coeffs::makeLowPass (sampleRate, 100.0f); // placeholder, allocated here (not on the audio thread)
        f->prepare (mono);
    }

    // Fixed meter band: everything below ~150 Hz counts as "bass" for the chef.
    *meterInLP.coefficients  = ArrayCoeffs::makeLowPass (sampleRate, 150.0f, 0.707f);
    *meterOutLP.coefficients = ArrayCoeffs::makeLowPass (sampleRate, 150.0f, 0.707f);

    lastBoostDb = -1000.0f;
    lastFreq = -1.0f;

    boostSmooth.reset (sampleRate, 0.05);  boostSmooth.setCurrentAndTargetValue (pBoost->load());
    outGain.reset (sampleRate, 0.05);      outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    mixSmooth.reset (sampleRate, 0.05);    mixSmooth.setCurrentAndTargetValue (pMix->load() * 0.01f);
    driveSmooth.reset (sampleRate, 0.05);  driveSmooth.setCurrentAndTargetValue (pDrive->load() * 0.01f);

    updateFilters (pBoost->load(), pFreq->load());

    dryBuffer.setSize (2, samplesPerBlock);

    envIn = envOut = 0.0f;
    envAttack  = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));  // 5 ms
    envRelease = 1.0f - std::exp (-1.0f / (0.150f * (float) sampleRate));  // 150 ms
}

void BassChefAudioProcessor::updateFilters (float boostDb, float freqHz)
{
    if (std::abs (boostDb - lastBoostDb) < 0.01f && std::abs (freqHz - lastFreq) < 0.1f)
        return;

    lastBoostDb = boostDb;
    lastFreq = freqHz;

    const auto shelfC = ArrayCoeffs::makeLowShelf (currentSampleRate, freqHz, 0.707f,
                                                   juce::Decibels::decibelsToGain (boostDb));
    const auto lpC = ArrayCoeffs::makeLowPass (currentSampleRate, freqHz, 0.707f);

    for (int ch = 0; ch < 2; ++ch)
    {
        *shelf[(size_t) ch].coefficients   = shelfC;   // no allocation: writes into existing coefficients
        *driveLP[(size_t) ch].coefficients = lpC;
    }
}

void BassChefAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);

    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples == 0 || numChannels == 0)
        return;

    if (dryBuffer.getNumSamples() < numSamples)
        dryBuffer.setSize (2, numSamples, false, false, true);

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    boostSmooth.setTargetValue (pBoost->load());
    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    mixSmooth.setTargetValue (pMix->load() * 0.01f);
    driveSmooth.setTargetValue (pDrive->load() * 0.01f);
    const float freq = pFreq->load();

    // Process in small chunks so the shelf gain glides smoothly when automated.
    constexpr int chunk = 32;
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = juce::jmin (chunk, numSamples - start);
        updateFilters (boostSmooth.skip (n), freq);

        for (int i = 0; i < n; ++i)
        {
            const int s = start + i;
            const float drive = driveSmooth.getNextValue();
            const float gain  = outGain.getNextValue();
            const float wet   = mixSmooth.getNextValue();
            const float driveGain = 1.0f + 3.0f * drive;

            float monoIn = 0.0f, monoOut = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = buffer.getWritePointer (ch);
                const float dry = dryBuffer.getSample (ch, s);

                // 1) Low-shelf bass boost
                float x = shelf[(size_t) ch].processSample (dry);

                // 2) Optional saturation of the low band only (adds harmonics so the
                //    bass is audible on small speakers). Transparent when drive == 0.
                const float low = driveLP[(size_t) ch].processSample (x);
                const float lowDriven = (1.0f - drive) * low + drive * std::tanh (low * driveGain);
                x = x - low + lowDriven;

                // 3) Output gain + dry/wet
                x *= gain;
                const float y = dry + wet * (x - dry);
                data[s] = y;

                monoIn  += dry;
                monoOut += y;
            }

            monoIn  /= (float) numChannels;
            monoOut /= (float) numChannels;

            // Envelope followers on the low band (for the chef animation)
            const float li = std::abs (meterInLP.processSample (monoIn));
            const float lo = std::abs (meterOutLP.processSample (monoOut));
            envIn  += (li > envIn  ? envAttack : envRelease) * (li - envIn);
            envOut += (lo > envOut ? envAttack : envRelease) * (lo - envOut);
        }
    }

    bassLevel.store (envOut);
    const float ratio = (envOut + 1.0e-5f) / (envIn + 1.0e-5f);
    appliedGain.store (envIn > 1.0e-4f ? juce::Decibels::gainToDecibels (ratio) : 0.0f);
}

juce::AudioProcessorEditor* BassChefAudioProcessor::createEditor()
{
    return new BassChefAudioProcessorEditor (*this);
}

void BassChefAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BassChefAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BassChefAudioProcessor();
}
