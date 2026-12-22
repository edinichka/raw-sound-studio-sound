#pragma once

// RSR Strip - our own channel strip: the SSL Native Channelstrip v6 models
// from dsp/ (EQ + filters, compressor, gate/expander) in a VST3.
//
// Parameters use the Channel Link logical IDs (eq.*, comp.*, gate.*, dyn.*, global.*),
// all normalized 0..1 like the v6 VST3 parameters, and show the same display text as v6
// (SSLDisplayText.h). So hub <-> plugin messages (p, v, t) are the same as for SSL.

#include <JuceHeader.h>
#include <atomic>

#include "OwnStripEq.h"
#include "OwnStripDynamics.h"
#include "HubMeterTap.h"
#include "OwnHubLink.h"
#include "DawTrackContext.h"

class OwnStripProcessor : public juce::AudioProcessor
{
public:
    OwnStripProcessor();
    ~OwnStripProcessor() override = default;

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

    juce::AudioProcessorParameter* getBypassParameter() const override;

    // Studio One reports the track (name, number, fader...) through this.
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &dawContext; }

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }

    // Meters. The audio thread keeps the extreme value since the last read;
    // the editor takes it with takeMeters() (peaks in linear gain, GR / gate in dB).
    struct Meters
    {
        float inPeak[2] {};
        float outPeak[2] {};
        float compGrDb = 0.0f;     // <= 0
        float gateDb = 0.0f;       // <= 0
    };

    Meters takeMeters();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    float value (const char* id) const;   // normalized 0..1
    bool flag (const char* id) const { return value (id) >= 0.5f; }

    our360::dsp::EqKnobs readEqKnobs() const;
    our360::dsp::DynKnobs readDynKnobs() const;

    juce::AudioProcessorValueTreeState state;

    static void keepMax (std::atomic<float>& a, float v);
    static void keepMin (std::atomic<float>& a, float v);

    std::atomic<float> inPeak[2] {}, outPeak[2] {};
    std::atomic<float> compGrDb { 0.0f }, gateDb { 0.0f };

    our360::dsp::OwnStripEq eq;
    our360::dsp::OwnStripDynamics dyn;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain { 1.0f }, outputGain { 1.0f };

    // RSR Hub: levels after the strip (pre-fader) + comp / gate GR; created last, destroyed first.
    DawTrackContext dawContext;
    HubMeterTap hubTap;
    std::unique_ptr<OwnHubLink> hubLink;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnStripProcessor)
};
