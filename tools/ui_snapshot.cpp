// Offline test (Linux): runs GloriaMeter's measuring on test signals, prints
// the results next to the expected values, and saves pictures of the windows.
//   ui_snapshot <output folder>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Views.h"

namespace
{
int failures = 0;

void check (const char* what, double got, double want, double tol)
{
    const bool ok = std::abs (got - want) <= tol;
    if (! ok) ++failures;
    std::printf ("%-46s %9.3f  (expected %8.3f +/- %.3f)  %s\n", what, got, want, tol, ok ? "ok" : "FAIL");
}

// Feeds `seconds` of signal through the processor in blocks of 512.
template <typename Gen>
void run (GloriaMeterProcessor& p, double seconds, Gen gen, double sr = 48000.0)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    static juce::int64 t = 0;
    const auto total = (juce::int64) (seconds * sr);
    for (juce::int64 done = 0; done < total; done += 512)
    {
        for (int i = 0; i < 512; ++i, ++t)
        {
            float l = 0, r = 0;
            gen ((double) t / sr, l, r);
            buf.setSample (0, i, l);
            buf.setSample (1, i, r);
        }
        p.processBlock (buf, midi);
    }
}

float vuOf (GloriaMeterProcessor& p, int c)
{
    const float ref = 0.63662f * juce::Decibels::decibelsToGain (p.calibration());
    return juce::Decibels::gainToDecibels (p.engine.out[(size_t) c].needle.load() / ref, -100.0f);
}

void save (juce::Component& c, const juce::File& f, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
    std::printf ("saved %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

template <typename V>
void shoot (GloriaMeterProcessor& p, const juce::File& dir, const char* name, int w, int h, int frames = 30)
{
    V v (p);
    v.setSize (w, h);
    for (int i = 0; i < frames; ++i)
    {
        run (p, 1.0 / 60.0, [] (double t, float& l, float& r)
        {
            // music-like test: two tones with a slow stereo wobble
            const double a = 0.07 * (1.0 + 0.5 * std::sin (t * 2.0));
            l = (float) (a * std::sin (2 * juce::MathConstants<double>::pi * 220.0 * t) + 0.05 * std::sin (2 * juce::MathConstants<double>::pi * 3150.0 * t));
            r = (float) (a * std::sin (2 * juce::MathConstants<double>::pi * 220.0 * t + 0.6) + 0.04 * std::sin (2 * juce::MathConstants<double>::pi * 2010.0 * t));
        });
        v.advance();
    }
    save (v, dir.getChildFile (name), 1.0f);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    dir.createDirectory();
    const double pi2 = 2 * juce::MathConstants<double>::pi;

    GloriaMeterProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    // 1) sine 1 kHz, peak -18 dBFS, both channels: 0 VU at the default calibration
    const float a18 = juce::Decibels::decibelsToGain (-18.0f);
    auto sine18 = [&] (double t, float& l, float& r) { l = r = a18 * (float) std::sin (pi2 * 1000.0 * t); };
    p.engine.requestLoudnessReset();
    run (p, 5.0, sine18);
    check ("sine -18 dBFS: VU (cal -18)", vuOf (p, 0), 0.0, 0.15);
    check ("sine -18 dBFS: VU right", vuOf (p, 1), 0.0, 0.15);
    check ("sine -18 dBFS: sample peak (dBFS)", juce::Decibels::gainToDecibels (p.engine.takePeak (0)), -18.0, 0.05);
    check ("sine -18 dBFS: RMS (dBFS)", 10.0 * std::log10 (p.engine.out[0].rms.load()), -21.01, 0.1);
    check ("sine -18 dBFS stereo: LUFS momentary", p.engine.momentary.load(), -18.0, 0.15);
    check ("sine -18 dBFS stereo: LUFS short-term", p.engine.shortTerm.load(), -18.0, 0.15);
    check ("sine -18 dBFS stereo: LUFS integrated", p.engine.integrated.load(), -18.0, 0.15);
    check ("sine, same on both sides: correlation", p.engine.correlation.load(), 1.0, 0.01);

    // 2) calibration -14: the same sine reads -4 VU
    params::setParam (p.apvts.getParameter (params::id::calibration), -14.0f);
    run (p, 1.0, sine18);
    check ("sine -18 dBFS: VU (cal -14)", vuOf (p, 0), -4.0, 0.15);
    params::setParam (p.apvts.getParameter (params::id::calibration), -18.0f);

    // 3) needle ballistics: silence, then the sine; 99 % after 300 ms, small overshoot
    run (p, 2.0, [] (double, float& l, float& r) { l = r = 0; });
    {
        float at300 = 0, maxV = 0;
        const float ref = 0.63662f * a18;
        for (int k = 0; k < 120; ++k)   // 120 x 512 samples = 1.28 s, in steps of 10.7 ms
        {
            run (p, 512.0 / 48000.0, sine18);
            const float d = p.engine.out[0].needle.load() / ref;
            if (k == 27) at300 = d;     // 28 blocks = 298.7 ms
            maxV = juce::jmax (maxV, d);
        }
        check ("needle: deflection after 300 ms (x 0 VU)", at300, 0.99, 0.015);
        check ("needle: overshoot (%)", (maxV - 1.0f) * 100.0f, 1.2, 0.5);
    }

    // 4) phase: opposite polarity = -1, independent noises ~ 0
    run (p, 2.0, [&] (double t, float& l, float& r) { l = a18 * (float) std::sin (pi2 * 500.0 * t); r = -l; });
    check ("opposite polarity: correlation", p.engine.correlation.load(), -1.0, 0.01);
    {
        juce::Random rnd (1);
        run (p, 3.0, [&] (double, float& l, float& r) { l = 0.1f * (rnd.nextFloat() - 0.5f); r = 0.1f * (rnd.nextFloat() - 0.5f); });
        check ("independent noises: correlation", p.engine.correlation.load(), 0.0, 0.1);
    }

    // 5) LUFS on one channel only: -3 LU less
    p.engine.requestLoudnessReset();
    run (p, 4.0, [&] (double t, float& l, float& r) { l = a18 * (float) std::sin (pi2 * 1000.0 * t); r = 0; });
    check ("sine -18 dBFS left only: LUFS integrated", p.engine.integrated.load(), -21.01, 0.15);

    // 6) 0 dBFS: clip lights up
    run (p, 0.1, [&] (double t, float& l, float& r) { l = r = (float) std::sin (pi2 * 250.0 * t); });
    check ("full-scale sine: clip", p.engine.out[0].clip.load() ? 1.0 : 0.0, 1.0, 0.0);
    p.engine.out[0].clip = false; p.engine.out[1].clip = false;

    // ---- pictures ----
    run (p, 3.0, [] (double, float& l, float& r) { l = r = 0; });   // let the held peaks go
    shoot<DialsView>  (p, dir, "dials.png", 1024, 305);
    shoot<DialsView>  (p, dir, "dials_big.png", 2048, 610);
    shoot<DialsView>  (p, dir, "dials_small.png", 400, 119);
    check ("default plasma mode is Peak", GloriaMeterProcessor().mode(), (double) params::peak, 0.0);
    shoot<PlasmaView> (p, dir, "plasma_peak_thin.png", 130, 900);
    shoot<PlasmaView> (p, dir, "plasma_peak.png", 220, 520);
    params::setParam (p.apvts.getParameter (params::id::mode), (float) params::vu);
    shoot<PlasmaView> (p, dir, "plasma_vu.png", 280, 600);
    params::setParam (p.apvts.getParameter (params::id::mode), (float) params::lufs);
    shoot<PlasmaView> (p, dir, "plasma_lufs.png", 200, 600);
    shoot<PlasmaView> (p, dir, "plasma_lufs_wide.png", 600, 300);
    shoot<PhaseView>  (p, dir, "phase.png", 320, 400);
    shoot<PhaseView>  (p, dir, "phase_wide.png", 600, 400);   // letterboxed
    {
        GloriaMeterEditor ed (p);
        save (ed, dir.getChildFile ("editor.png"), 2.0f);
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL OK" : "SOME CHECKS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
