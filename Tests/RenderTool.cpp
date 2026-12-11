// RenderTool in.wav out.wav amount(0..1)
// Runs debleed::Debleeder over a file in 512-sample blocks, removes the latency, writes 32-bit float.
#include <cstdlib>
#include <juce_audio_formats/juce_audio_formats.h>
#include "DebleederDSP.h"

int main (int argc, char** argv)
{
    if (argc < 4) { std::printf ("usage: RenderTool in.wav out.wav amount\n"); return 2; }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (argv[1])));
    if (reader == nullptr) { std::printf ("cannot read %s\n", argv[1]); return 1; }

    const int nc = (int) reader->numChannels, n = (int) reader->lengthInSamples;
    debleed::Debleeder dsp;
    dsp.prepare (reader->sampleRate, nc);
    dsp.setAmount ((float) std::atof (argv[3]));
    dsp.reset();
    const int lat = dsp.getLatencySamples();

    juce::AudioBuffer<float> buf (nc, n + lat);
    buf.clear();
    reader->read (&buf, 0, n, 0, true, true);

    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int pos = 0; pos < buf.getNumSamples(); pos += 512)
    {
        const int len = std::min (512, buf.getNumSamples() - pos);
        float* ptrs[8];
        for (int c = 0; c < nc; ++c) ptrs[c] = buf.getWritePointer (c, pos);
        dsp.process (ptrs, nc, len);
    }
    const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;

    juce::AudioBuffer<float> out (nc, n);
    for (int c = 0; c < nc; ++c) out.copyFrom (c, 0, buf, c, lat, n);

    juce::File of (argv[2]);
    of.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (std::make_unique<juce::FileOutputStream> (of));
    auto opts = juce::AudioFormatWriterOptions().withSampleRate (reader->sampleRate).withNumChannels (nc)
                    .withBitsPerSample (32).withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto writer = wav.createWriterFor (os, opts);
    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (out, 0, n)) { std::printf ("write failed\n"); return 1; }
    std::printf ("rendered %.1f s in %.0f ms (%.3f%% of realtime, %d ch), latency %d samples\n",
                 n / reader->sampleRate, ms, 100.0 * ms / 1000.0 / (n / reader->sampleRate), nc, lat);
    return 0;
}
