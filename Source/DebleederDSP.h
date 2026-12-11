// SNARE DEBLEEDER - Scumlight Studio
// Core DSP, free of JUCE so it can be used by the plugin and by offline tests alike.
//
// Behaviour measured from FabFilter Saturn 2's band-dynamics de-bleed trick
// (see analysis/FINDINGS.md):
//   * zero-phase crossover at 1 kHz with Linkwitz-Riley 24 dB/oct magnitude,
//     realised as a short linear-phase FIR (2.5 ms latency); HP = delayed input - LP
//   * detector on the full-band input, peak, instant attack, 5 ms release
//   * downward expander: threshold -12 dBFS, 12 dB soft knee, 1 dB GR per dB below,
//     range 36 dB, then 100 ms release smoothing on the gain reduction
//   * the knob (0..1) scales the gain reduction in dB, exactly like Saturn's
//     Dynamics 0 .. -1.0; only the band above 1 kHz is attenuated
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace debleed
{

struct Settings
{
    double crossoverHz   = 1000.0;
    double halfLengthSec = 0.0025;  // FIR half length == plugin latency
    float  thresholdDb   = -12.0f;
    float  kneeDb        = 12.0f;
    float  rangeDb       = 36.0f;
    double detReleaseSec = 0.005;
    double grReleaseSec  = 0.100;
};

// Zero-phase low-pass with |H| = 1 / (1 + (f/fc)^4), closed-form impulse response.
inline std::vector<float> designLowpass (double sampleRate, double fc, int half)
{
    std::vector<double> h ((size_t) (2 * half + 1));
    const double pi = 3.14159265358979323846;
    double sum = 0.0;
    for (int n = -half; n <= half; ++n)
    {
        const double r = 2.0 * pi * fc * std::abs ((double) n / sampleRate) / std::sqrt (2.0);
        const double v = fc * pi / std::sqrt (2.0) * std::exp (-r) * (std::cos (r) + std::sin (r)) / sampleRate;
        h[(size_t) (n + half)] = v;
        sum += v;
    }
    std::vector<float> out (h.size());
    for (size_t i = 0; i < h.size(); ++i)
        out[i] = (float) (h[i] / sum);  // exact unity at DC
    return out;
}

// Static expander curve: gain reduction in dB (<= 0) for a detector level in dBFS.
inline float curveDb (float levelDb, const Settings& s)
{
    const float lo = s.thresholdDb - 0.5f * s.kneeDb, hi = s.thresholdDb + 0.5f * s.kneeDb;
    float gr;
    if (levelDb >= hi)      gr = 0.0f;
    else if (levelDb <= lo) gr = levelDb - s.thresholdDb;
    else                    { const float q = hi - levelDb; gr = -q * q / (2.0f * s.kneeDb); }
    return std::max (gr, -s.rangeDb);
}

class Debleeder
{
public:
    void prepare (double sampleRate, int numChannels, Settings s = {})
    {
        settings = s;
        fs = sampleRate;
        half = std::max (1, (int) std::lround (settings.halfLengthSec * fs));
        taps = designLowpass (fs, settings.crossoverHz, half);
        len = (int) taps.size();
        channels = std::max (1, numChannels);
        // each channel: doubled ring buffer so the FIR window is always contiguous
        lines.assign ((size_t) channels, std::vector<float> ((size_t) (2 * len), 0.0f));
        detCoef = (float) std::exp (-1.0 / (settings.detReleaseSec * fs));
        grCoef  = (float) std::exp (-1.0 / (settings.grReleaseSec * fs));
        reset();
    }

    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        writePos = 0;
        env = 0.0f;
        grSmooth = 0.0f;
        depth = targetDepth;
        meterDb.store (0.0f);
    }

    int getLatencySamples() const { return half; }

    // amount 0..1 (== Saturn Dynamics 0 .. -1.0). Smoothed internally (~30 ms).
    void setAmount (float amount) { targetDepth = std::clamp (amount, 0.0f, 1.0f); }

    // In-place processing of `numChannels` channel pointers.
    void process (float* const* data, int numChannels, int numSamples)
    {
        const int nc = std::min (numChannels, channels);
        const float depthStep = 1.0f / (float) std::max (1.0, 0.03 * fs);
        float blockMinGr = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            // push input, read delayed (centre) sample for the detector
            float peak = 0.0f;
            for (int c = 0; c < nc; ++c)
            {
                auto& l = lines[(size_t) c];
                const float x = data[c][i];
                l[(size_t) writePos] = x;
                l[(size_t) (writePos + len)] = x;
                peak = std::max (peak, std::abs (delayedSample (c)));
            }

            // detector + static curve + release smoothing (all at full depth)
            env = peak > env ? peak : detCoef * env + (1.0f - detCoef) * peak;
            const float levelDb = 20.0f * std::log10 (std::max (env, 1.0e-9f));
            const float gr = curveDb (levelDb, settings);
            grSmooth = gr > grSmooth ? gr : grCoef * grSmooth + (1.0f - grCoef) * gr;

            if (depth != targetDepth)
                depth = depth < targetDepth ? std::min (targetDepth, depth + depthStep)
                                            : std::max (targetDepth, depth - depthStep);

            const float grDb = depth * grSmooth;
            const float g = std::pow (10.0f, grDb * 0.05f);
            blockMinGr = std::min (blockMinGr, grDb);

            for (int c = 0; c < nc; ++c)
            {
                const float xd = delayedSample (c);
                const float lp = lowpass (c);
                data[c][i] = lp + g * (xd - lp);
            }
            for (int c = nc; c < numChannels; ++c)
                data[c][i] = 0.0f;

            if (++writePos == len) writePos = 0;
        }
        meterDb.store (blockMinGr);
    }

    // Bypass that keeps the latency, so host bypass does not shift the track in time.
    void processBypassed (float* const* data, int numChannels, int numSamples)
    {
        const int nc = std::min (numChannels, channels);
        for (int i = 0; i < numSamples; ++i)
        {
            for (int c = 0; c < nc; ++c)
            {
                auto& l = lines[(size_t) c];
                l[(size_t) writePos] = data[c][i];
                l[(size_t) (writePos + len)] = data[c][i];
                data[c][i] = delayedSample (c);
            }
            if (++writePos == len) writePos = 0;
        }
        env = 0.0f;
        grSmooth = 0.0f;
        meterDb.store (0.0f);
    }

    // Current gain reduction of the top band in dB (<= 0), for the meter.
    std::atomic<float> meterDb { 0.0f };

private:
    // newest sample sits at index writePos + len, oldest of the window at writePos + 1
    float delayedSample (int c) const { return lines[(size_t) c][(size_t) (writePos + len - half)]; }

    float lowpass (int c) const
    {
        const float* x = lines[(size_t) c].data() + writePos + 1;  // oldest .. newest (len samples)
        const float* h = taps.data();
        float a0 = 0, a1 = 0, a2 = 0, a3 = 0;
        int k = 0;
        for (; k + 4 <= len; k += 4)
        {
            a0 += h[k] * x[k];
            a1 += h[k + 1] * x[k + 1];
            a2 += h[k + 2] * x[k + 2];
            a3 += h[k + 3] * x[k + 3];
        }
        for (; k < len; ++k) a0 += h[k] * x[k];
        return (a0 + a1) + (a2 + a3);
    }

    Settings settings;
    double fs = 48000.0;
    int half = 120, len = 241, channels = 1, writePos = 0;
    std::vector<float> taps;
    std::vector<std::vector<float>> lines;
    float detCoef = 0.0f, grCoef = 0.0f, env = 0.0f, grSmooth = 0.0f;
    float depth = 0.5f, targetDepth = 0.5f;
};

} // namespace debleed
