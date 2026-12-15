#include "PluginProcessor.h"
#include "PluginEditor.h"

EqProcessor::EqProcessor()
    : AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)) {}

void EqProcessor::prepareToPlay (double sampleRate, int block)
{
    rate = sampleRate;
    keyInput.setSize (2, juce::jmax (1, block));
    keySide.setSize (2, juce::jmax (1, block));
    for (auto& b : *getBands()) b->reset();
    linearEngine.prepare (sampleRate);
    wasLinear = linear.load();
    setLatencySamples (wasLinear ? eq::LinearPhase::latency : 0);
}

bool EqProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != l.getMainInputChannelSet()) return false;
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
    }
    return true;
}

void EqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto main = getBusBuffer (buffer, true, 0);
    const int total = buffer.getNumSamples(), channels = main.getNumChannels();
    if (channels == 0 || keyInput.getNumSamples() == 0) return;

    juce::AudioBuffer<float> sc;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
        sc = getBusBuffer (buffer, true, 1);

    const auto list = getBands();

    for (int pos = 0; pos < total; pos += keyInput.getNumSamples())
    {
        const int n = juce::jmin (keyInput.getNumSamples(), total - pos);
        float* l = main.getWritePointer (0) + pos;
        float* r = channels > 1 ? main.getWritePointer (1) + pos : nullptr;

        for (int c = 0; c < 2; ++c)
        {
            keyInput.copyFrom (c, 0, main, juce::jmin (c, channels - 1), pos, n);
            if (sc.getNumChannels() > 0)
                keySide.copyFrom (c, 0, sc, juce::jmin (c, sc.getNumChannels() - 1), pos, n);
            else
                keySide.clear (c, 0, n);
        }

        preScope.push (l, r != nullptr ? r : l, n);
        scScope.push (keySide.getReadPointer (0), keySide.getReadPointer (1), n);

        const bool useLinear = linear.load();
        if (useLinear != wasLinear)
        {
            for (auto& b : *list) b->reset();
            linearEngine.reset();
            wasLinear = useLinear;
        }

        if (useLinear)
        {
            // En bypass se mantiene el retardo para no descuadrar la pista.
            linearEngine.process (l, r, keyInput.getReadPointer (0), keyInput.getReadPointer (1),
                                  keySide.getReadPointer (0), keySide.getReadPointer (1), n, *list, bypass.load());
            if (! bypass.load())
            {
                const float g = juce::Decibels::decibelsToGain (outputGain.load());
                for (int c = 0; c < channels; ++c) main.applyGain (c, pos, n, g);
            }
        }
        else if (bypass.load())
        {
            for (auto& b : *list) b->clearMeters();
        }
        else
        {
            for (auto& b : *list)
            {
                auto& key = b->sidechain.load() ? keySide : keyInput;
                b->process (l, r, key.getReadPointer (0), key.getReadPointer (1), n, rate.load());
            }
            const float g = juce::Decibels::decibelsToGain (outputGain.load());
            for (int c = 0; c < channels; ++c) main.applyGain (c, pos, n, g);
        }
        postScope.push (l, r != nullptr ? r : l, n);
    }
}

void EqProcessor::setLinear (bool on)
{
    linear = on;
    setLatencySamples (on ? eq::LinearPhase::latency : 0);
    changed();
}

std::shared_ptr<const BandList> EqProcessor::getBands() const
{
    const juce::SpinLock::ScopedLockType lock (listLock);
    return bands;
}

void EqProcessor::publish (std::shared_ptr<const BandList> next)
{
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                   [] (const auto& p) { return p.use_count() == 1; }), retired.end());
    retired.push_back (getBands());
    const juce::SpinLock::ScopedLockType lock (listLock);
    bands = std::move (next);
}

BandPtr EqProcessor::addBand (float freq, float gain, int type)
{
    const juce::ScopedLock sl (writeLock);
    auto b = std::make_shared<eq::Band>();
    b->freq = freq; b->gain = gain; b->type = type;
    if (type == eq::LowCut || type == eq::HighCut) b->q = 0.7071f;
    auto next = std::make_shared<BandList> (*getBands());
    // Primer color libre, para que cada banda conserve el suyo.
    int colour = 0;
    while (colour < 8 && std::any_of (next->begin(), next->end(),
                                      [colour] (const BandPtr& o) { return o->colour.load() % 8 == colour; }))
        ++colour;
    b->colour = colour < 8 ? colour : (int) next->size();
    next->push_back (b);
    publish (next);
    changed();
    return b;
}

void EqProcessor::removeBand (const BandPtr& band)
{
    const juce::ScopedLock sl (writeLock);
    auto next = std::make_shared<BandList> (*getBands());
    next->erase (std::remove (next->begin(), next->end(), band), next->end());
    publish (next);
    changed();
}

void EqProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("LAPAUTAEQ");
    xml.setAttribute ("output", outputGain.load());
    xml.setAttribute ("bypass", bypass.load());
    xml.setAttribute ("linear", linear.load());
    xml.setAttribute ("uiWidth", uiWidth.load());
    xml.setAttribute ("analyzer", analyzerMode.load());
    xml.setAttribute ("dbRange", dbRange.load());
    for (auto& b : *getBands())
    {
        auto* e = xml.createNewChildElement ("BAND");
        e->setAttribute ("freq", b->freq.load());       e->setAttribute ("gain", b->gain.load());
        e->setAttribute ("q", b->q.load());             e->setAttribute ("type", b->type.load());
        e->setAttribute ("channel", b->channel.load()); e->setAttribute ("slope", b->slope.load());
        e->setAttribute ("enabled", b->enabled.load()); e->setAttribute ("dynamic", b->dynamic.load());
        e->setAttribute ("sidechain", b->sidechain.load());
        e->setAttribute ("threshold", b->threshold.load()); e->setAttribute ("range", b->range.load());
        e->setAttribute ("colour", b->colour.load());
        e->setAttribute ("attack", b->attack.load());   e->setAttribute ("release", b->release.load());
    }
    copyXmlToBinary (xml, dest);
}

void EqProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("LAPAUTAEQ")) return;
    const juce::ScopedLock sl (writeLock);
    outputGain = (float) xml->getDoubleAttribute ("output");
    bypass = xml->getBoolAttribute ("bypass");
    linear = xml->getBoolAttribute ("linear");
    uiWidth = xml->getIntAttribute ("uiWidth", 1100);
    analyzerMode = xml->getIntAttribute ("analyzer", 0);
    dbRange = xml->getIntAttribute ("dbRange", 18);
    setLatencySamples (linear.load() ? eq::LinearPhase::latency : 0);
    auto next = std::make_shared<BandList>();
    for (auto* e : xml->getChildWithTagNameIterator ("BAND"))
    {
        auto b = std::make_shared<eq::Band>();
        auto num = [e] (const char* n, double d) { return (float) e->getDoubleAttribute (n, d); };
        b->freq = num ("freq", 1000); b->gain = num ("gain", 0); b->q = num ("q", 1);
        b->type = e->getIntAttribute ("type"); b->channel = e->getIntAttribute ("channel");
        b->slope = e->getIntAttribute ("slope");
        b->enabled = e->getBoolAttribute ("enabled", true);
        b->dynamic = e->getBoolAttribute ("dynamic");
        b->sidechain = e->getBoolAttribute ("sidechain");
        b->threshold = num ("threshold", -30); b->range = num ("range", -6);
        b->attack = num ("attack", 10); b->release = num ("release", 120);
        b->colour = e->getIntAttribute ("colour", (int) next->size());
        next->push_back (b);
    }
    publish (next);
}

juce::AudioProcessorEditor* EqProcessor::createEditor() { return new EqEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EqProcessor(); }
