#include "PbPlugin.h"
#include "RingModDsp.h"

using namespace juce;

/** FH Ring Mod: Frequenz, Bias, Spread, Mix - ohne Latenz. */
class RingModProcessor : public pb::Processor
{
public:
    RingModProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::hzParam ("frequency", "param.frequency", 1.0f, 5000.0f, 440.0f));
        layout.add (pb::percentParam ("bias", "param.bias", 0.0f));
        layout.add (pb::percentParam ("spread", "param.spread", 0.0f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        // ab 1.1.0 hinten angehängt
        layout.add (pb::floatParam ("rectify", "param.rectify", -100.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "frequency", "bias", "spread", "rectify", "mix" }; }
    Point<int> getEditorSize() const override { return { 600, 420 }; }   // Platz für Träger und Spektrum
    std::unique_ptr<Component> createDisplay() override;
    Colour getPluginColour() const override { return Colour (0xFFFF5C8A); }
    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Frequenz 440 Hz, Bias 0, Spread 0, Rectify 0, Mix 100 %).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Bewegung", "Tremolo",            { { "frequency", 6 },  { "bias", 50 } } },
            { "Bewegung", "Stereo-Zittern",     { { "frequency", 15 }, { "bias", 70 }, { "spread", 100 } } },

            { "Synth", "Leichtes Klingeln",     { { "frequency", 600 }, { "mix", 25 } } },
            { "Synth", "Glocke",                { { "frequency", 330 }, { "bias", 20 }, { "mix", 60 } } },
            { "Synth", "Biss in den Mitten",    { { "frequency", 515 }, { "bias", 20 }, { "spread", 20 }, { "rectify", -25 } } },
            { "Synth", "Metall",                { { "frequency", 1200 }, { "mix", 70 } } },

            { "Kreativ", "Roboter",             { { "frequency", 50 } } },
            { "Kreativ", "Zerbröseln",      { { "frequency", 3600 }, { "bias", 100 }, { "spread", 40 }, { "rectify", 75 } } },
            { "Kreativ", "Funkstörung",     { { "frequency", 4500 }, { "rectify", -30 } } },
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, currentSettings());
    }

    RingModDsp::Settings currentSettings() const
    {
        RingModDsp::Settings s;
        s.frequencyHz = param ("frequency");
        s.bias = param ("bias");
        s.spread = param ("spread");
        s.mix = param ("mix");
        s.rectify = param ("rectify") / 100.0f;
        return s;
    }

    RingModDsp dsp;
};

/** Anzeige oben: der Träger, mit dem das Signal multipliziert wird (drei Perioden; rechts blass, wenn versetzt).
    Unten: was aus einem 1-kHz-Ton wird - Spektrum mit Seitenbändern (1 kHz +- k x Träger), echt aus dem
    Träger gerechnet, damit man beim Drehen an der Frequenz sieht, wohin die Töne wandern. */
class RingModDisplay : public pb::Display, private Timer
{
public:
    explicit RingModDisplay (RingModProcessor& p) : processor (p) { startTimerHz (15); }

    void paintBackground (Graphics& g, Rectangle<float> area, const ds::AluTheme& t, Colour) override
    {
        const auto plot = plotFor (area);
        g.setColour (t.grid);
        for (float v : { 1.0f, 0.5f, -0.5f, -1.0f })
            g.fillRect (Rectangle<float> (plot.getX(), yFor (plot, v), plot.getWidth(), 1.0f));
        for (int i = 1; i < 3; ++i)   // Periodengrenzen
            g.fillRect (Rectangle<float> (plot.getX() + plot.getWidth() * (float) i / 3.0f, plot.getY(), 1.0f, plot.getHeight()));
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (plot.getX(), yFor (plot, 0.0f), plot.getWidth(), 1.0f));

        // Spektrum: logarithmische Frequenzachse 20 Hz .. 20 kHz
        const auto spec = spectrumFor (area);
        g.setColour (t.grid);
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.fillRect (Rectangle<float> (xFor (spec, f), spec.getY(), 1.0f, spec.getHeight()));
        g.setColour (t.gridStrong);
        g.fillRect (Rectangle<float> (spec.getX(), spec.getBottom(), spec.getWidth(), 1.0f));

        g.setColour (t.scale);
        g.setFont (ds::alu::scaleFont());
        for (auto [f, label] : { std::pair<float, const char*> { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } })
            g.drawText (label, Rectangle<float> (xFor (spec, f) + 3.0f, spec.getY(), 30.0f, 12.0f), Justification::topLeft);
    }

    void paintContent (Graphics& g, Rectangle<float> area, const ds::AluTheme& t, Colour pc) override
    {
        const auto s = processor.currentSettings();

        // Statuszeile oben rechts (Schema 7a, Kit)
        const auto hz = s.frequencyHz >= 1000.0f ? String (s.frequencyHz / 1000.0f, 2) + " kHz" : String (s.frequencyHz, s.frequencyHz < 10.0f ? 1 : 0) + " Hz";
        drawStatus (g, area, pb::tr ("label.carrier", hz));

        const auto plot = plotFor (area);

        for (int ch = 1; ch >= 0; --ch)
        {
            if (ch == 1 && s.spread < 0.01f)
                continue;

            Path wave;
            constexpr int points = 300;
            for (int i = 0; i <= points; ++i)
            {
                const double ph = 3.0 * i / points + (ch == 1 ? 0.25 * s.spread : 0.0);
                const Point<float> pt (plot.getX() + plot.getWidth() * (float) i / points, yFor (plot, RingModDsp::carrier (s.bias, ph, s.rectify)));
                i == 0 ? wave.startNewSubPath (pt) : wave.lineTo (pt);
            }
            if (ch == 1)
            {
                g.setColour (pc.withAlpha (0.35f));   // rechter Kanal (Spread) gedämpft
                g.strokePath (wave, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            else
            {
                ds::alu::strokeGlow (g, wave, pc, 2.0f, 2.2f);
            }
        }

        paintSpectrum (g, spectrumFor (area), t, pc, s);
    }

private:
    static constexpr float probeHz = 1000.0f;   // Beispielton für das Spektrum
    static constexpr int numHarmonics = 12;

    static Rectangle<float> innerFor (Rectangle<float> area)    { return area.reduced (16.0f, 10.0f).withTrimmedTop (18.0f); }
    static Rectangle<float> plotFor (Rectangle<float> area)     { auto r = innerFor (area); return r.removeFromTop (r.getHeight() * 0.5f); }
    static Rectangle<float> spectrumFor (Rectangle<float> area) { auto r = innerFor (area); r.removeFromTop (r.getHeight() * 0.5f + 10.0f); return r.withTrimmedBottom (1.0f); }
    static float yFor (Rectangle<float> plot, float v)          { return plot.getCentreY() - v * plot.getHeight() * 0.46f; }
    static float xFor (Rectangle<float> spec, float hz)
    {
        return spec.getX() + spec.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0));
    }

    /** Ausgang für einen 1-kHz-Ton: Träger zerlegen (Fourier über eine Periode), jede Trägerharmonische k
        setzt Linien bei |1 kHz +- k x Träger| (halbe Amplitude), der Gleichanteil lässt 1 kHz selbst durch. */
    void paintSpectrum (Graphics& g, Rectangle<float> spec, const ds::AluTheme& t, Colour pc, const RingModDsp::Settings& s)
    {
        constexpr int n = 256;
        float c[n];
        for (int i = 0; i < n; ++i)
            c[i] = RingModDsp::carrier (s.bias, (double) i / n, s.rectify);

        std::vector<std::pair<float, float>> lines;   // Frequenz, Amplitude
        auto add = [&] (float hz, float amp)
        {
            hz = std::abs (hz);
            for (auto& l : lines)
                if (std::abs (l.first - hz) < 0.5f) { l.second += amp; return; }
            lines.push_back ({ hz, amp });
        };

        for (int k = 0; k <= numHarmonics; ++k)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double w = MathConstants<double>::twoPi * k * i / n;
                re += c[i] * std::cos (w);
                im -= c[i] * std::sin (w);
            }
            const float mag = (float) std::sqrt (re * re + im * im) / n;   // k = 0: Gleichanteil, sonst halbe Amplitude
            if (k == 0)
                add (probeHz, (1.0f - s.mix) + s.mix * mag);
            else if (mag > 1.0e-4f)
            {
                add (probeHz + k * s.frequencyHz, s.mix * mag);
                add (probeHz - k * s.frequencyHz, s.mix * mag);
            }
        }

        auto heightFor = [&] (float amp)   // -48 .. 0 dB
        {
            return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (amp, -100.0f) + 48.0f) / 48.0f) * (spec.getHeight() - 14.0f);
        };

        // Eingangston blass, dahinter
        g.setColour (t.scale.withAlpha (0.45f));
        g.fillRect (Rectangle<float> (xFor (spec, probeHz) - 1.0f, spec.getBottom() - heightFor (1.0f), 2.0f, heightFor (1.0f)));

        // Träger: Markierung an der Grundlinie
        if (s.frequencyHz >= 20.0f)
        {
            const float x = xFor (spec, s.frequencyHz);
            Path tri;
            tri.addTriangle (x - 4.0f, spec.getBottom() + 1.0f, x + 4.0f, spec.getBottom() + 1.0f, x, spec.getBottom() - 6.0f);
            g.setColour (t.readout.withAlpha (0.7f));
            g.fillPath (tri);
        }

        for (const auto& [hz, amp] : lines)
        {
            if (hz < 20.0f || hz > 20000.0f || amp < 1.0e-4f)
                continue;
            const float x = xFor (spec, hz), h = heightFor (amp);
            Path bar;
            bar.startNewSubPath (x, spec.getBottom());
            bar.lineTo (x, spec.getBottom() - h);
            ds::alu::strokeGlow (g, bar, pc, 2.0f, 2.2f, PathStrokeType::mitered, PathStrokeType::butt);
        }

        g.setColour (t.scale);
        g.setFont (ds::alu::scaleFont());
        g.drawText (pb::tr ("label.probe"), spec.withHeight (12.0f).withTrimmedLeft (2.0f), Justification::topLeft);
    }

    void timerCallback() override { repaint(); }

    RingModProcessor& processor;
};

std::unique_ptr<Component> RingModProcessor::createDisplay() { return std::make_unique<RingModDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RingModProcessor(); }
