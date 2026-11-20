// Offline stress test and CPU benchmark for the processor (no DAW needed).
// Runs noise through the plugin at several sample rates and block sizes while
// randomising every parameter, checks the output stays finite and bounded,
// then measures how much of one CPU core a stereo instance uses.

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <chrono>

namespace
{
    struct FakePlayHead : juce::AudioPlayHead
    {
        double ppq = 0.0, bpm = 128.0;
        bool playing = true;

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);
            info.setIsPlaying (playing);
            info.setPpqPosition (ppq);
            return info;
        }
    };

    void randomiseParameters (TransformerGateProcessor& proc, juce::Random& rng)
    {
        for (auto* param : proc.getParameters())
            param->setValueNotifyingHost (rng.nextFloat());
    }

    void setExtremes (TransformerGateProcessor& proc, bool high)
    {
        for (auto* param : proc.getParameters())
            param->setValueNotifyingHost (high ? 1.0f : 0.0f);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    // `StressTest --snapshot out.png` renders the editor to an image instead of testing
    if (argc == 3 && juce::String (argv[1]) == "--snapshot")
    {
        TransformerGateProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        proc.currentStep.store (4);
        editor->resized();
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        return 0;
    }
    juce::Random rng (42);
    int failures = 0;
    float worstPeak = 0.0f;

    const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0 };
    const int blockSizes[] = { 1, 17, 64, 333, 512, 2048 };

    for (double sr : rates)
    {
        for (int block : blockSizes)
        {
            for (int mode = 0; mode < 4; ++mode)   // 0 random, 1 all-min, 2 all-max, 3 random + stopped transport
            {
                TransformerGateProcessor proc;
                FakePlayHead head;
                head.playing = (mode != 3);
                if (mode != 3 || rng.nextBool())
                    proc.setPlayHead (&head);

                proc.setPlayConfigDetails (2, 2, sr, block);
                proc.prepareToPlay (sr, block);
                if (mode == 1) setExtremes (proc, false);
                if (mode == 2) setExtremes (proc, true);

                juce::AudioBuffer<float> buffer (2, block);
                juce::MidiBuffer midi;
                const int totalSamples = (int) sr * 4;   // 4 seconds each

                for (int done = 0; done < totalSamples; done += block)
                {
                    if ((mode == 0 || mode == 3) && rng.nextInt (8) == 0)
                        randomiseParameters (proc, rng);

                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < block; ++i)
                            buffer.setSample (ch, i, rng.nextFloat() * 2.0f - 1.0f);

                    proc.processBlock (buffer, midi);
                    head.ppq += block * head.bpm / (60.0 * sr);

                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const float* d = buffer.getReadPointer (ch);
                        for (int i = 0; i < block; ++i)
                        {
                            if (! std::isfinite (d[i]))
                            {
                                if (failures++ < 5)
                                    std::printf ("FAIL non-finite sample: sr=%g block=%d mode=%d\n", sr, block, mode);
                                done = totalSamples;
                                break;
                            }
                            worstPeak = juce::jmax (worstPeak, std::abs (d[i]));
                        }
                    }
                }
            }
        }
    }

    // Save/restore round trip
    {
        TransformerGateProcessor a, b;
        randomiseParameters (a, rng);
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        for (int i = 0; i < a.getParameters().size(); ++i)
            if (a.getParameters()[i]->getCurrentValueAsText() != b.getParameters()[i]->getCurrentValueAsText())
            {
                std::printf ("FAIL state restore mismatch on %s\n", a.getParameters()[i]->getName (64).toRawUTF8());
                ++failures;
                break;
            }
    }

    // Pattern actions: each randomize scope touches only its own part; "set all" only touches on steps
    {
        TransformerGateProcessor proc;
        auto value = [&] (int s, const char* what) { return proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, what))->load(); };
        auto snapshot = [&] (const char* what)
        {
            std::array<float, TransformerGateProcessor::numSteps> v {};
            for (int s = 0; s < TransformerGateProcessor::numSteps; ++s) v[(size_t) s] = value (s, what);
            return v;
        };

        const std::pair<int, const char*> scopes[] = {
            { TransformerGateProcessor::randomOnOff, "on" },
            { TransformerGateProcessor::randomModes, "mode" },
            { TransformerGateProcessor::randomFreqs, "freq" } };
        for (int round = 0; round < 100; ++round)
        {
            for (const auto& [flag, changed] : scopes)
            {
                const auto on = snapshot ("on"), mode = snapshot ("mode"), freq = snapshot ("freq");
                proc.randomisePattern (rng, flag);
                const bool untouchedOk = (std::string (changed) == "on"   || snapshot ("on") == on)
                                      && (std::string (changed) == "mode" || snapshot ("mode") == mode)
                                      && (std::string (changed) == "freq" || snapshot ("freq") == freq);
                if (! untouchedOk) { std::printf ("FAIL randomize %s changed other fields\n", changed); ++failures; round = 100; break; }
            }

            proc.randomisePattern (rng);
            bool ok = value (0, "on") > 0.5f;
            for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
                ok = ok && value (s, "freq") >= 79.0f && value (s, "freq") <= 8100.0f && value (s, "mode") >= 0.0f && value (s, "mode") <= 3.0f;
            if (! ok) { std::printf ("FAIL randomize produced out-of-range values (round %d)\n", round); ++failures; break; }

            const auto on = snapshot ("on"), mode = snapshot ("mode");
            const int target = rng.nextInt (4);
            proc.setModeForActiveSteps (target);
            for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
            {
                const float expected = on[(size_t) s] > 0.5f ? (float) target : mode[(size_t) s];
                if (! juce::exactlyEqual (value (s, "mode"), expected)) { std::printf ("FAIL set-all-on-steps wrong on step %d\n", s + 1); ++failures; round = 100; break; }
            }
        }

        int automatable = 0;
        for (auto* param : proc.getParameters())
            automatable += param->isAutomatable() ? 1 : 0;
        std::printf ("Automatable parameters: %d of %d\n", automatable, proc.getParameters().size());
    }

    // Freq Shift: octaves multiply the step frequency and the result stays in the filter's range
    {
        const float maxF = 48000.0f * 0.45f;
        const std::tuple<float, float, float> cases[] = {
            { 1000.0f, 0.0f, 1000.0f }, { 1000.0f, 1.0f, 2000.0f }, { 1000.0f, -2.0f, 250.0f },
            { 30.0f, -3.0f, 20.0f }, { 8000.0f, 3.0f, maxF } };
        for (const auto& [freq, shift, want] : cases)
        {
            const float got = TransformerGateProcessor::shiftedFreq (freq, shift, maxF);
            if (std::abs (got - want) > 0.01f)
            {
                std::printf ("FAIL shift %.0f Hz by %+.1f oct -> %.2f (want %.2f)\n", (double) freq, (double) shift, (double) got, (double) want);
                ++failures;
            }
        }
    }

    // Swing timing: straight matches plain steps; 75% swing moves the second step of each pair to 1.5
    {
        auto check = [&] (double pos, float swing, juce::int64 wantStep, float wantPhase)
        {
            juce::int64 step; float phase;
            TransformerGateProcessor::swungStep (pos, swing, step, phase);
            if (step != wantStep || std::abs (phase - wantPhase) > 1.0e-4f)
            {
                std::printf ("FAIL swing pos=%.3f swing=%.2f -> step %lld phase %.4f (want %lld %.4f)\n",
                             pos, (double) swing, (long long) step, (double) phase, (long long) wantStep, (double) wantPhase);
                ++failures;
            }
        };
        check (0.25, 0.5f, 0, 0.25f);  check (1.25, 0.5f, 1, 0.25f);  check (2.0, 0.5f, 2, 0.0f);
        check (1.0, 0.75f, 0, 1.0f / 1.5f);  check (1.5, 0.75f, 1, 0.0f);  check (1.75, 0.75f, 1, 0.5f);
        check (2.0, 0.75f, 2, 0.0f);  check (5.5, 0.75f, 5, 0.0f);  check (-0.25, 0.75f, -1, 0.5f);

        // Steps never go backwards as time moves forward, at any swing amount
        for (float swing : { 0.5f, 0.6f, 0.667f, 0.75f })
        {
            juce::int64 last = -1;
            for (int n = 0; n < 100000; ++n)
            {
                juce::int64 step; float phase;
                TransformerGateProcessor::swungStep (n * 0.00037, swing, step, phase);
                if (step < last || phase < 0.0f || phase >= 1.0f) { std::printf ("FAIL swing not monotonic at swing %.3f\n", (double) swing); ++failures; break; }
                last = step;
            }
        }
    }

    // CPU benchmark: 60 s of stereo audio at 48 kHz, 128-sample blocks (a typical low-latency setting)
    {
        const double sr = 48000.0;
        const int block = 128;
        TransformerGateProcessor proc;
        FakePlayHead head;
        proc.setPlayHead (&head);
        proc.setPlayConfigDetails (2, 2, sr, block);
        proc.prepareToPlay (sr, block);
        randomiseParameters (proc, rng);

        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;
        const int blocks = (int) (sr * 60.0) / block;

        const auto start = std::chrono::steady_clock::now();
        for (int n = 0; n < blocks; ++n)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    buffer.setSample (ch, i, rng.nextFloat() * 2.0f - 1.0f);
            proc.processBlock (buffer, midi);
            head.ppq += block * head.bpm / (60.0 * sr);
        }
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();

        std::printf ("CPU: 60 s of stereo audio processed in %.3f s (%.2f%% of one core, incl. test noise generation)\n",
                     seconds, seconds / 60.0 * 100.0);
    }

    std::printf ("Peak output level seen: %.2f (%.1f dBFS)\n", worstPeak, juce::Decibels::gainToDecibels (worstPeak));
    std::printf (failures == 0 ? "ALL TESTS PASSED\n" : "%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
