
#pragma once

#include <JuceHeader.h>
#include <array>
#include <span>

namespace SSLParameterMap
{
    enum class ParameterType
    {
        Continuous,
        Discrete
    };

    struct ParameterDefinition
    {
        const char* logicalId;
        const char* vst3Id;
        const char* group;
        const char* name;
        const char* minDisplay;   // display text at normalized 0.0
        const char* maxDisplay;   // display text at normalized 1.0
        ParameterType type;

        // true: the Channel Link knob runs opposite to SSL's normalized value
        // (UI value = 1 - SSL value, in both directions).
        bool invertUi = false;
    };

    using Map = std::span<const ParameterDefinition>;

    // =========================================================
    // SSL NATIVE CHANNELSTRIP v6
    // From the parameter export of 2026-12-14 (37 parameters).
    // Knob directions in Channel Link:
    //   COMP threshold +10 dB -> -20 dB, LPF OUT -> 3 kHz,
    //   Q 2.5 -> 0.5 : these already match SSL v6, so no inversion.
    // =========================================================

    inline constexpr std::array<ParameterDefinition, 37> channelStripV6 =
    {{
        // EQ - FILTERS
        { "eq.lp_frequency",  "734111228",  "EQ",   "Lowpass Filter Frequency",  "Out",   "3.00",  ParameterType::Continuous },
        { "eq.hp_frequency",  "205320832",  "EQ",   "Highpass Filter Frequency", "Out",   "500.0", ParameterType::Continuous },
        { "eq.in",            "3120849",    "EQ",   "EQ In/Out",                 "Out",   "In",    ParameterType::Discrete },
        { "eq.style",         "685203228",  "EQ",   "EQ E/G",                    "G style", "E style", ParameterType::Discrete },
        { "eq.to_sidechain",  "235430679",  "EQ",   "EQ to Sidechain",           "Off",   "On",    ParameterType::Discrete },
        { "eq.filters_input", "227648450",  "EQ",   "Filters to Input",          "Off",   "On",    ParameterType::Discrete },
        { "eq.filters_side",  "99050708",   "EQ",   "Filters to Side",           "Off",   "On",    ParameterType::Discrete },

        // EQ - LF
        { "eq.lf_frequency",  "1450031708", "EQ",   "Low EQ Frequency",          "40",    "600",   ParameterType::Continuous },
        { "eq.lf_gain",       "1632171647", "EQ",   "Low EQ Gain",               "-16.5", "16.5",  ParameterType::Continuous },
        { "eq.lf_bell",       "1632026627", "EQ",   "Low EQ Bell",               "Off",   "On",    ParameterType::Discrete },

        // EQ - LMF
        { "eq.lmf_frequency", "703682364",  "EQ",   "Low Mid EQ Frequency",      "0.20",  "2.00",  ParameterType::Continuous },
        { "eq.lmf_gain",      "1970195871", "EQ",   "Low Mid EQ Gain",           "-20.0", "20.0",  ParameterType::Continuous },
        { "eq.lmf_q",         "1853731409", "EQ",   "Low Mid EQ Q",              "2.5",   "0.5",   ParameterType::Continuous },

        // EQ - HMF
        { "eq.hmf_frequency", "1120760074", "EQ",   "High Mid EQ Frequency",     "0.60",  "7.00",  ParameterType::Continuous },
        { "eq.hmf_gain",      "1277250321", "EQ",   "High Mid EQ Gain",          "-20.0", "20.0",  ParameterType::Continuous },
        { "eq.hmf_q",         "385841695",  "EQ",   "High Mid EQ Q",             "2.5",   "0.5",   ParameterType::Continuous },

        // EQ - HF
        { "eq.hf_frequency",  "1249289038", "EQ",   "High EQ Frequency",         "1.50",  "22.00", ParameterType::Continuous },
        { "eq.hf_gain",       "164281933",  "EQ",   "High EQ Gain",              "-20.0", "20.0",  ParameterType::Continuous },
        { "eq.hf_bell",       "926213921",  "EQ",   "High EQ Bell",              "Off",   "On",    ParameterType::Discrete },

        // COMPRESSOR
        { "comp.ratio",       "1192057446", "COMP", "Compressor Ratio",          "1.0",   "Inf",   ParameterType::Continuous },
        { "comp.threshold",   "32000326",   "COMP", "Compressor Threshold",      "10.0",  "-20.0", ParameterType::Continuous },
        { "comp.release",     "1065420706", "COMP", "Compressor Release",        "0.1",   "4.0",   ParameterType::Continuous },
        { "comp.fast_attack", "1404864214", "COMP", "Compressor Fast Attack",    "Off",   "On",    ParameterType::Discrete },
        { "comp.peak",        "792671562",  "COMP", "Compressor Peak",           "Off",   "On",    ParameterType::Discrete },

        // GATE / EXPANDER
        { "gate.range",       "788214610",  "GATE", "Gate Range",                "0.0",   "40.0",  ParameterType::Continuous },
        { "gate.threshold",   "1568918528", "GATE", "Gate Threshold",            "-30.0", "10.0",  ParameterType::Continuous },
        { "gate.hold",        "579331082",  "GATE", "Gate Hold",                 "0.0",   "4.0",   ParameterType::Continuous },
        { "gate.release",     "1672605916", "GATE", "Gate Release",              "0.1",   "4.0",   ParameterType::Continuous },
        { "gate.expand",      "1641692690", "GATE", "Expander/Gate",             "Gate",  "Expander", ParameterType::Discrete },
        { "gate.fast_attack", "1652374938", "GATE", "Gate Fast Attack",          "Off",   "On",    ParameterType::Discrete },

        // DYNAMICS ROUTING
        { "dyn.in",           "1862074425", "DYN",  "Dynamics In",               "Out",   "In",    ParameterType::Discrete },
        { "dyn.pre_eq",       "106930831",  "DYN",  "Dynamics Pre EQ",           "Off",   "On",    ParameterType::Discrete },
        { "dyn.sc_listen",    "1654647536", "DYN",  "S/Chain Listen",            "Off",   "On",    ParameterType::Discrete },

        // GLOBAL
        { "global.input_gain",  "1706566249", "GLOBAL", "Input Gain",            "N/A",   "N/A",   ParameterType::Continuous },
        { "global.output_gain", "874183680",  "GLOBAL", "Output Gain",           "N/A",   "N/A",   ParameterType::Continuous },
        { "global.phase",       "987952762",  "GLOBAL", "Phase",                 "Off",   "On",    ParameterType::Discrete },
        { "global.bypass",      "745210809",  "GLOBAL", "Bypass",                "Off",   "On",    ParameterType::Discrete }
    }};

    // =========================================================
    // SSL NATIVE BUS COMPRESSOR v6 (6.5.0)
    // 10 parameters.
    // No side-chain input bus. Discrete steps (normalized):
    //   attack 0.1 / 0.3 / 1 / 3 / 10 / 30 ms at 0, 0.2, ... 1.0
    //   release 0.1 / 0.3 / 0.6 / 1.2 s / Auto at 0, 0.25, ... 1.0
    //   ratio 2 / 4 / 20 at 0, 0.5, 1.0
    // =========================================================

    inline constexpr std::array<ParameterDefinition, 10> busCompressorV6 =
    {{
        { "bus.threshold", "602006635",  "BUS", "Threshold",     "-20.0", "20.0",  ParameterType::Continuous },
        { "bus.makeup",    "1227354120", "BUS", "Makeup Gain",   "-5.0",  "15.0",  ParameterType::Continuous },
        { "bus.attack",    "740224584",  "BUS", "Attack",        "0.1",   "30",    ParameterType::Discrete },
        { "bus.release",   "1090594823", "BUS", "Release",       "0.1",   "Auto",  ParameterType::Discrete },
        { "bus.ratio",     "108285963",  "BUS", "Ratio",         "2",     "20",    ParameterType::Discrete },
        { "bus.in",        "792670356",  "BUS", "Compressor In", "Out",   "In",    ParameterType::Discrete },
        { "bus.sc_hpf",    "1362307156", "BUS", "Sidechain HPF", "Out",   "185.0", ParameterType::Continuous },
        { "bus.mix",       "77372",      "BUS", "Dry/Wet Mix",   "0.0",   "100.0", ParameterType::Continuous },
        { "bus.mix_lock",  "267013049",  "BUS", "Mix Lock",      "Off",   "On",    ParameterType::Discrete },
        { "bus.bypass",    "1652125811", "BUS", "Bypass",        "Off",   "On",    ParameterType::Discrete }
    }};

    // =========================================================
    // MAP SELECTION
    // =========================================================

    inline juce::String getParameterIdOf(juce::AudioProcessorParameter* parameter)
    {
        if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*>(parameter))
            return hosted->getParameterID();

        return {};
    }

    // SSL Native Bus Compressor v6 by its name, SSL Native Channelstrip v6 otherwise.
    inline bool isBusCompressor(juce::AudioProcessor& plugin)
    {
        return plugin.getName().containsIgnoreCase("Bus Compressor");
    }

    inline Map mapFor(juce::AudioProcessor& plugin)
    {
        if (isBusCompressor(plugin))
            return Map { busCompressorV6 };

        return Map { channelStripV6 };
    }

    inline const char* mapNameFor(juce::AudioProcessor& plugin)
    {
        return isBusCompressor(plugin) ? "SSL Native Bus Compressor v6"
                                       : "SSL Native Channelstrip v6";
    }

    // =========================================================
    // LOOKUP
    // =========================================================

    inline const ParameterDefinition* findDefinition(
        Map map,
        const juce::String& logicalId)
    {
        for (const auto& definition : map)
        {
            if (logicalId == definition.logicalId)
                return &definition;
        }

        return nullptr;
    }

    inline juce::AudioProcessorParameter* findParameter(
        juce::AudioProcessor& plugin,
        const ParameterDefinition& definition)
    {
        for (auto* parameter : plugin.getParameters())
        {
            if (parameter != nullptr
                && getParameterIdOf(parameter) == definition.vst3Id)
                return parameter;
        }

        return nullptr;
    }

    // Convenience lookup (linear search: cache the result when calling it
    // often, as the Channel Link editor does).
    inline juce::AudioProcessorParameter* findParameter(
        juce::AudioProcessor& plugin,
        const juce::String& logicalId)
    {
        const auto* definition = findDefinition(mapFor(plugin), logicalId);

        if (definition == nullptr)
            return nullptr;

        return findParameter(plugin, *definition);
    }
}
