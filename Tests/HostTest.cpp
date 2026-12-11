// SNARE DEBLEEDER host test: loads the built VST3 like a DAW and checks
//  1. scan / instantiate / reported latency
//  2. processing over a synthetic snare+cymbal signal at several knob positions (finite, no gain on hits, bleed reduced)
//  3. latency-compensated bypass (bypassed output == input delayed by the latency)
//  4. state save / restore
//  5. editor screenshot into Renders/
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioBuffer<float> makeSignal (double fs, int numCh)
{
    const int len = (int) (fs * 4.0);
    juce::AudioBuffer<float> buf (numCh, len);
    buf.clear();
    juce::Random rnd (7);
    float hpState = 0.0f, prev = 0.0f;
    for (int i = 0; i < len; ++i)
    {
        // cymbal wash: high-passed noise at about -40 dBFS RMS
        const float n = rnd.nextFloat() * 2.0f - 1.0f;
        hpState = 0.7f * (hpState + n - prev);
        prev = n;
        float v = 0.012f * hpState;
        // snare hit every 500 ms
        const int k = i % (int) (0.5 * fs);
        const double t = k / fs;
        v += (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 190.0 * t) * std::exp (-t / 0.045)
                      + 0.4 * (rnd.nextFloat() * 2.0f - 1.0f) * std::exp (-t / 0.07));
        for (int c = 0; c < numCh; ++c) buf.setSample (c, i, v);
    }
    return buf;
}

static float rmsDb (const juce::AudioBuffer<float>& b, int start, int num)
{
    return juce::Decibels::gainToDecibels (b.getRMSLevel (0, start, num), -150.0f);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File root = juce::File::getCurrentWorkingDirectory();
    const juce::File renders = root.getChildFile ("Renders");
    renders.createDirectory();
    const juce::String vst3Path = argc > 1 ? juce::String (argv[1])
                                           : root.getChildFile ("build/SnareDebleeder_artefacts/Release/VST3/Snare Debleeder.vst3").getFullPathName();
    const double fs = 48000.0;
    const int block = 512;
    int failures = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  %-58s %s\n", what, ok ? "OK" : "FAIL"); failures += ok ? 0 : 1; };

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, vst3Path);
    if (types.isEmpty()) { std::printf ("FAIL: could not scan %s\n", vst3Path.toRawUTF8()); return 1; }
    std::printf ("Scanned: %s by %s, category '%s'\n", types[0]->name.toRawUTF8(), types[0]->manufacturerName.toRawUTF8(), types[0]->category.toRawUTF8());

    for (int numCh : { 1, 2 })
    {
        juce::String err;
        auto plugin = format.createInstanceFromDescription (*types[0], fs, block, err);
        if (plugin == nullptr) { std::printf ("FAIL: instantiate: %s\n", err.toRawUTF8()); return 1; }
        auto layout = plugin->getBusesLayout();
        layout.inputBuses.getReference (0) = numCh == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.outputBuses.getReference (0) = layout.inputBuses[0];
        check (plugin->setBusesLayout (layout), numCh == 1 ? "mono layout accepted" : "stereo layout accepted");
        plugin->prepareToPlay (fs, block);
        const int lat = plugin->getLatencySamples();
        std::printf ("%d ch: latency %d samples (%.2f ms), %d parameter(s)\n", numCh, lat, 1000.0 * lat / fs, plugin->getParameters().size());
        check (lat == 120, "latency is 2.5 ms at 48 kHz");

        const auto dry = makeSignal (fs, numCh);
        auto* amount = plugin->getParameters()[0];
        for (float a : { 0.0f, 0.5f, 1.0f })
        {
            amount->setValueNotifyingHost (a);
            plugin->reset();
            juce::AudioBuffer<float> buf (dry);
            juce::MidiBuffer midi;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int pos = 0; pos < buf.getNumSamples(); pos += block)
            {
                const int n = std::min (block, buf.getNumSamples() - pos);
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), numCh, pos, n);
                plugin->processBlock (view, midi);
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            bool finite = true;
            for (int c = 0; c < numCh; ++c)
                for (int i = 0; i < buf.getNumSamples(); ++i) finite &= std::isfinite (buf.getSample (c, i));
            // last cycle: hit window vs bleed window (input positions, output shifted by latency)
            const int cyc = (int) (3.5 * fs);
            const float hitIn = rmsDb (dry, cyc, (int) (0.03 * fs)), hitOut = rmsDb (buf, cyc + lat, (int) (0.03 * fs));
            const float bleedIn = rmsDb (dry, cyc + (int) (0.40 * fs), (int) (0.08 * fs));
            const float bleedOut = rmsDb (buf, cyc + lat + (int) (0.40 * fs), (int) (0.08 * fs));
            std::printf ("  amount %3.0f%%: hit %+6.2f dB, bleed window %+6.2f dB, cpu %.3f%% realtime\n", a * 100.0f,
                         hitOut - hitIn, bleedOut - bleedIn, 100.0 * ms / 1000.0 / (buf.getNumSamples() / fs));
            check (finite, "output finite");
            check (std::abs (hitOut - hitIn) < 1.0f, "snare hit level kept (within 1 dB)");
            if (a == 0.0f) check (std::abs (bleedOut - bleedIn) < 0.05f, "transparent at 0 %");
            if (a == 1.0f) check (bleedOut - bleedIn < -6.0f, "bleed window reduced at 100 %");
        }

        // bypass keeps latency: output == input delayed by lat
        {
            plugin->reset();
            juce::AudioBuffer<float> buf (dry);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < buf.getNumSamples(); pos += block)
            {
                const int n = std::min (block, buf.getNumSamples() - pos);
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), numCh, pos, n);
                plugin->processBlockBypassed (view, midi);
            }
            float maxErr = 0.0f;
            for (int i = lat; i < buf.getNumSamples(); ++i) maxErr = std::max (maxErr, std::abs (buf.getSample (0, i) - dry.getSample (0, i - lat)));
            check (maxErr < 1.0e-7f, "bypass = input delayed by latency");
        }

        // state
        {
            amount->setValueNotifyingHost (0.731f);
            juce::MemoryBlock state;
            plugin->getStateInformation (state);
            auto second = format.createInstanceFromDescription (*types[0], fs, block, err);
            second->setStateInformation (state.getData(), (int) state.getSize());
            check (std::abs (second->getParameters()[0]->getValue() - 0.731f) < 1.0e-3f, "state save / restore");
        }
        plugin->releaseResources();
    }

    {
        DebleederProcessor proc;
        proc.apvts.getParameter (DebleederProcessor::amountId)->setValueNotifyingHost (0.62f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File png = renders.getChildFile ("SnareDebleeder_UI.png");
        png.deleteFile();
        juce::FileOutputStream os (png);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("Editor screenshot: %s (%dx%d)\n", png.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    }

    std::printf (failures == 0 ? "ALL HOST TESTS PASSED\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
