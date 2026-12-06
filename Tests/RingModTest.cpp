// Messprogramm für FH Ring Mod - läuft im Release-CI, Release nur wenn alles grün ist.
#include "RingModDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    void run (RingModDsp& dsp, Buffer& b, const RingModDsp::Settings& s, int start = 0, int length = -1)
    {
        length = length < 0 ? b.getNumSamples() - start : length;
        for (int pos = start; pos < start + length; pos += 512)
        {
            const int n = juce::jmin (512, start + length - pos);
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, n);
            dsp.process (view, s);
        }
    }

    std::unique_ptr<RingModDsp> make (const RingModDsp::Settings& s, int channels = 2)
    {
        auto dsp = std::make_unique<RingModDsp>();
        dsp->prepare (sr, 512, channels);
        auto warm = silence (0.3, sr, channels);
        run (*dsp, warm, s);
        dsp->reset();
        return dsp;
    }

    Buffer dc (double seconds, float value)
    {
        auto b = silence (seconds, sr);
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill (b.getWritePointer (ch), value, b.getNumSamples());
        return b;
    }
}

int main()
{
    Report r ("FH Ring Mod");

    // Mix 0: unverändert, ohne Latenz
    {
        RingModDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (4096, 100);
        run (*dsp, x, s);
        r.check (indexOfPeak (x) == 100 && near (x.getSample (0, 100), 1.0f, 1.0e-6f) && peak (x, 101) < 1.0e-6f,
                 "Mix 0: Signal unverändert, Latenz 0 Samples");
    }

    // Ringmodulation: 1 kHz x 200 Hz -> 800 Hz und 1200 Hz je halber Pegel, 1 kHz verschwindet
    {
        RingModDsp::Settings s;
        s.frequencyHz = 200.0f;
        auto dsp = make (s);
        auto x = sine (1000.0, 1.0, sr, 0.5f);
        run (*dsp, x, s);
        const float lo = magnitudeAt (x, 800.0, sr), hi = magnitudeAt (x, 1200.0, sr), orig = magnitudeAt (x, 1000.0, sr);
        r.check (near (lo, 0.25f, 0.005f) && near (hi, 0.25f, 0.005f),
                 "Bias 0: Seitenbänder 800/1200 Hz bei " + fmt (lo, 3) + " / " + fmt (hi, 3) + " (soll 0,25)");
        r.check (toDb (orig / 0.5f) < -60.0f, "Bias 0: Original 1 kHz unterdrückt (" + fmt (toDb (orig / 0.5f), 0) + " dB)");
    }

    // Bias 100 %: Amplitudenmodulation, Original bleibt mit halbem Pegel
    {
        RingModDsp::Settings s;
        s.frequencyHz = 200.0f;
        s.bias = 1.0f;
        auto dsp = make (s);
        auto x = sine (1000.0, 1.0, sr, 0.5f);
        run (*dsp, x, s);
        const float orig = magnitudeAt (x, 1000.0, sr), side = magnitudeAt (x, 1200.0, sr);
        r.check (near (orig, 0.25f, 0.005f) && near (side, 0.125f, 0.005f),
                 "Bias 100 %: Original " + fmt (orig, 3) + " (soll 0,25), Seitenband " + fmt (side, 3) + " (soll 0,125)");
    }

    // Trägerfrequenz genau: Gleichspannung rein -> Träger raus, Spread 100 % -> rechts 90° versetzt (Kosinus)
    {
        RingModDsp::Settings s;
        s.frequencyHz = 1234.0f;
        s.spread = 1.0f;
        auto dsp = make (s);
        auto x = dc (1.0, 1.0f);
        run (*dsp, x, s);
        const float level = magnitudeAt (x, 1234.0, sr, 0, 0, 48000);
        r.check (near (level, 1.0f, 0.01f), "Träger 1234 Hz: Pegel " + fmt (level, 3) + " bei 1234 Hz (soll 1,0)");

        float err = 0.0f;
        for (int i = 0; i < 48000; ++i)
            err = juce::jmax (err, std::abs (x.getSample (1, i) - (float) std::cos (juce::MathConstants<double>::twoPi * 1234.0 * i / sr)));
        r.check (err < 1.0e-3f, "Spread 100 %: rechts genau 90° versetzt (Abweichung " + fmt (err, 5) + ")");
    }

    // Bias und Mix umschalten ohne Knackser (Gleichspannung, langsamer Träger)
    {
        RingModDsp::Settings a, b;
        a.frequencyHz = 5.0f; a.bias = 0.0f; a.mix = 0.2f;
        b.frequencyHz = 20.0f; b.bias = 1.0f; b.mix = 1.0f;
        auto dsp = make (a);
        auto x = dc (2.0, 0.5f);
        run (*dsp, x, a, 0, 48000);
        run (*dsp, x, b, 48000, 48000);
        const float step = maxStep (Buffer (x.getArrayOfWritePointers(), 2, 1, 95999));
        r.check (step < 0.005f, "Bias 0->100 %, Mix 20->100 %, 5->20 Hz: ohne Sprung (größter Schritt " + fmt (step, 5) + ")");
    }

    // Mono, laut, Stille
    {
        RingModDsp::Settings s;
        s.frequencyHz = 5000.0f; s.bias = 0.5f; s.spread = 1.0f;
        auto dsp = make (s, 1);
        auto mono = noise (1.0, sr, 1.0f, 1);
        run (*dsp, mono, s);
        r.check (allFinite (mono) && peak (mono) <= 1.0f, "Mono, lautes Rauschen: gültig, nie lauter als der Eingang");

        auto dsp2 = make (s);
        auto quiet = silence (0.5, sr);
        run (*dsp2, quiet, s);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    // Rectify: gleichgerichteter Träger hat einen Gleichanteil -> das Original kommt anteilig durch
    // (Vollweg 2/pi = -3,9 dB, Einweg 1/pi = -9,9 dB); ohne Rectify kein Original
    for (float rect : { 0.0f, 1.0f, -1.0f })
    {
        RingModDsp::Settings s;
        s.rectify = rect;
        auto dsp = make (s);
        auto x = sine (100.0, 1.0, sr, 0.5f);
        run (*dsp, x, s);
        const float through = toDb (magnitudeAt (x, 100.0, sr, 0, 4800, 43200) / 0.5f);
        const float expected = rect == 0.0f ? -200.0f : toDb (rect > 0.0f ? 2.0f / juce::MathConstants<float>::pi : 1.0f / juce::MathConstants<float>::pi);
        r.check (rect == 0.0f ? through < -40.0f : near (through, expected, 0.3f),
                 "Rectify " + juce::String (juce::roundToInt (rect * 100)) + " %: 100 Hz im Ausgang " + fmt (through, 1) + " dB");
    }

    return r.finish();
}
