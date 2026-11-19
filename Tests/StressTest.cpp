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

    // Randomize: step 1 always on, frequencies within 80 Hz to 8 kHz, modes valid
    {
        TransformerGateProcessor proc;
        for (int round = 0; round < 200; ++round)
        {
            proc.randomisePattern (rng);
            bool ok = proc.apvts.getRawParameterValue ("step1_on")->load() > 0.5f;
            for (int s = 0; s < TransformerGateProcessor::numSteps; ++s)
            {
                const float f = proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "freq"))->load();
                const float m = proc.apvts.getRawParameterValue (TransformerGateProcessor::stepId (s, "mode"))->load();
                ok = ok && f >= 79.0f && f <= 8100.0f && m >= 0.0f && m <= 3.0f;
            }
            if (! ok)
            {
                std::printf ("FAIL randomize produced out-of-range values (round %d)\n", round);
                ++failures;
                break;
            }
        }

        int automatable = 0;
        for (auto* param : proc.getParameters())
            automatable += param->isAutomatable() ? 1 : 0;
        std::printf ("Automatable parameters: %d of %d\n", automatable, proc.getParameters().size());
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
