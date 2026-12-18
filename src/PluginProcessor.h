#pragma once

#include <juce_dsp/juce_dsp.h>

#include "AmpEngine.h"
#include "Rack.h"
#include "Tone.h"
#include "fjaru_ui/Eq.h"
#include "fjaru_ui/PluginCore.h"

/** fjaru-nam: a stereo NAM (Neural Amp Modeler) loader. Two copies of a model, one per channel
    (dual mono), so a stereo sound stays stereo through the amp; a cab IR after them (DESIGN.md).

    Four stages in a chain (user, 2026-12-18), each a tab and its own page: stage 1 -> 2 -> 3 -> 4
    (a pedal model into an amp into another ...). Only stage 1 is on in a new instance; right click
    a tab turns its stage on / off (an off stage costs nothing). Each stage:
    its EQ (the stage's input) -> GATE -> WIDTH's tone tilt -> GAIN (up to +100 dB into a soft clipper) -> DRIVE (+- BIAS / 2 per side) -> the
    amps (AmpEngine, L and R; NORM: each model to -18 dB by its loudness) -> BASS / MID / TREBLE
    (Tone) -> CAB (convolution). Then the kit's MIX / OUT / LIMIT / DELTA, once, after all. */
class NamProcessor final : public juce::AudioProcessor,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    static constexpr int kStages = 4;
    /** The sound parameters (the tiles), kPerStage a stage, stage after stage; stage 1's IDs are
        the ones from before the stages. IDs are saved in sessions: never rename, only add. */
    static const std::vector<fjaru::ui::params::Sound>& sounds();
    enum Index { drive, width, bias, blend, split, follow, speed, gate, wet, size, bass, mid, treble, gain, ms, crackle, kPerStage }; // within a stage
    static juce::String prefix (int stage) { return stage == 0 ? juce::String() : "s" + juce::String (stage + 1); }
    static juce::String id (int stage, Index i);
    static juce::String onId (int stage) { return "stage" + juce::String (stage + 1) + "On"; }
    static juce::String eqId (int stage) { return stage == 0 ? juce::String ("inEq") : prefix (stage) + "Eq"; }
    static constexpr int kNumPads = 0; // one page, no PLAY
    static constexpr auto kNormId = "norm";
    static constexpr float kNormTargetDb = -18.0f;

    NamProcessor();
    ~NamProcessor() override;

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
    double getTailLengthSeconds() const override { return 0.5; } // the cabs' tails

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override { core.saveState (dest); }
    void setStateInformation (const void* data, int size) override;

    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &core.hostLink(); }
    fjaru::ui::PluginCore& getCore() noexcept { return core; }
    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }
    Rack& getRack (int stage = 0) noexcept { return stages[size_t (stage)]->rack; }
    fjaru::ui::Eq& getEq (int stage = 0) noexcept { return stages[size_t (stage)]->eq; }
    fjaru::ui::Eq& getInputEq() noexcept { return getEq (0); }
    AmpEngine& getAmps (int stage = 0) noexcept { return stages[size_t (stage)]->amps; }
    bool stageOn (int stage) const { return onParam[size_t (stage)]->load() > 0.5f; }
    /** Right click on a tab: the stage on / off (a whole host gesture). */
    void toggleStage (int stage);

    /** Rolls one stage (its tiles and its left amp); the others stay. The header's ROLL. */
    void rollStage (int stage);

    /** The loudest a stage's GAIN clipper was hit since the last call (0..1, its ceiling), and back
        to 0 (the GAIN slider's corruption, message thread). */
    float takeClipPeak (int stage) noexcept { return stages[size_t (stage)]->clipPeak.exchange (0.0f); }

    /** Tells the engines and the cabs what the racks and SIZE say now (message thread; also on a
        timer and on every rack change). */
    void syncEngine();
    /** A strip's problem ("" = fine): a model that did not load, the wrong sample rate. */
    juce::String problem (int stage, int strip) const;

private:
    struct Stage
    {
        Stage (juce::AudioProcessorValueTreeState& s, int index) : rack (s, index), eq (s, eqId (index)) {}
        Rack rack;
        fjaru::ui::Eq eq;
        AmpEngine amps;
        Tone tone;
        juce::dsp::Convolution cab;
        juce::File cabFile;            // message thread: what the cab has loaded
        std::atomic<bool> cabOn { false };
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> driveGain[2], tiltLow[2], tiltHigh[2], inputGain;
        float tiltState[2] {};
        float gateEnv = 0.0f, gateGain = 1.0f;
        int gateHold = 0;
        float mix = 0.0f; // on / off and WET: 0 = bypassed, 1 = all of the stage
        float msTarget = 0.0f, msNow = 0.0f; // M/S: 0 = L/R, 1 = M/S (gliding)
        bool msActive = false;
        std::vector<float> msRamp; // this chunk's M/S amount per sample (decoded the same way)
        float followEnv = 0.0f;
        std::atomic<float> clipPeak { 0.0f }; // GAIN's clipper, for the editor
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { syncEngine(); }
    void timerCallback() override { syncEngine(); }
    void runStage (Stage&, int index, juce::AudioBuffer<float>&) noexcept;
    void runChunk (Stage&, int index, float* const* ch, int chans, int n) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    fjaru::ui::PluginCore core; // after apvts
    std::array<std::unique_ptr<Stage>, kStages> stages;
    std::array<std::atomic<float>*, kStages> onParam {};
    std::atomic<float>* normParam = nullptr;
    juce::AudioBuffer<float> dry; // a stage's input while it fades on / off
    float tiltCoeff = 0.1f;
    double sr = 48000.0;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NamProcessor)
};
