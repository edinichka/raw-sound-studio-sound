#pragma once

// RSR Bus - our own bus compressor: the SSL Native Bus Compressor v6 model
// (dsp/OwnBusComp) plus the TUBE output stage (dsp/OwnTubeSat), as a VST3.
//
// Parameters: the bus.* logical IDs of SSLParameterMap::busCompressorV6, normalized 0..1
// with the v6 display text (BusDisplayText.h), so the hub sees the same p / v / t as for SSL.
// Extra (not SSL): sat.in, sat.drive - tube saturation after the compressor, 4x
// oversampled; it adds the oversampling latency only while it is on.

#include <JuceHeader.h>
#include <atomic>
#include "HubMeterTap.h"
#include "OwnHubLink.h"
#include "DawTrackContext.h"

#include "OwnBusComp.h"
#include "OwnTubeSat.h"

class OwnBusProcessor : public juce::AudioProcessor
{
public:
    OwnBusProcessor();
    ~OwnBusProcessor() override = default;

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

    // Meters: peaks (linear) since the last read, current gain reduction (dB, <= 0).
    struct Meters
    {
        float inPeak[2] {};
        float outPeak[2] {};
        float grDb = 0.0f;
    };

    Meters takeMeters();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    float value (const char* id) const;
    bool flag (const char* id) const { return value (id) >= 0.5f; }
    our360::dsp::BusKnobs readKnobs() const;

    void processTube (juce::AudioBuffer<float>&, int numChannels, int numSamples);
    static void keepMax (std::atomic<float>& a, float v);

    juce::AudioProcessorValueTreeState state;

    our360::dsp::OwnBusComp comp;
    our360::dsp::OwnTubeSat tube;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    int oversamplingBlock = 0;
    int tubeLatency = 0;
    bool tubeActive = false;

    std::atomic<float> inPeak[2] {}, outPeak[2] {};
    std::atomic<float> grDb { 0.0f };

    // RSR Hub: levels after the bus (pre-fader) + GR; created last, destroyed first.
    DawTrackContext dawContext;
    HubMeterTap hubTap;
    std::unique_ptr<OwnHubLink> hubLink;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnBusProcessor)
};
