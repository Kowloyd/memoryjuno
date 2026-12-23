// Turns the JUCE-free parameter table into host parameters.
#pragma once
#include "../Params.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace mj
{
inline juce::String formatValue (const ParamDef& d, float v)
{
    const juce::String u (d.unit);
    if (d.kind == Kind::Int) return juce::String ((int) std::lround (v)) + (u.isEmpty() ? "" : " " + u);
    if (u == "%") return juce::String ((int) std::lround (v * 100)) + " %";
    if (u == "Hz") return v >= 1000 ? juce::String (v / 1000, 2) + " kHz" : juce::String (v, v < 10 ? 2 : 0) + " Hz";
    if (u == "s") return v < 1 ? juce::String (v * 1000, v < .01f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    if (u == "deg") return juce::String ((int) std::lround (v)) + juce::String::fromUTF8 ("\xc2\xb0");
    if (u == "x") return juce::String (v, 2) + "x";
    return juce::String (v, 1) + (u.isEmpty() ? "" : " " + u);
}
inline float parseValue (const ParamDef& d, const juce::String& s)
{
    float v = s.retainCharacters ("0123456789.-").getFloatValue();
    if (d.unit == "%") v /= 100;
    if (d.unit == "Hz" && s.containsIgnoreCase ("k")) v *= 1000;
    if (d.unit == "s" && s.containsIgnoreCase ("ms")) v /= 1000;
    return d.clamp (v);
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& def : params())
    {
        const ParamDef* d = &def;                    // the table lives for the whole program
        const juce::ParameterID id { d->id, 1 };
        switch (d->kind)
        {
            case Kind::Toggle: layout.add (std::make_unique<juce::AudioParameterBool> (id, d->name, d->def > .5f)); break;
            case Kind::Choice: { juce::StringArray c; for (auto& s : d->choices) c.add (s); layout.add (std::make_unique<juce::AudioParameterChoice> (id, d->name, c, (int) d->def)); break; }
            case Kind::Int: layout.add (std::make_unique<juce::AudioParameterInt> (id, d->name, (int) d->min, (int) d->max, (int) d->def,
                                juce::AudioParameterIntAttributes().withStringFromValueFunction ([d] (int v, int) { return formatValue (*d, (float) v); }))); break;
            case Kind::Float:
            {
                juce::NormalisableRange<float> r (d->min, d->max);
                if (d->mid != 0) r.setSkewForCentre (d->mid);
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, d->name, r, d->def,
                            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([d] (float v, int) { return formatValue (*d, v); })
                                                                 .withValueFromStringFunction ([d] (const juce::String& s) { return parseValue (*d, s); })));
                break;
            }
        }
    }
    return layout;
}
}
