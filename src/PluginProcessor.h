#pragma once

#include "Rack.h"
#include "fjaru_ui/Eq.h"
#include "fjaru_ui/PluginCore.h"

/** fjaru-nam: a stereo NAM (Neural Amp Modeler) loader. Two copies of a model, one per channel
    (dual mono), so a stereo sound stays stereo through the amp; a cab IR after them (DESIGN.md).
    One page: the rack (L, R, CAB strips) at the top left, the tiles beside it, the column.

    Phase 1 (concept, 2026-12-17): the interface only. Only the input EQ works (the kit's Eq);
    everything else passes the audio through and is drawn grey. */
class NamProcessor final : public juce::AudioProcessor
{
public:
    /** The sound parameters (the tiles). IDs are saved in sessions: never rename, only add. */
    static const std::vector<fjaru::ui::params::Sound>& sounds();
    static constexpr int kNumPads = 0; // one page, no PLAY
    static constexpr auto kNormId = "norm";

    NamProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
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

    void getStateInformation (juce::MemoryBlock& dest) override { core.saveState (dest); }
    void setStateInformation (const void* data, int size) override
    {
        core.loadState (data, size);
        rack.stateLoaded();
        inputEq.stateLoaded();
    }

    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &core.hostLink(); }
    fjaru::ui::PluginCore& getCore() noexcept { return core; }
    Rack& getRack() noexcept { return rack; }
    fjaru::ui::Eq& getInputEq() noexcept { return inputEq; }

private:
    juce::AudioProcessorValueTreeState apvts;
    fjaru::ui::PluginCore core; // after apvts
    Rack rack { apvts };
    fjaru::ui::Eq inputEq { apvts, "inEq" }; // before the amps

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NamProcessor)
};
