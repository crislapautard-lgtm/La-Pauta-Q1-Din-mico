#pragma once
#include <JuceHeader.h>
#include "Dsp.h"
#include "LinearPhase.h"
#include <array>
#include <memory>
#include <vector>

using BandPtr = std::shared_ptr<eq::Band>;
using BandList = std::vector<BandPtr>;

// Cola del audio a la interfaz para el analizador.
struct ScopeFifo
{
    juce::AbstractFifo fifo { 16384 };
    std::array<float, 16384> data {};
    void push (const float* l, const float* r, int n)
    {
        const auto scope = fifo.write (juce::jmin (n, fifo.getFreeSpace()));
        int i = 0;
        scope.forEach ([&] (int index) { data[(size_t) index] = 0.5f * (l[i] + r[i]); ++i; });
    }
    template <typename Fn> void pull (Fn&& fn)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        scope.forEach ([&] (int index) { fn (data[(size_t) index]); });
    }
};

class EqProcessor : public juce::AudioProcessor
{
public:
    EqProcessor();
    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "La Pauta Q1 Dinamico"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return linear.load() ? eq::LinearPhase::tailSamples / rate.load() : 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    std::shared_ptr<const BandList> getBands() const;
    BandPtr addBand (float freq, float gain, int type);
    void removeBand (const BandPtr&);
    void changed() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }

    std::atomic<float> outputGain { 0.0f };
    std::atomic<bool> bypass { false }, linear { false };
    void setLinear (bool);
    std::atomic<double> rate { 48000.0 };
    // Preferencias de la interfaz (se guardan con el proyecto).
    std::atomic<int> uiWidth { 1100 }, analyzerMode { 0 }, dbRange { 18 };
    ScopeFifo preScope, postScope, scScope;

private:
    void publish (std::shared_ptr<const BandList>);
    mutable juce::SpinLock listLock;
    juce::CriticalSection writeLock;
    std::shared_ptr<const BandList> bands = std::make_shared<BandList>();
    std::vector<std::shared_ptr<const BandList>> retired; // evita liberar memoria en el audio
    juce::AudioBuffer<float> keyInput, keySide;
    eq::LinearPhase linearEngine;
    bool wasLinear = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqProcessor)
};
