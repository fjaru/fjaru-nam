#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace fjaru::ui::params;

const std::vector<Sound>& NamProcessor::sounds()
{
    static const std::vector<Sound> s {
        db ("drive", "Drive", -20.0f, 20.0f, 0.0f, "DRIVE: how hard the signal hits the amp (both sides).").rollsIn (-6.0f, 14.0f),
        db ("spread", "Spread", 0.0f, 12.0f, 0.0f,
            "SPREAD: the left amp is driven harder and the right one softer, by half this each: width from a mono source with one model.")
            .rollsIn (0.0f, 8.0f)
            .leansTo (0.0f, 0.4f),
        db ("bass", "Bass", -12.0f, 12.0f, 0.0f, "BASS: the lows after the amp.").rollsIn (-6.0f, 6.0f),
        db ("mid", "Mid", -12.0f, 12.0f, 0.0f, "MID: the mids after the amp.").rollsIn (-6.0f, 6.0f),
        db ("treble", "Treble", -12.0f, 12.0f, 0.0f, "TREBLE: the highs after the amp.").rollsIn (-6.0f, 6.0f),
        db ("gate", "Gate", -90.0f, -20.0f, -90.0f,
            "GATE: a noise gate before the amps, closing under this level (one envelope for both sides). All the way down: off.")
            .keepsDefault (0.8f),
        choice ("size", "Size", { "LITE", "FULL" }, 1,
                "SIZE: an A2 model's quality. FULL: the best sound. LITE: about a fifth of the CPU. (An older A1 model has one size.)")
            .keepsDefault (1.0f)
            .notOnPads(),
    };
    return s;
}

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addSound (layout, NamProcessor::sounds());
    addOutput (layout);
    fjaru::ui::Eq::addParameters (layout, "inEq");
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { NamProcessor::kNormId, 1 }, "Norm", true));
    return layout;
}
} // namespace

NamProcessor::NamProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout()),
      core (*this, apvts, sounds(), kNumPads)
{
    core.macros().addRollable (rack); // the dice picks the left amp from its folder
}

void NamProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    core.prepare (sampleRate, samplesPerBlock);
    inputEq.prepare (sampleRate);
}

bool NamProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && layouts.getMainInputChannelSet() == out;
}

void NamProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    core.begin (buffer, midi);
    inputEq.process (buffer);
    // Phase 2: gate, the two amps (L, R), tone, cab, NORM.
    core.end (buffer); // MIX, DELTA, OUT, LIMIT
}

juce::AudioProcessorEditor* NamProcessor::createEditor() { return new NamEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NamProcessor(); }
