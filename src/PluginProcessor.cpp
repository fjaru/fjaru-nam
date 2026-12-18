#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace fjaru::ui::params;

juce::String NamProcessor::id (int stage, Index i) { return prefix (stage) + sounds()[size_t (i)].id; }

namespace
{
// One stage's tiles (stage 1's IDs; the others get the prefix "s2" ... in sounds()).
std::vector<Sound> stageSounds()
{
    // The order is the tiles' (two rows beside the rack): DRIVE WIDTH BLEND FOLLOW GATE WET SIZE,
    // then BASS MID TREBLE L/R-M/S. A super knob's X (bias, split, speed) has no tile of its own.
    return {
        db ("drive", "Drive", -20.0f, 20.0f, 0.0f, "DRIVE: how hard the signal hits the amps (both sides).").rollsIn (-6.0f, 14.0f),
        db ("width", "Width", -12.0f, 12.0f, 0.0f,
            "WIDTH: up / down tilts the tone into the amps the opposite way on each side. Up: the left\n"
            "(M/S: the middle) brighter, the right (the sides) darker; down: the other way round.\n"
            "Across (X): BIAS, the drive. Left of centre: the left (middle) pushed harder, the right\n"
            "(sides) softer; right of centre: the other way round. Centre: the same on both.")
            .rollsIn (-6.0f, 6.0f)
            .leansTo (0.0f, 0.4f),
        db ("bias", "Bias", -12.0f, 12.0f, 0.0f, "BIAS (WIDTH's X): the drive tilted left / right; the left amp gets -BIAS / 2, the right +BIAS / 2.")
            .rollsIn (-6.0f, 6.0f)
            .leansTo (0.0f, 0.4f),
        percent ("blend", "Blend", 0.0f,
                 "BLEND: up / down mixes model A (bottom) and model B (top).\n"
                 "Across (X): SPLIT. Centre: both sides the same mix. Right: A on the left, B on the right\n"
                 "(M/S: A on the middle, B on the sides); left: the other way round. All the way: each side\n"
                 "one model. No model B: nothing to blend. A model no side hears is not run.")
            .keepsDefault (0.5f),
        linear ("split", "Split", -1.0f, 1.0f, 0.0f, "", "SPLIT (BLEND's X): right of centre A goes left and B right; left of centre the other way.")
            .keepsDefault (0.5f),
        db ("follow", "Follow", -12.0f, 12.0f, 0.0f,
            "FOLLOW: the drive follows the playing. Up: loud hits drive the amps harder (up to this\n"
            "much at full level); down: loud hits drive them softer (squashier, compressed). Centre: off.\n"
            "Across (X): SPEED, from snappy (left) to slow and swelling (right).")
            .rollsIn (-6.0f, 9.0f)
            .keepsDefault (0.5f),
        percent ("speed", "Speed", 30.0f, "SPEED (FOLLOW's X): how fast the drive follows, snappy (left) to slow (right)."),
        db ("gate", "Gate", -90.0f, -20.0f, -90.0f,
            "GATE: a noise gate before the amps, closing under this level (one envelope for both sides). All the way down: off.")
            .keepsDefault (0.8f),
        percent ("wet", "Wet", 100.0f, "WET: this stage against its own input (before its EQ). 100 %: the stage alone; lower: parallel.")
            .keepsDefault (0.7f),
        choice ("size", "Size", { "LITE", "FULL" }, 1,
                "SIZE: an A2 model's quality. FULL: the best sound. LITE: about a fifth of the CPU. (An older A1 model has one size.)")
            .keepsDefault (1.0f)
            .notOnPads(),
        db ("bass", "Bass", -12.0f, 12.0f, 0.0f, "BASS: the lows after the amps (a shelf at 150 Hz).").rollsIn (-6.0f, 6.0f),
        db ("mid", "Mid", -12.0f, 12.0f, 0.0f, "MID: the mids after the amps (a bell at 650 Hz).").rollsIn (-6.0f, 6.0f),
        db ("treble", "Treble", -12.0f, 12.0f, 0.0f, "TREBLE: the highs after the amps (a shelf at 2 kHz).").rollsIn (-6.0f, 6.0f),
        db ("gain", "Gain", 0.0f, 100.0f, 0.0f,
            "GAIN: up to 100 dB of input gain into the amps, through a soft clipper that keeps the amps\n"
            "inside what they were captured with (past that a model only gets louder, not dirtier). So\n"
            "the more GAIN, the more fuzz and sustain, never a blast. 0 dB: nothing (the clipper fades in\n"
            "over the first 6 dB). The gate comes before it.")
            .rollsIn (0.0f, 40.0f)
            .keepsDefault (0.6f),
        choice ("ms", "Stereo", { "L/R", "M/S" }, 0,
                "L/R: the two sides are left and right. M/S: the stage works on the middle and the sides\n"
                "instead (back to left / right before the cab): WIDTH, BIAS and SPLIT then tilt middle vs sides.")
            .keepsDefault (0.85f)
            .notOnPads(),
        linear ("crackle", "Crackle", 0.0f, 300.0f, 0.0f, "%",
                "CRACKLE: what a wild module (a plasma tube, an arc) does randomly, which its model averages\n"
                "away: the arc's fizz, lit more often the harder it is played. 100 %: as measured, 0 (the default): none,\n"
                "up to 300 %. Only for models that carry a crackle profile (nam-capture's crackle tool;\n"
                "their strip says CRACKLE); others have none.")
            .rollsIn (50.0f, 200.0f)
            .keepsDefault (0.5f),
    };
}
} // namespace

const std::vector<Sound>& NamProcessor::sounds()
{
    static const std::vector<Sound> s = [] {
        std::vector<Sound> all;
        for (int stage = 0; stage < kStages; ++stage)
            for (auto snd : stageSounds())
            {
                const auto n = juce::String (stage + 1);
                snd.id = prefix (stage) + snd.id;
                all.push_back (snd.inGroup ("STAGE " + n).namedInHost (n + " " + snd.name));
            }
        return all;
    }();
    return s;
}

namespace
{
/** GAIN's clipper: straight up to 0.5, then a tanh knee to a ceiling of 1. */
inline float softClip (float x) noexcept
{
    const float a = std::abs (x);
    return a <= 0.5f ? x : std::copysign (0.5f + 0.5f * std::tanh ((a - 0.5f) * 2.0f), x);
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addSound (layout, NamProcessor::sounds());
    addOutput (layout);
    for (int stage = 0; stage < NamProcessor::kStages; ++stage)
    {
        fjaru::ui::Eq::addParameters (layout, NamProcessor::eqId (stage));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { NamProcessor::onId (stage), 1 },
                                                                 "Stage " + juce::String (stage + 1), stage == 0));
    }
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
    for (int i = 0; i < kStages; ++i)
    {
        stages[size_t (i)] = std::make_unique<Stage> (apvts, i);
        core.macros().addRollable (stages[size_t (i)]->rack); // the dice picks the left amp from its folder
        stages[size_t (i)]->rack.addChangeListener (this);
        onParam[size_t (i)] = apvts.getRawParameterValue (onId (i));
    }
    normParam = apvts.getRawParameterValue (kNormId);
    apvts.state.getOrCreateChildWithName ("RACK", nullptr).setProperty ("ab", 1, nullptr); // A / B (see setStateInformation)
    startTimerHz (10); // SIZE (and anything missed) reaches the engine
}

NamProcessor::~NamProcessor()
{
    stopTimer();
    for (auto& s : stages)
        s->rack.removeChangeListener (this);
}

void NamProcessor::setStateInformation (const void* data, int size)
{
    core.loadState (data, size);
    // Before the A / B blend (2026-12-18) R was the right amp: a stage with its own R model now
    // has it as B with SPLIT all the way right (A left, B right), so it sounds as it did.
    auto rack = apvts.state.getOrCreateChildWithName ("RACK", nullptr);
    if (! rack.hasProperty ("ab"))
        for (int i = 0; i < kStages; ++i)
            if (stages[size_t (i)]->rack.file (Rack::modelB) != juce::File())
                apvts.getParameter (id (i, split))->setValueNotifyingHost (1.0f);
    rack.setProperty ("ab", 1, nullptr);
    for (auto& s : stages)
    {
        s->rack.stateLoaded();
        s->eq.stateLoaded();
    }
    syncEngine();
}

void NamProcessor::toggleStage (int stage)
{
    auto* p = apvts.getParameter (onId (stage));
    p->beginChangeGesture();
    p->setValueNotifyingHost (stageOn (stage) ? 0.0f : 1.0f);
    p->endChangeGesture();
}

void NamProcessor::rollStage (int stage)
{
    const auto rollId = stages[size_t (stage)]->rack.rollId();
    core.macros().rollPart ([stage] (int i) { return i / kPerStage == stage; },
                            [rollId] (const juce::String& r) { return r == rollId; });
}

void NamProcessor::syncEngine()
{
    for (int i = 0; i < kStages; ++i)
    {
        auto& s = *stages[size_t (i)];
        const int sizeIndex = sounds()[size].unit.index (apvts.getParameter (id (i, size))->getValue());
        s.amps.request ({ s.rack.resolved (Rack::ampL), s.rack.resolved (Rack::ampR), sizeIndex == 0 ? 0.0f : 1.0f });
        const auto ir = s.rack.resolved (Rack::cab);
        if (ir != s.cabFile)
        {
            s.cabFile = ir;
            if (ir.existsAsFile())
                s.cab.loadImpulseResponse (ir, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no, 0,
                                           juce::dsp::Convolution::Normalise::yes);
            s.cabOn = ir.existsAsFile();
        }
    }
}

juce::String NamProcessor::problem (int stage, int strip) const
{
    const auto& s = *stages[size_t (stage)];
    if (s.rack.origin (Rack::Slot (strip)) == Rack::Origin::missing)
        return "FILE MISSING";
    return strip == Rack::cab ? juce::String() : s.amps.problem (strip);
}

void NamProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = std::max (1, samplesPerBlock);
    core.prepare (sampleRate, samplesPerBlock);
    dry.setSize (2, maxBlock, false, false, true);
    tiltCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 700.0f / float (sampleRate));
    for (int i = 0; i < kStages; ++i)
    {
        auto& s = *stages[size_t (i)];
        s.eq.prepare (sampleRate);
        s.amps.prepare (sampleRate, maxBlock);
        s.tone.prepare (sampleRate);
        s.cab.prepare ({ sampleRate, juce::uint32 (maxBlock), 2 });
        s.cab.reset();
        for (auto* v : { &s.driveGain[0], &s.driveGain[1], &s.tiltLow[0], &s.tiltLow[1], &s.tiltHigh[0], &s.tiltHigh[1], &s.inputGain })
            v->reset (sampleRate, 0.03);
        s.tiltState[0] = s.tiltState[1] = 0.0f;
        s.gateEnv = 0.0f;
        s.gateGain = 1.0f;
        s.gateHold = 0;
        s.mix = stageOn (i) ? sounds()[size_t (i * kPerStage + wet)].unit.toUnits (apvts.getParameter (id (i, wet))->getValue()) / 100.0f : 0.0f;
        s.msRamp.assign (size_t (maxBlock), 0.0f);
        s.msNow = 0.0f;
        s.followEnv = 0.0f;
    }
}

bool NamProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && layouts.getMainInputChannelSet() == out;
}

void NamProcessor::runChunk (Stage& st, int index, float* const* ch, int chans, int n) noexcept
{
    const auto& snd = sounds();
    const int base = index * kPerStage;
    auto units = [&] (int i) { return snd[size_t (base + i)].unit.toUnits (core.modValue (base + i)); };
    const bool two = chans > 1;

    // M/S: the two sides become middle and sides (glides 10 ms when switched; back before the cab).
    st.msTarget = two && snd[size_t (base + ms)].unit.index (core.modValue (base + ms)) == 1 ? 1.0f : 0.0f;
    const float msStep = float (1.0 / (0.010 * sr));
    if (two && (st.msNow > 0.0f || st.msTarget > 0.0f))
    {
        float a = st.msNow;
        for (int i = 0; i < n; ++i)
        {
            a = st.msTarget > a ? std::min (st.msTarget, a + msStep) : std::max (st.msTarget, a - msStep);
            st.msRamp[size_t (i)] = a;
            const float l = ch[0][i], r = ch[1][i];
            ch[0][i] = l + a * (0.5f * (l + r) - l);
            ch[1][i] = r + a * (0.5f * (l - r) - r);
        }
        st.msNow = a;
        st.msActive = true;
    }
    else
        st.msActive = false;

    // GATE (one envelope for both sides), FOLLOW (the drive follows the level), WIDTH's tone tilt
    // and DRIVE +- BIAS / 2 per side, all into the amps.
    const float gateDb = units (gate);
    const bool gateOff = gateDb <= -89.9f;
    const float thresh = juce::Decibels::decibelsToGain (gateDb);
    const float fall = std::exp (-1.0f / float (0.010 * sr)), open = 1.0f - std::exp (-1.0f / float (0.001 * sr)),
                close = 1.0f - std::exp (-1.0f / float (0.050 * sr));
    const int holdSamples = int (0.020 * sr);
    const float d = units (drive), b = two ? units (bias) : 0.0f, t = two ? units (width) : 0.0f;
    st.driveGain[0].setTargetValue (juce::Decibels::decibelsToGain (d - 0.5f * b));
    st.driveGain[1].setTargetValue (juce::Decibels::decibelsToGain (d + 0.5f * b));
    for (int c = 0; c < 2; ++c)
    {
        const float side = c == 0 ? t : -t; // dB, highs over lows
        st.tiltLow[c].setTargetValue (juce::Decibels::decibelsToGain (-0.5f * side));
        st.tiltHigh[c].setTargetValue (juce::Decibels::decibelsToGain (0.5f * side));
    }
    // GAIN: up to +100 dB, then a soft clipper (ceiling 1, knee from 0.5) that fades in over the
    // first 6 dB, so the amps always get a signal inside their captured range.
    const float gainDb = units (gain);
    st.inputGain.setTargetValue (juce::Decibels::decibelsToGain (gainDb));
    const float clipMix = juce::jlimit (0.0f, 1.0f, gainDb / 6.0f);
    float clipHit = 0.0f;
    const float followDb = units (follow), slow = units (speed) / 100.0f; // 0 snappy .. 1 slow
    const bool following = std::abs (followDb) > 0.01f;
    const float attack = 1.0f - std::exp (-1.0f / float (sr * 0.001 * std::pow (30.0, slow))),     // 1 .. 30 ms
                release = 1.0f - std::exp (-1.0f / float (sr * 0.040 * std::pow (20.0, slow)));    // 40 .. 800 ms
    for (int i = 0; i < n; ++i)
    {
        float peak = std::abs (ch[0][i]);
        if (two)
            peak = std::max (peak, std::abs (ch[1][i]));
        st.gateEnv = peak > st.gateEnv ? peak : st.gateEnv * fall;
        float target = 1.0f;
        if (! gateOff)
        {
            if (st.gateEnv > thresh)
                st.gateHold = holdSamples;
            else if (st.gateHold > 0)
                --st.gateHold;
            target = st.gateHold > 0 ? 1.0f : 0.0f;
        }
        st.gateGain += (target - st.gateGain) * (target > st.gateGain ? open : close);
        // FOLLOW: the level 0..1 (-48 dBFS .. 0 dBFS), smoothed, scales the drive change.
        st.followEnv += (peak - st.followEnv) * (peak > st.followEnv ? attack : release);
        const float g = st.inputGain.getNextValue();
        float follow = 1.0f;
        if (following)
        {
            const float lvl = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (st.followEnv, -48.0f) / 48.0f);
            follow = std::exp (0.11512925f * followDb * lvl); // dB to gain
        }
        for (int c = 0; c < chans; ++c)
        {
            // The tilt: a one-pole split at 700 Hz, lows and highs each their own gain (flat at 0).
            float x = ch[c][i];
            auto& lp = st.tiltState[c];
            lp += tiltCoeff * (x - lp);
            x = lp * st.tiltLow[c].getNextValue() + (x - lp) * st.tiltHigh[c].getNextValue();
            x *= st.gateGain * g;
            if (clipMix > 0.0f)
            {
                x += clipMix * (softClip (x) - x);
                clipHit = std::max (clipHit, std::abs (x));
            }
            ch[c][i] = x * st.driveGain[c].getNextValue() * follow;
        }
    }

    if (clipHit > st.clipPeak.load (std::memory_order_relaxed))
        st.clipPeak.store (clipHit, std::memory_order_relaxed);

    // BLEND: B's weight per side; SPLIT (right of centre) sends A left and B right.
    const float bl = units (blend) / 100.0f, sp = two ? units (split) : 0.0f;
    const float wl = sp >= 0.0f ? bl + (0.0f - bl) * sp : bl + (1.0f - bl) * -sp;
    const float wr = sp >= 0.0f ? bl + (1.0f - bl) * sp : bl + (0.0f - bl) * -sp;
    st.amps.setBlend (wl, wr);
    st.amps.setCrackle (units (crackle) / 100.0f);
    st.amps.process (ch, chans, n, normParam->load() > 0.5f, kNormTargetDb);

    st.tone.set (units (bass), units (mid), units (treble));
    st.tone.process (ch, chans, n);

    if (st.msActive) // back to left / right (the same ramp as on the way in)
        for (int i = 0; i < n; ++i)
        {
            const float a = st.msRamp[size_t (i)], m = ch[0][i], s = ch[1][i];
            ch[0][i] = m + a * ((m + s) - m);
            ch[1][i] = s + a * ((m - s) - s);
        }
}

void NamProcessor::runStage (Stage& st, int index, juce::AudioBuffer<float>& buffer) noexcept
{
    // On / off: the stage fades in and out against its own input (10 ms, no click); off and
    // faded out, it is skipped (no CPU).
    // WET: the stage against its input, the same mix (it glides at the same speed).
    const bool on = stageOn (index);
    const int wetIndex = index * kPerStage + wet;
    const float target = on ? sounds()[size_t (wetIndex)].unit.toUnits (core.modValue (wetIndex)) / 100.0f : 0.0f;
    if (target <= 0.0f && st.mix <= 0.0f)
        return;
    const int chans = std::min (2, buffer.getNumChannels()), n = buffer.getNumSamples();
    bool fading = st.mix < 1.0f || target < 1.0f;
    if (fading && n > dry.getNumSamples())
    {
        st.mix = target; // a block bigger than promised: no room for the dry copy, no glide
        fading = st.mix < 1.0f;
        if (st.mix <= 0.0f || fading)
            return; // (a stage only partly wet with no room for the dry: skipped this block)
    }
    if (fading)
        for (int c = 0; c < chans; ++c)
            dry.copyFrom (c, 0, buffer, c, 0, n);

    st.eq.process (buffer); // the stage's input EQ
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = std::min (maxBlock, n - start);
        float* ch[2] { buffer.getWritePointer (0, start), buffer.getWritePointer (chans > 1 ? 1 : 0, start) };
        runChunk (st, index, ch, chans, len);
    }
    if (st.cabOn.load())
    {
        juce::dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubsetChannelBlock (0, size_t (chans));
        st.cab.process (juce::dsp::ProcessContextReplacing<float> (sub));
    }

    if (fading)
    {
        const float step = float (1.0 / (0.010 * sr));
        for (int i = 0; i < n; ++i)
        {
            st.mix = target > st.mix ? std::min (target, st.mix + step) : std::max (target, st.mix - step);
            for (int c = 0; c < chans; ++c)
            {
                const float d = dry.getSample (c, i);
                buffer.setSample (c, i, d + (buffer.getSample (c, i) - d) * st.mix);
            }
        }
    }
}

void NamProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    core.begin (buffer, midi);
    for (int i = 0; i < kStages; ++i) // the chain: stage 1 -> 2 -> 3 -> 4
        runStage (*stages[size_t (i)], i, buffer);
    core.end (buffer); // MIX, DELTA, OUT, LIMIT
}

juce::AudioProcessorEditor* NamProcessor::createEditor() { return new NamEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NamProcessor(); }
