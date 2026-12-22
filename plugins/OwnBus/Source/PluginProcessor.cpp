#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BusDisplayText.h"
#include "SSLParameterMap.h"

#include <cmath>
#include <cstring>

namespace
{
    const our360::bustext::Table* findTable (const char* id)
    {
        for (const auto& t : our360::bustext::tables)
            if (std::strcmp (t.id, id) == 0)
                return &t;
        return nullptr;
    }

    juce::String textFor (const our360::bustext::Table* t, float v)
    {
        if (t == nullptr || t->numRuns == 0)
            return juce::String (v, 3);

        int found = 0;
        for (int i = 0; i < t->numRuns; ++i)
        {
            if (t->runs[i].from <= v + 1.0e-5f)
                found = i;
            else
                break;
        }
        return t->runs[found].text;
    }

    float valueFor (const our360::bustext::Table* t, const juce::String& text)
    {
        if (t == nullptr || t->numRuns == 0)
            return juce::jlimit (0.0f, 1.0f, text.getFloatValue());

        const auto trimmed = text.trim();
        for (int i = 0; i < t->numRuns; ++i)
            if (trimmed.equalsIgnoreCase (t->runs[i].text))
                return t->runs[i].from;

        const double wanted = trimmed.getDoubleValue();
        int best = 0;
        double bestDist = 1.0e30;
        for (int i = 0; i < t->numRuns; ++i)
        {
            const juce::String s (t->runs[i].text);
            if (! s.containsAnyOf ("0123456789"))
                continue;
            const double d = std::abs (s.getDoubleValue() - wanted);
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return t->runs[best].from;
    }

    // Defaults of SSL Native Bus Compressor v6 (its parameter defaults at load).
    float defaultFor (const juce::String& id)
    {
        if (id == "bus.threshold") return 1.0f;
        if (id == "bus.makeup")    return 0.25f;
        if (id == "bus.attack")    return 0.8f;
        if (id == "bus.release")   return 1.0f;
        if (id == "bus.in")        return 1.0f;
        if (id == "bus.mix")       return 1.0f;
        return 0.0f;
    }

    // Discrete knobs snap to the v6 steps.
    float intervalFor (const juce::String& id)
    {
        if (id == "bus.attack")  return 0.2f;
        if (id == "bus.release") return 0.25f;
        if (id == "bus.ratio")   return 0.5f;
        return 0.0f;
    }

    juce::String unitFor (const juce::String& id)
    {
        if (id == "bus.threshold" || id == "bus.makeup") return "dB";
        if (id == "bus.attack")  return "ms";
        if (id == "bus.release") return "s";
        if (id == "bus.ratio")   return ":1";
        if (id == "bus.sc_hpf")  return "Hz";
        if (id == "bus.mix")     return "%";
        return {};
    }
}

// ==================================================================== layout

juce::AudioProcessorValueTreeState::ParameterLayout OwnBusProcessor::createLayout()
{
    using namespace SSLParameterMap;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto busGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("BUS", "BUS", " | ");

    for (const auto& def : busCompressorV6)
    {
        const juce::String id (def.logicalId);
        const auto* table = findTable (def.logicalId);
        const float interval = intervalFor (id);

        if (def.type == ParameterType::Discrete && interval == 0.0f)
        {
            busGroup->addChild (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { id, 1 }, def.name, defaultFor (id) >= 0.5f,
                juce::AudioParameterBoolAttributes()
                    .withStringFromValueFunction ([table] (bool b, int) { return textFor (table, b ? 1.0f : 0.0f); })
                    .withValueFromStringFunction ([table] (const juce::String& s) { return valueFor (table, s) >= 0.5f; })));
        }
        else
        {
            busGroup->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, 1 }, def.name, juce::NormalisableRange<float> (0.0f, 1.0f, interval),
                defaultFor (id),
                juce::AudioParameterFloatAttributes()
                    .withLabel (unitFor (id))
                    .withStringFromValueFunction ([table] (float v, int) { return textFor (table, v); })
                    .withValueFromStringFunction ([table] (const juce::String& s) { return valueFor (table, s); })));
        }
    }

    layout.add (std::move (busGroup));

    // Own extra: TUBE output stage.
    auto tubeGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("TUBE", "TUBE", " | ");

    tubeGroup->addChild (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "sat.in", 1 }, "Tube In", false,
        juce::AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? "On" : "Off"; })));

    tubeGroup->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "sat.drive", 1 }, "Tube Drive", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return "+" + juce::String (our360::dsp::OwnTubeSat::driveDb (v), 1); })
            .withValueFromStringFunction ([] (const juce::String& s)
            {
                return juce::jlimit (0.0f, 1.0f, (float) (s.retainCharacters ("0123456789.").getDoubleValue()
                                                           / our360::dsp::OwnTubeSat::maxDriveDb));
            })));

    layout.add (std::move (tubeGroup));
    return layout;
}

// ==================================================================== processor

OwnBusProcessor::OwnBusProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "OwnBus", createLayout())
{
    juce::StringArray ids;
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            ids.add (withId->paramID);

    hubLink = std::make_unique<OwnHubLink> (state, "bus", "RSR Bus", ids, [this] { return hubTap.take(); },
                                            [this]
                                            {
                                                const auto info = dawContext.get();
                                                return info.valid ? info.toVar() : juce::var();
                                            });
}

bool OwnBusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

float OwnBusProcessor::value (const char* id) const
{
    if (auto* p = state.getRawParameterValue (id))
        return p->load();
    jassertfalse;
    return 0.0f;
}

our360::dsp::BusKnobs OwnBusProcessor::readKnobs() const
{
    our360::dsp::BusKnobs k;
    k.threshold = value ("bus.threshold");
    k.makeup = value ("bus.makeup");
    k.attack = value ("bus.attack");
    k.release = value ("bus.release");
    k.ratio = value ("bus.ratio");
    k.compIn = flag ("bus.in");
    k.scHpf = value ("bus.sc_hpf");
    k.mix = value ("bus.mix");
    k.mixLock = flag ("bus.mix_lock");
    k.bypass = false;   // handled here (whole plug-in, incl. TUBE)
    return k;
}

void OwnBusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int channels = juce::jmax (1, getTotalNumOutputChannels());

    comp.setKnobs (readKnobs());
    comp.prepare (sampleRate, channels);

    oversamplingBlock = juce::jmax (1, samplesPerBlock);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing ((size_t) oversamplingBlock);
    tubeLatency = juce::roundToInt (oversampling->getLatencyInSamples());

    tube.prepare (sampleRate * 4.0, sampleRate);
    tube.setDrive (value ("sat.drive"));
    tube.reset();

    tubeActive = flag ("sat.in") && ! flag ("bus.bypass");
    setLatencySamples (tubeActive ? tubeLatency : 0);
}

void OwnBusProcessor::keepMax (std::atomic<float>& a, float v)
{
    float old = a.load (std::memory_order_relaxed);
    while (v > old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
}

void OwnBusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    for (int ch = 0; ch < numChannels; ++ch)
        keepMax (inPeak[juce::jmin (ch, 1)], buffer.getMagnitude (ch, 0, numSamples));

    if (flag ("bus.bypass") || numChannels == 0)
    {
        if (tubeActive)
        {
            tubeActive = false;
            setLatencySamples (0);
        }

        for (int ch = 0; ch < numChannels; ++ch)
            keepMax (outPeak[juce::jmin (ch, 1)], buffer.getMagnitude (ch, 0, numSamples));
        grDb.store (0.0f);
        hubTap.addOutput (buffer, numChannels, numSamples);
        return;
    }

    comp.setKnobs (readKnobs());
    comp.process (buffer.getArrayOfWritePointers(), numChannels, numSamples);
    grDb.store (flag ("bus.in") ? comp.getGainReductionDb() : 0.0f);

    processTube (buffer, numChannels, numSamples);

    for (int ch = 0; ch < numChannels; ++ch)
        keepMax (outPeak[juce::jmin (ch, 1)], buffer.getMagnitude (ch, 0, numSamples));

    hubTap.addOutput (buffer, numChannels, numSamples);
    const float gr = flag ("bus.in") ? comp.getGainReductionDb() : 0.0f;
    hubTap.addGainReduction (0, gr);
    hubTap.addGainReduction (1, gr);
}

void OwnBusProcessor::processTube (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples)
{
    const bool on = flag ("sat.in") && oversampling != nullptr;

    if (on != tubeActive)
    {
        tubeActive = on;
        setLatencySamples (on ? tubeLatency : 0);

        if (on)
        {
            oversampling->reset();
            tube.reset();
        }
    }

    if (! on)
        return;

    tube.setDrive (value ("sat.drive"));

    for (int start = 0; start < numSamples; start += oversamplingBlock)
    {
        const int n = juce::jmin (oversamplingBlock, numSamples - start);
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) start, (size_t) n);

        auto up = oversampling->processSamplesUp (block);

        float* upChannels[8] {};
        const int upCount = juce::jmin ((int) up.getNumChannels(), 8);
        for (int ch = 0; ch < upCount; ++ch)
            upChannels[ch] = up.getChannelPointer ((size_t) ch);

        tube.processShaper (upChannels, upCount, (int) up.getNumSamples());
        oversampling->processSamplesDown (block);

        float* baseChannels[8] {};
        const int baseCount = juce::jmin (numChannels, 8);
        for (int ch = 0; ch < baseCount; ++ch)
            baseChannels[ch] = buffer.getWritePointer (ch, start);

        tube.removeDc (baseChannels, baseCount, n);
    }
}

OwnBusProcessor::Meters OwnBusProcessor::takeMeters()
{
    Meters m;
    for (int ch = 0; ch < 2; ++ch)
    {
        m.inPeak[ch] = inPeak[ch].exchange (0.0f);
        m.outPeak[ch] = outPeak[ch].exchange (0.0f);
    }
    m.grDb = grDb.load();
    return m;
}

juce::AudioProcessorParameter* OwnBusProcessor::getBypassParameter() const
{
    return state.getParameter ("bus.bypass");
}

void OwnBusProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void OwnBusProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* OwnBusProcessor::createEditor()
{
    return new OwnBusEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OwnBusProcessor();
}
