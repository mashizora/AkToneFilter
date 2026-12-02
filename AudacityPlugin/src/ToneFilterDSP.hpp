// Host-agnostic port of the Wwise ToneFilter DSP (SoundEnginePlugin/).
// Biquad design: https://www.w3.org/TR/audio-eq-cookbook/ (BPF, constant 0 dB peak gain)
//
// Algorithm (unchanged from the Wwise version):
//   For each block of audio, run the input through 48 narrow band-pass filters
//   (F#3..F7, Q = 40). Each band is turned into a square wave whose amplitude
//   is the band's RMS over the block, and all bands are summed. The result is
//   mixed with the dry signal.
//
// Differences from the Wwise code:
//   * Wwise computed the RMS once per engine buffer (1024 frames by default).
//     Hosts like Audacity use arbitrary, varying buffer sizes, so this
//     processor collects audio into fixed 1024-frame blocks itself. That adds
//     kBlockSize frames of latency, which the plugin reports to the host.
//   * The Wwise accumulation buffer was never zeroed (uninitialised memory);
//     here it starts from zero.
//   * The Wwise ToneFilter::process ran 4 "passes" that all read the original
//     input, so the result was a single biquad. This port runs that single
//     biquad once, which produces the same output.
//   * Coefficients and filter state are double precision (Q = 40 puts the
//     poles very close to the unit circle).

#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace tonefilter
{
    constexpr std::size_t kNumBands = 48;
    constexpr std::uint32_t kBlockSize = 1024; // RMS window = Wwise default buffer size
    constexpr double kQ = 40.0;

    // Band centre frequencies (Hz), F#3 .. F7, as in the Wwise plugin.
    constexpr std::array<double, kNumBands> kBandFrequencies{
        185.00, 196.00, 207.65, 220.00, 233.08, 246.94, 261.63, 277.18,
        293.66, 311.13, 329.63, 349.23, 369.99, 392.00, 415.30, 440.00,
        466.16, 493.88, 523.25, 554.37, 587.33, 622.25, 659.25, 698.46,
        739.99, 783.99, 830.61, 880.00, 932.33, 987.77, 1046.50, 1108.73,
        1174.66, 1244.51, 1318.51, 1396.91, 1479.98, 1567.98, 1661.22, 1760.00,
        1864.66, 1975.53, 2093.00, 2217.46, 2349.32, 2489.02, 2637.02, 2793.83,
    };

    /** Band-pass biquad, transposed direct form II. */
    class BandPass
    {
    public:
        void setCoefficients(double sampleRate, double frequency, double q)
        {
            const double pi = 3.14159265358979323846;
            const double omega = 2.0 * pi * (frequency / sampleRate);
            const double alpha = std::sin(omega) / (2.0 * q);
            const double scale = 1.0 / (1.0 + alpha);

            b0 = alpha * scale;
            b2 = -alpha * scale;
            a1 = -2.0 * std::cos(omega) * scale;
            a2 = (1.0 - alpha) * scale;
        }

        void reset() { s1 = s2 = 0.0; }

        double tick(double x)
        {
            const double y = b0 * x + s1;
            s1 = -a1 * y + s2; // b1 == 0
            s2 = b2 * x - a2 * y;
            return y;
        }

        void flushDenormals()
        {
            if (std::fabs(s1) < 1e-30) s1 = 0.0;
            if (std::fabs(s2) < 1e-30) s2 = 0.0;
        }

    private:
        double b0 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double s1 = 0.0, s2 = 0.0;
    };

    /** One channel of the tone filter. Output lags input by latency() frames. */
    class Processor
    {
    public:
        static constexpr std::uint32_t latency() { return kBlockSize; }

        void prepare(double sampleRate)
        {
            for (std::size_t b = 0; b < kNumBands; ++b)
                bands[b].setCoefficients(sampleRate, kBandFrequencies[b], kQ);
            reset();
        }

        void reset()
        {
            for (auto &band : bands)
                band.reset();
            inBlock.fill(0.0f);
            outBlock.fill(0.0f);
            pos = 0;
        }

        /** Works in place (in == out is allowed). mix: 0 = dry, 1 = wet. */
        void process(const float *in, float *out, std::uint32_t numFrames, float mix)
        {
            for (std::uint32_t i = 0; i < numFrames; ++i)
            {
                const float x = in[i];
                out[i] = outBlock[pos];
                inBlock[pos] = x;
                if (++pos == kBlockSize)
                {
                    processBlock(mix);
                    pos = 0;
                }
            }
        }

    private:
        void processBlock(float mix)
        {
            wet.fill(0.0);

            for (auto &band : bands)
            {
                double sumSquares = 0.0;
                for (std::uint32_t i = 0; i < kBlockSize; ++i)
                {
                    const double y = band.tick(inBlock[i]);
                    bandOut[i] = y;
                    sumSquares += y * y;
                }
                band.flushDenormals();

                // Clip the (near-)sine into a square wave at the band's RMS level.
                const double rms = std::sqrt(sumSquares / kBlockSize);
                for (std::uint32_t i = 0; i < kBlockSize; ++i)
                    wet[i] += bandOut[i] > 0.0 ? rms : -rms;
            }

            const double m = mix < 0.0f ? 0.0 : (mix > 1.0f ? 1.0 : mix);
            for (std::uint32_t i = 0; i < kBlockSize; ++i)
                outBlock[i] = static_cast<float>(wet[i] * m + inBlock[i] * (1.0 - m));
        }

        std::array<BandPass, kNumBands> bands{};
        std::array<float, kBlockSize> inBlock{};
        std::array<float, kBlockSize> outBlock{};
        std::array<double, kBlockSize> bandOut{};
        std::array<double, kBlockSize> wet{};
        std::uint32_t pos = 0;
    };
}
