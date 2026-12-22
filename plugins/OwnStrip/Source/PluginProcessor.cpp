#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SSLDisplayText.h"
#include "SSLParameterMap.h"

#include <cmath>
#include <cstring>
#include <map>

namespace
{
    // ---------------------------------------------------------------- display text

    const our360::ssltext::Table* findTable (const char* id)
    {
        for (const auto& t : our360::ssltext::tables)
            if (std::strcmp (t.id, id) == 0)
                return &t;
        return nullptr;
    }

    juce::String textFor (const our360::ssltext::Table* t, float v)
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

    // Text typed by the user (or sent by the hub): exact text first, then the nearest number.
    float valueFor (const our360::ssltext::Table* t, const juce::String& text)
    {
        if (t == nullptr || t->numRuns == 0)
            return juce::jlimit (0.0f, 1.0f, text.getFloatValue());

        const auto trimmed = text.trim();
        for (int i = 0; i < t->numRuns; ++i)
        {
            if (trimmed.equalsIgnoreCase (t->runs[i].text))
            {
                const float next = i + 1 < t->numRuns ? t->runs[i + 1].from : 1.0f;
                return i + 1 < t->numRuns ? 0.5f * (t->runs[i].from + next) : t->runs[i].from;
            }
        }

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

    // ---------------------------------------------------------------- defaults / units

    float defaultFor (const juce::String& id)
    {
        // Neutral strip: filters Out, EQ flat, compressor 1:1, gate Range 0, gains 0 dB.
        if (id == "eq.in" || id == "eq.style" || id == "dyn.in")
            return 1.0f;
        if (id.endsWith ("_gain") || id.endsWith ("_frequency") || id.endsWith ("_q")
            || id == "global.input_gain" || id == "global.output_gain")
            return (id == "eq.hp_frequency" || id == "eq.lp_frequency") ? 0.0f : 0.5f;
        return 0.0f;
    }

    juce::String unitFor (const juce::String& id)
    {
        if (id.endsWith ("_gain") || id == "comp.threshold" || id == "gate.threshold" || id == "gate.range")
            return "dB";
        if (id == "eq.lf_frequency" || id == "eq.hp_frequency")
            return "Hz";
        if (id.endsWith ("_frequency"))
            return "kHz";
        if (id.endsWith ("release") || id == "gate.hold")
            return "s";
        if (id == "comp.ratio")
            return ":1";
        return {};
    }
}

// ==================================================================== layout

juce::AudioProcessorValueTreeState::ParameterLayout OwnStripProcessor::createLayout()
{
    using namespace SSLParameterMap;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::map<juce::String, std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
    juce::StringArray groupOrder;

    for (const auto& def : channelStripV6)
    {
        const juce::String id (def.logicalId);
        const juce::String group (def.group);
        const auto* table = findTable (def.logicalId);

        if (groups.find (group) == groups.end())
        {
            groups[group] = std::make_unique<juce::AudioProcessorParameterGroup> (group, group, " | ");
            groupOrder.add (group);
        }

        std::unique_ptr<juce::RangedAudioParameter> param;

        if (def.type == ParameterType::Discrete)
        {
            auto attributes = juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction ([table] (bool b, int) { return textFor (table, b ? 1.0f : 0.0f); })
                .withValueFromStringFunction ([table] (const juce::String& s) { return valueFor (table, s) >= 0.5f; });

            param = std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, def.name,
                                                                defaultFor (id) >= 0.5f, attributes);
        }
        else
        {
            auto attributes = juce::AudioParameterFloatAttributes()
                .withLabel (unitFor (id))
                .withStringFromValueFunction ([table] (float v, int) { return textFor (table, v); })
                .withValueFromStringFunction ([table] (const juce::String& s) { return valueFor (table, s); });

            param = std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, def.name,
                                                                 juce::NormalisableRange<float> (0.0f, 1.0f),
                                                                 defaultFor (id), attributes);
        }

        groups[group]->addChild (std::move (param));
    }

    for (const auto& g : groupOrder)
        layout.add (std::move (groups[g]));

    return layout;
}

// ==================================================================== processor

OwnStripProcessor::OwnStripProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "OwnStrip", createLayout())
{
    juce::StringArray ids;
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            ids.add (withId->paramID);

    hubLink = std::make_unique<OwnHubLink> (state, "channel", "RSR Strip", ids, [this] { return hubTap.take(); },
                                            [this]
                                            {
                                                const auto info = dawContext.get();
                                                return info.valid ? info.toVar() : juce::var();
                                            });
}

bool OwnStripProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

float OwnStripProcessor::value (const char* id) const
{
    if (auto* p = state.getRawParameterValue (id))
        return p->load();
    jassertfalse;
    return 0.0f;
}

our360::dsp::EqKnobs OwnStripProcessor::readEqKnobs() const
{
    our360::dsp::EqKnobs k;
    k.eqIn = flag ("eq.in");
    k.eStyle = flag ("eq.style");
    k.hpFreq = value ("eq.hp_frequency");
    k.lpFreq = value ("eq.lp_frequency");
    k.lfGain = value ("eq.lf_gain");
    k.lfFreq = value ("eq.lf_frequency");
    k.lfBell = flag ("eq.lf_bell");
    k.lmfGain = value ("eq.lmf_gain");
    k.lmfFreq = value ("eq.lmf_frequency");
    k.lmfQ = value ("eq.lmf_q");
    k.hmfGain = value ("eq.hmf_gain");
    k.hmfFreq = value ("eq.hmf_frequency");
    k.hmfQ = value ("eq.hmf_q");
    k.hfGain = value ("eq.hf_gain");
    k.hfFreq = value ("eq.hf_frequency");
    k.hfBell = flag ("eq.hf_bell");
    return k;
}

our360::dsp::DynKnobs OwnStripProcessor::readDynKnobs() const
{
    our360::dsp::DynKnobs k;
    k.dynIn = flag ("dyn.in");
    k.preEq = flag ("dyn.pre_eq");
    k.compRatio = value ("comp.ratio");
    k.compThreshold = value ("comp.threshold");
    k.compRelease = value ("comp.release");
    k.compFastAttack = flag ("comp.fast_attack");
    k.compPeak = flag ("comp.peak");
    k.gateRange = value ("gate.range");
    k.gateThreshold = value ("gate.threshold");
    k.gateHold = value ("gate.hold");
    k.gateRelease = value ("gate.release");
    k.gateExpander = flag ("gate.expand");
    k.gateFastAttack = flag ("gate.fast_attack");
    return k;
}

void OwnStripProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    const int channels = juce::jmax (1, getTotalNumOutputChannels());

    eq.setKnobs (readEqKnobs());
    eq.prepare (sampleRate, channels);

    dyn.setKnobs (readDynKnobs());
    dyn.prepare (sampleRate, channels);

    inputGain.reset (sampleRate, 0.02);
    outputGain.reset (sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (-20.0f + 40.0f * value ("global.input_gain")));
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (-20.0f + 40.0f * value ("global.output_gain")));
}

void OwnStripProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (flag ("global.bypass") || numChannels == 0)
    {
        for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        {
            const float peak = buffer.getMagnitude (ch, 0, numSamples);
            keepMax (inPeak[ch], peak);
            keepMax (outPeak[ch], peak);
        }
        hubTap.addOutput (buffer, numChannels, numSamples);
        return;
    }

    // Input / output trim: display -20..+20 dB, linear in the knob (from the v6 text; level not measured).
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (-20.0f + 40.0f * value ("global.input_gain")));
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (-20.0f + 40.0f * value ("global.output_gain")));

    const auto dynKnobs = readDynKnobs();
    eq.setKnobs (readEqKnobs());
    dyn.setKnobs (dynKnobs);

    auto* const* channels = buffer.getArrayOfWritePointers();

    if (inputGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = inputGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch][i] *= g;
        }
    }
    else
    {
        buffer.applyGain (0, numSamples, inputGain.getTargetValue());
    }

    for (int ch = 0; ch < numChannels; ++ch)
        keepMax (inPeak[juce::jmin (ch, 1)], buffer.getMagnitude (ch, 0, numSamples));

    if (dynKnobs.preEq)
    {
        dyn.process (channels, numChannels, numSamples);
        eq.process (channels, numChannels, numSamples);
    }
    else
    {
        eq.process (channels, numChannels, numSamples);
        dyn.process (channels, numChannels, numSamples);
    }

    const float sign = flag ("global.phase") ? -1.0f : 1.0f;

    if (outputGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = sign * outputGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch][i] *= g;
        }
    }
    else
    {
        buffer.applyGain (0, numSamples, sign * outputGain.getTargetValue());
    }

    for (int ch = 0; ch < numChannels; ++ch)
        keepMax (outPeak[juce::jmin (ch, 1)], buffer.getMagnitude (ch, 0, numSamples));

    keepMin (compGrDb, dynKnobs.dynIn ? dyn.getCompGainReductionDb() : 0.0f);
    keepMin (gateDb, dynKnobs.dynIn ? dyn.getGateGainDb() : 0.0f);

    hubTap.addOutput (buffer, numChannels, numSamples);
    hubTap.addGainReduction (0, dynKnobs.dynIn ? dyn.getCompGainReductionDb() : 0.0f);
    hubTap.addGainReduction (1, dynKnobs.dynIn ? dyn.getGateGainDb() : 0.0f);
}

void OwnStripProcessor::keepMax (std::atomic<float>& a, float v)
{
    float old = a.load (std::memory_order_relaxed);
    while (v > old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
}

void OwnStripProcessor::keepMin (std::atomic<float>& a, float v)
{
    float old = a.load (std::memory_order_relaxed);
    while (v < old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
}

OwnStripProcessor::Meters OwnStripProcessor::takeMeters()
{
    Meters m;
    for (int ch = 0; ch < 2; ++ch)
    {
        m.inPeak[ch] = inPeak[ch].exchange (0.0f);
        m.outPeak[ch] = outPeak[ch].exchange (0.0f);
    }

    // Each audio block writes again, so a steady reduction stays steady between reads.
    m.compGrDb = compGrDb.exchange (0.0f);
    m.gateDb = gateDb.exchange (0.0f);
    return m;
}

juce::AudioProcessorParameter* OwnStripProcessor::getBypassParameter() const
{
    return state.getParameter ("global.bypass");
}

// ==================================================================== state

void OwnStripProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void OwnStripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* OwnStripProcessor::createEditor()
{
    return new OwnStripEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OwnStripProcessor();
}
