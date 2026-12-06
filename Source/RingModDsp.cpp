#include "RingModDsp.h"

void RingModDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    frequency.reset (sr, 0.05);
    for (auto* v : { &bias, &spread, &mix, &rectify })
        v->reset (sr, 0.05);
    reset();
}

void RingModDsp::reset()
{
    phase = 0.0;
    frequency.setCurrentAndTargetValue (frequency.getTargetValue());
    for (auto* v : { &bias, &spread, &mix, &rectify })
        v->setCurrentAndTargetValue (v->getTargetValue());
}

void RingModDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    frequency.setTargetValue (juce::jlimit (1.0f, 5000.0f, s.frequencyHz));
    bias.setTargetValue (juce::jlimit (0.0f, 1.0f, s.bias));
    spread.setTargetValue (juce::jlimit (0.0f, 1.0f, s.spread));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));
    rectify.setTargetValue (juce::jlimit (-1.0f, 1.0f, s.rectify));

    auto* left = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float b = bias.getNextValue(), sp = spread.getNextValue(), m = mix.getNextValue(), rc = rectify.getNextValue();
        const double hz = frequency.getNextValue();

        left[i] += m * (left[i] * carrier (b, phase, rc) - left[i]);
        if (right != nullptr)
            right[i] += m * (right[i] * carrier (b, phase + 0.25 * sp, rc) - right[i]);

        phase += hz / sampleRate;
        if (phase >= 1.0)
            phase -= 1.0;
    }
}
