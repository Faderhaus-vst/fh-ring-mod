#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

/** DSP von FH Ring Mod - ohne JUCE-Processor, damit der Test ihn direkt messen kann.
    Multipliziert das Signal mit einem Sinus-Träger. Bias schiebt den Träger nach oben: 0 = Ringmodulation
    (nur Summen- und Differenzfrequenz), 100 % = Amplitudenmodulation (Original bleibt hörbar).
    Spread versetzt den Träger rechts um bis zu 90°. Kein Puffer: Latenz 0. */
class RingModDsp
{
public:
    struct Settings
    {
        float frequencyHz = 440.0f;   // 1..5000 Hz
        float bias = 0.0f;            // 0..1
        float spread = 0.0f;          // 0..1: Träger rechts um bis zu 90° versetzt
        float mix = 1.0f;             // 0..1
        float rectify = 0.0f;         // -1..1: + Vollweg (|sin|), - Einweg (nur positive Halbwelle)
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Verarbeitet den Block an Ort und Stelle. Einstellungen werden pro Block übernommen und geglättet. */
    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Trägerwert bei Phase 'phase' (Zyklen) - gemeinsam für DSP und Anzeige. */
    static float carrier (float bias, double phase, float rectify = 0.0f) noexcept
    {
        float w = (float) std::sin (juce::MathConstants<double>::twoPi * phase);
        // Rectify: zum gleichgerichteten Sinus überblenden (Vollweg bei +, Einweg bei -)
        const float target = rectify >= 0.0f ? std::abs (w) : juce::jmax (0.0f, w);
        w += std::abs (rectify) * (target - w);
        return (1.0f - 0.5f * bias) * w + 0.5f * bias;
    }

private:
    double sampleRate = 44100.0, phase = 0.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> frequency { 440.0f };
    juce::SmoothedValue<float> bias { 0.0f }, spread { 0.0f }, mix { 1.0f }, rectify { 0.0f };
};
