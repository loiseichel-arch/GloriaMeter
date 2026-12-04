#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// All the measuring, on the audio thread. The sound itself is never changed.
// The window reads the results through atomics (no lock, no allocation):
//   - needle      : VU needle position (rectified signal through a 2nd-order
//                   "needle" model: 99 % in 300 ms, ~1.2 % overshoot)
//   - peak        : highest sample since the window last looked
//   - rms         : mean square over ~300 ms
//   - loudness    : K-weighted (ITU-R BS.1770-4), Momentary 400 ms,
//                   Short-term 3 s and gated Integrated (stereo sum)
//   - correlation : phase correlation over ~300 ms (-1 .. +1)
//   - scope       : the last samples, for the goniometer
namespace gm
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
};

// BS.1770 K-weighting for any sample rate (the analog prototypes of the
// standard's 48 kHz coefficients, as in libebur128).
inline void makeKWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
        shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0;
        shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0;
        hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

inline float powerToLufs (double p) noexcept { return p > 1.0e-15 ? (float) (-0.691 + 10.0 * std::log10 (p)) : -200.0f; }

class MeterEngine
{
public:
    static constexpr int scopeSize = 8192;   // power of two

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // VU needle (IEC 60268-17): 2nd order, first reaches 99 % after
        // 300 ms, then overshoots by about 1.2 %.
        zeta = 0.815;
        omega = 13.589;
        dt = 1.0 / fs;
        kRms  = 1.0 - std::exp (-1.0 / (0.3 / 4.6 * fs));    // ~300 ms to 99 %
        kCorr = 1.0 - std::exp (-1.0 / (0.3 / 4.6 * fs));
        subLen = juce::jmax (1, juce::roundToInt (fs * 0.1));  // 100 ms sub-blocks
        for (auto& c : ch)
        {
            makeKWeighting (fs, c.shelf, c.hp);
            c.shelf.reset(); c.hp.reset();
            c.pos = c.vel = 0; c.ms = 0;
        }
        sLR = sLL = sRR = 0;
        subCount = subIndex = subFilled = 0;
        sub.fill (0.0);
        momentary.store (-200.0f); shortTerm.store (-200.0f);
        resetLoudness();
        for (auto& s : scope) std::fill (s.begin(), s.end(), 0.0f);
        writePos.store (0);
    }

    // Called from the window: clears the Integrated loudness (and the history
    // used for Momentary / Short-term stays).
    void requestLoudnessReset() noexcept { resetRequested.store (true); }

    void process (const float* const* data, int numChannels, int n) noexcept
    {
        if (resetRequested.exchange (false))
            resetLoudness();

        const float* L = data[0];
        const float* R = numChannels > 1 ? data[1] : data[0];
        float pk[2] = { 0, 0 };
        bool over[2] = { false, false };
        int w = writePos.load (std::memory_order_relaxed);
        const double w2 = omega * omega, damp = 2.0 * zeta * omega;

        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                const double v = x[c];
                const double a = std::abs (v);
                pk[c] = juce::jmax (pk[c], (float) a);
                if (a >= 0.99999) over[c] = true;

                // needle (semi-implicit Euler, stable at audio rates)
                s.vel += (w2 * (a - s.pos) - damp * s.vel) * dt;
                s.pos += s.vel * dt;

                s.ms += (v * v - s.ms) * kRms;

                const double k = s.hp.process (s.shelf.process (v));
                s.subSum += k * k;
            }

            sLR += ((double) x[0] * x[1] - sLR) * kCorr;
            sLL += ((double) x[0] * x[0] - sLL) * kCorr;
            sRR += ((double) x[1] * x[1] - sRR) * kCorr;

            scope[0][(size_t) w] = x[0];
            scope[1][(size_t) w] = x[1];
            w = (w + 1) & (scopeSize - 1);

            if (++subCount >= subLen)
                endSubBlock();
        }
        writePos.store (w, std::memory_order_release);
        samplesWritten.fetch_add ((juce::uint32) n, std::memory_order_relaxed);

        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[(size_t) c];
            out[(size_t) c].needle.store ((float) s.pos, std::memory_order_relaxed);
            out[(size_t) c].rms.store ((float) s.ms, std::memory_order_relaxed);
            float cur = out[(size_t) c].peak.load (std::memory_order_relaxed);
            while (pk[c] > cur && ! out[(size_t) c].peak.compare_exchange_weak (cur, pk[c])) {}
            if (over[c]) out[(size_t) c].clip.store (true, std::memory_order_relaxed);
        }
        const double e = sLL * sRR;
        correlation.store (e > 1.0e-14 ? (float) juce::jlimit (-1.0, 1.0, sLR / std::sqrt (e)) : 0.0f,
                           std::memory_order_relaxed);
    }

    // ---- read from the window ----
    struct Channel
    {
        std::atomic<float> needle { 0 }, rms { 0 }, peak { 0 };
        std::atomic<bool> clip { false };
    };
    std::array<Channel, 2> out;
    std::atomic<float> momentary { -200.0f }, shortTerm { -200.0f }, integrated { -200.0f };
    std::atomic<float> correlation { 0.0f };

    float takePeak (int c) noexcept { return out[(size_t) c].peak.exchange (0.0f); }

    // Copies the newest `count` sample pairs (oldest first). Returns how many
    // samples were written since the previous call (to know what is new).
    juce::uint32 readScope (float* l, float* r, int count) noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < count; ++i)
        {
            const int k = (w - count + i) & (scopeSize - 1);
            l[i] = scope[0][(size_t) k];
            r[i] = scope[1][(size_t) k];
        }
        const auto total = samplesWritten.load (std::memory_order_relaxed);
        const auto fresh = total - lastScopeRead;
        lastScopeRead = total;
        return fresh;
    }

private:
    struct State
    {
        Biquad shelf, hp;
        double pos = 0, vel = 0, ms = 0, subSum = 0;
    };

    void endSubBlock() noexcept
    {
        double sum = 0;
        for (auto& s : ch) { sum += s.subSum / (double) subCount; s.subSum = 0; }
        subCount = 0;

        sub[(size_t) subIndex] = sum;           // stereo power of these 100 ms
        subIndex = (subIndex + 1) % 30;
        subFilled = juce::jmin (30, subFilled + 1);

        auto meanOf = [this] (int count)
        {
            count = juce::jmin (count, subFilled);
            double m = 0;
            for (int i = 1; i <= count; ++i) m += sub[(size_t) ((subIndex - i + 30) % 30)];
            return count > 0 ? m / count : 0.0;
        };
        const double m400 = meanOf (4);
        momentary.store (powerToLufs (m400), std::memory_order_relaxed);
        shortTerm.store (powerToLufs (meanOf (30)), std::memory_order_relaxed);

        // Integrated: one 400 ms block every 100 ms (75 % overlap), gated.
        if (subFilled >= 4)
        {
            const float l = powerToLufs (m400);
            if (l > -70.0f)
            {
                const int bin = juce::jlimit (0, bins - 1, (int) ((l + 70.0f) * 10.0f));
                histCount[(size_t) bin] += 1;
                histSum[(size_t) bin] += m400;
                blockCount += 1;
                blockSum += m400;
            }
            if (blockCount > 0)
            {
                const float gate = powerToLufs (blockSum / blockCount) - 10.0f;
                const int first = juce::jlimit (0, bins - 1, (int) std::ceil ((gate + 70.0f) * 10.0f));
                double s = 0, c = 0;
                for (int b = first; b < bins; ++b) { s += histSum[(size_t) b]; c += histCount[(size_t) b]; }
                integrated.store (c > 0 ? powerToLufs (s / c) : -200.0f, std::memory_order_relaxed);
            }
        }
    }

    void resetLoudness() noexcept
    {
        std::fill (histCount.begin(), histCount.end(), 0.0);
        std::fill (histSum.begin(), histSum.end(), 0.0);
        blockCount = 0; blockSum = 0;
        integrated.store (-200.0f);
    }

    static constexpr int bins = 800;   // 0.1 LU from -70 to +10 LUFS

    double fs = 48000, zeta = 0.82, omega = 18.7, dt = 1.0 / 48000;
    double kRms = 0.01, kCorr = 0.01;
    std::array<State, 2> ch;
    double sLR = 0, sLL = 0, sRR = 0;

    int subLen = 4800, subCount = 0, subIndex = 0, subFilled = 0;
    std::array<double, 30> sub {};
    std::array<double, bins> histCount {}, histSum {};
    double blockCount = 0, blockSum = 0;
    std::atomic<bool> resetRequested { false };

    std::array<std::array<float, scopeSize>, 2> scope {};
    std::atomic<int> writePos { 0 };
    std::atomic<juce::uint32> samplesWritten { 0 };
    juce::uint32 lastScopeRead = 0;
};
} // namespace gm
