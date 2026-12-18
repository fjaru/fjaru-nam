#include "AmpEngine.h"

#include <cmath>
#include <filesystem>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

namespace
{
constexpr double kFadeSeconds = 0.003;
}

struct AmpEngine::State
{
    std::array<std::unique_ptr<nam::DSP>, AmpEngine::kSlots> amps;
    std::array<float, AmpEngine::kSlots> loud { NAN, NAN, NAN, NAN };
};

// ---- the loader thread ----------------------------------------------------------------------------
class AmpEngine::Loader final : public juce::Thread
{
public:
    explicit Loader (AmpEngine& e) : juce::Thread ("fjaru-nam loader"), engine (e) { startThread(); }
    ~Loader() override
    {
        signalThreadShouldExit();
        notify();
        stopThread (10000);
    }

    void ask (const AmpEngine::Request& r, double rate, int block, bool force)
    {
        {
            std::lock_guard<std::mutex> lock (mutex);
            const bool same = ! force && r.a == wanted.a && r.b == wanted.b && r.size == wanted.size && rate == wantedRate
                           && block == wantedBlock && hasWanted;
            if (same)
                return;
            wanted = r;
            wantedRate = rate;
            wantedBlock = block;
            hasWanted = true;
            ++generation;
        }
        notify();
    }

    bool working() const
    {
        std::lock_guard<std::mutex> lock (mutex);
        return built != generation;
    }

    juce::String problem (int model) const
    {
        std::lock_guard<std::mutex> lock (mutex);
        return problems[size_t (model)];
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            engine.freeTrash();
            AmpEngine::Request r;
            double rate = 0.0;
            int block = 0, gen = 0;
            {
                std::lock_guard<std::mutex> lock (mutex);
                if (built != generation)
                {
                    r = wanted;
                    rate = wantedRate;
                    block = wantedBlock;
                    gen = generation;
                }
            }
            if (gen == 0)
            {
                wait (50);
                continue;
            }
            auto state = std::make_unique<AmpEngine::State>();
            std::array<juce::String, 2> errs;
            const juce::File files[] { r.a, r.b };
            for (int model = 0; model < 2; ++model)
            {
                if (files[model] == juce::File())
                    continue;
                try
                {
                    for (int side = 0; side < 2; ++side) // two copies: one per side
                    {
                        auto dsp = nam::get_dsp (std::filesystem::path (files[model].getFullPathName().toStdString()));
                        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (dsp.get()))
                            slim->SetSlimmableSize (r.size);
                        dsp->Reset (rate, block);
                        const auto slot = size_t (model * 2 + side);
                        if (dsp->HasLoudness())
                            state->loud[slot] = float (dsp->GetLoudness());
                        if (std::abs (dsp->GetExpectedSampleRate() - rate) > 1.0 && dsp->GetExpectedSampleRate() > 0.0)
                            errs[size_t (model)] = "RUNS AT " + juce::String (juce::roundToInt (dsp->GetExpectedSampleRate() / 1000.0)) + " KHZ ONLY";
                        state->amps[slot] = std::move (dsp);
                    }
                }
                catch (const std::exception& e)
                {
                    state->amps[size_t (model * 2)].reset();
                    state->amps[size_t (model * 2 + 1)].reset();
                    errs[size_t (model)] = "LOAD FAILED"; // the strip is narrow: the reason goes to the debug log
                    DBG ("fjaru-nam: " << files[model].getFullPathName() << ": " << e.what());
                }
            }
            {
                std::lock_guard<std::mutex> lock (mutex);
                if (gen != generation)
                    continue; // something newer was asked for meanwhile: build that instead
                problems = errs;
                built = gen;
            }
            if (auto* old = engine.incoming.exchange (state.release()))
                delete old; // never picked up by the audio thread
        }
    }

private:
    AmpEngine& engine;
    mutable std::mutex mutex;
    AmpEngine::Request wanted;
    double wantedRate = 48000.0;
    int wantedBlock = 512;
    bool hasWanted = false;
    int generation = 0, built = 0;
    std::array<juce::String, 2> problems;
};

// ---- the engine --------------------------------------------------------------------------------------
AmpEngine::AmpEngine() : loader (std::make_unique<Loader> (*this)) {}

AmpEngine::~AmpEngine()
{
    loader.reset();
    delete incoming.exchange (nullptr);
    delete current;
    freeTrash();
}

void AmpEngine::freeTrash()
{
    for (auto& t : trash)
        delete t.exchange (nullptr);
}

void AmpEngine::request (const Request& r)
{
    std::lock_guard<std::mutex> lock (requestMutex);
    last = r;
    hasRequest = true;
    loader->ask (r, rate, block, false);
}

bool AmpEngine::busy() const { return loader->working() || incoming.load() != nullptr; }

juce::String AmpEngine::problem (int model) const { return loader->problem (model); }

void AmpEngine::prepare (double sampleRate, int maxBlock)
{
    rate = sampleRate;
    block = std::max (1, maxBlock);
    for (auto& s : scratch)
        s.assign (size_t (block), 0.0f);
    fade = 1.0f;
    fadingOut = false;
    // The amps playing now: reset to the new rate and block here (the audio is stopped).
    if (current != nullptr)
        for (auto& a : current->amps)
            if (a != nullptr)
                a->Reset (rate, block);
    delete incoming.exchange (nullptr); // built for the old settings
    std::lock_guard<std::mutex> lock (requestMutex);
    if (hasRequest)
        loader->ask (last, rate, block, true);
}

void AmpEngine::retire (State* s) noexcept
{
    if (s == nullptr)
        return;
    for (auto& t : trash)
    {
        State* empty = nullptr;
        if (t.compare_exchange_strong (empty, s))
            return;
    }
    // The bin is full (the loader is far behind): keep it out of the way rather than free here.
    jassertfalse;
}

float AmpEngine::loudness (int slot) const noexcept { return current != nullptr ? current->loud[size_t (slot)] : NAN; }
bool AmpEngine::hasAmp (int slot) const noexcept { return current != nullptr && current->amps[size_t (slot)] != nullptr; }

void AmpEngine::process (float* const* channels, int numChannels, int n, bool norm, float normTargetDb) noexcept
{
    const float step = float (1.0 / (kFadeSeconds * rate));
    const float normGlide = 1.0f - std::exp (-1.0f / float (0.03 * rate));
    const float blendGlide = 1.0f - std::exp (-1.0f / float (0.02 * rate));
    auto normTarget = [&] (int slot) {
        const float loud = current != nullptr ? current->loud[size_t (slot)] : NAN;
        return norm && ! std::isnan (loud) ? std::pow (10.0f, (normTargetDb - loud) / 20.0f) : 1.0f;
    };
    auto hasB = [&] (int side) { return current != nullptr && current->amps[size_t (2 + side)] != nullptr; };
    auto snap = [&] { // silent here: the new models' NORM gains and blend at once
        for (int k = 0; k < kSlots; ++k)
            normNow[size_t (k)] = normTarget (k);
        for (int c = 0; c < 2; ++c)
            blendNow[size_t (c)] = hasB (c) ? blendTarget[size_t (c)] : 0.0f;
    };

    if (! fadingOut && incoming.load (std::memory_order_acquire) != nullptr)
    {
        if (current == nullptr) // nothing playing yet: in at once, fading in
        {
            current = incoming.exchange (nullptr, std::memory_order_acq_rel);
            fade = 0.0f;
            snap();
        }
        else
            fadingOut = true; // the old amps fade out first, then the swap
    }

    const int sides = std::min (2, numChannels);
    std::array<float, kSlots> normTo {};
    for (int k = 0; k < kSlots; ++k)
        normTo[size_t (k)] = normTarget (k);

    for (int c = 0; c < sides; ++c)
    {
        auto* io = channels[c];
        const auto sc = size_t (c);
        const float to = hasB (c) ? blendTarget[sc] : 0.0f;
        // Which paths run this block: A unless the side is B only (and staying so); B when heard.
        const bool runA = ! (blendNow[sc] >= 1.0f && to >= 1.0f);
        const bool runB = hasB (c) && (blendNow[sc] > 0.0f || to > 0.0f);
        float* outA = scratch[sc].data();
        float* outB = scratch[2 + sc].data();
        if (runA)
        {
            if (auto* amp = current != nullptr ? current->amps[sc].get() : nullptr)
            {
                float* in[] { io };
                float* out[] { outA };
                amp->process (in, out, n);
            }
            else
                std::copy (io, io + n, outA); // no model A: dry
        }
        if (runB)
        {
            float* in[] { io };
            float* out[] { outB };
            current->amps[2 + sc]->process (in, out, n);
        }
        auto& gA = normNow[sc];
        auto& gB = normNow[2 + sc];
        auto& w = blendNow[sc];
        float f = fade;
        bool out = fadingOut;
        for (int i = 0; i < n; ++i)
        {
            if (out)
            {
                f = std::max (0.0f, f - step);
            }
            else if (f < 1.0f)
                f = std::min (1.0f, f + step);
            w += (to - w) * blendGlide;
            if (std::abs (to - w) < 1.0e-4f)
                w = to;
            gA += (normTo[sc] - gA) * normGlide;
            gB += (normTo[2 + sc] - gB) * normGlide;
            const float a = runA ? outA[i] * gA : 0.0f, b = runB ? outB[i] * gB : 0.0f;
            io[i] = (a + (b - a) * w) * f;
        }
        if (c == sides - 1)
            fade = f;
    }

    if (fadingOut && fade <= 0.0f)
    {
        // Silent now: swap; the new amps fade in from the next block.
        if (auto* s = incoming.exchange (nullptr, std::memory_order_acq_rel))
            retire (std::exchange (current, s));
        fadingOut = false;
        snap();
    }
}
