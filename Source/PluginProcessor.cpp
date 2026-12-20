#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

SideBus& SideBus::get (int ch)
{
    static SideBus buses[8];
    return buses[jlimit (0, 7, ch - 1)];
}

namespace
{
    constexpr float kPi = MathConstants<float>::pi;
    inline float coefMs (float ms, double sr) { return 1.f - std::exp (-1.f / (jmax (0.01f, ms) * 0.001f * (float) sr)); }
}

AudioProcessorValueTreeState::ParameterLayout SideFilterProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [] (const char* s) { return ParameterID { s, 1 }; };
    auto fl = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (pid (id), name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    auto lg = [] (float a, float b, float mid) { NormalisableRange<float> r (a, b); r.setSkewForCentre (mid); return r; };

    l.add (std::make_unique<AudioParameterChoice> (pid (ID::role), "Role", StringArray { "FILTER", "SEND" }, 0));
    l.add (std::make_unique<AudioParameterInt> (pid (ID::channel), "Channel", 1, 8, 1));
    l.add (std::make_unique<AudioParameterChoice> (pid (ID::source), "Sidechain Source", StringArray { "INTERNAL", "HOST", "CHANNEL" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (pid (ID::type), "Filter Type", StringArray { "LP 12", "LP 24", "HP 12", "HP 24", "BAND", "NOTCH" }, 0));
    fl (ID::cutoff, "Cutoff", lg (20.f, 20000.f, 800.f), 600.f, " Hz");
    fl (ID::res, "Resonance", { 0.f, 1.f }, 0.35f);
    fl (ID::drive, "Drive", { 0.f, 1.f }, 0.f);
    fl (ID::scAmt, "Filter Amount", { -1.f, 1.f }, 0.6f);
    fl (ID::duck, "Duck", { 0.f, 1.f }, 0.f);
    fl (ID::scGain, "SC Gain", { -24.f, 24.f }, 0.f, " dB");
    fl (ID::thr, "Threshold", { -60.f, 0.f }, -30.f, " dB");
    fl (ID::atk, "Attack", lg (0.1f, 200.f, 8.f), 5.f, " ms");
    fl (ID::rel, "Release", lg (5.f, 1500.f, 150.f), 180.f, " ms");
    fl (ID::curve, "Curve", lg (0.3f, 3.f, 1.f), 1.f);
    fl (ID::detHpf, "Detector HPF", lg (20.f, 500.f, 100.f), 80.f, " Hz");
    fl (ID::mix, "Mix", { 0.f, 1.f }, 1.f);
    fl (ID::outGain, "Output", { -24.f, 12.f }, 0.f, " dB");
    l.add (std::make_unique<AudioParameterBool> (pid (ID::bypass), "Bypass", false));
    return l;
}

SideFilterProcessor::SideFilterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "SIDEFILTER", createLayout())
{
}

bool SideFilterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo() || l.getMainInputChannelSet() != AudioChannelSet::stereo())
        return false;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == AudioChannelSet::stereo();
}

void SideFilterProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    det.assign ((size_t) block + 8, 0.f);
    for (auto& a : sv) for (auto& s : a) s.reset();
    hpState = 0; env = 0;
}

void SideFilterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto mainBuf = getBusBuffer (buffer, true, 0);
    const int total = mainBuf.getNumSamples();
    if (mainBuf.getNumChannels() < 2) return;
    auto* L = mainBuf.getWritePointer (0);
    auto* R = mainBuf.getWritePointer (1);

    const bool sender = P (ID::role) > 0.5f;
    const int ch = (int) P (ID::channel);
    float peakIn = 0;

    if (sender)
    {
        auto& bus = SideBus::get (ch);
        uint64_t w = bus.wpos.load (std::memory_order_relaxed);
        for (int i = 0; i < total; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            peakIn = jmax (peakIn, std::abs (m));
            bus.buf[(size_t) ((w + (uint64_t) i) % (uint64_t) SideBus::N)].store (m, std::memory_order_relaxed);
        }
        bus.lastWriteMs.store (Time::getMillisecondCounter(), std::memory_order_relaxed);
        bus.wpos.store (w + (uint64_t) total, std::memory_order_release);
        dispConnected = true;
        dispIn = jmax (peakIn, dispIn.load() * 0.85f);
        dispOut = dispIn.load();
        dispMod = 0.f;
        return; // Audio läuft unverändert durch
    }

    if (P (ID::bypass) > 0.5f)
    {
        dispMod = 0.f;
        return;
    }

    if ((int) det.size() < total) det.assign ((size_t) total + 8, 0.f);

    // Detektor-Signal bestimmen
    const int src = (int) P (ID::source);
    bool connected = true;
    const float scG = Decibels::decibelsToGain (P (ID::scGain));
    if (src == 1 && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        for (int i = 0; i < total; ++i)
        {
            float m = sc.getReadPointer (0)[i];
            if (sc.getNumChannels() > 1) m = 0.5f * (m + sc.getReadPointer (1)[i]);
            det[(size_t) i] = m * scG;
        }
    }
    else if (src == 2)
    {
        auto& bus = SideBus::get (ch);
        const uint64_t w = bus.wpos.load (std::memory_order_acquire);
        const uint32_t age = Time::getMillisecondCounter() - bus.lastWriteMs.load (std::memory_order_relaxed);
        connected = age < 600 && w >= (uint64_t) total;
        for (int i = 0; i < total; ++i)
        {
            float m = 0.f;
            if (connected)
                m = bus.buf[(size_t) ((w - (uint64_t) total + (uint64_t) i) % (uint64_t) SideBus::N)].load (std::memory_order_relaxed);
            det[(size_t) i] = m * scG;
        }
    }
    else
    {
        for (int i = 0; i < total; ++i)
            det[(size_t) i] = 0.5f * (L[i] + R[i]) * scG;
    }
    dispConnected = connected;

    const int type = (int) P (ID::type);
    const float cutoff = P (ID::cutoff), res = P (ID::res), drive = P (ID::drive);
    const float scAmt = P (ID::scAmt), duck = P (ID::duck), thr = P (ID::thr), curve = P (ID::curve);
    const float atkC = coefMs (P (ID::atk), sr), relC = coefMs (P (ID::rel), sr);
    const float hpC = 1.f - std::exp (-2.f * kPi * P (ID::detHpf) / (float) sr);
    const float mixP = P (ID::mix);
    const float outG = Decibels::decibelsToGain (P (ID::outGain));
    const float k = jmax (0.06f, 2.f - 1.94f * res);
    const float drv = 1.f + drive * 4.f, drvNorm = 1.f / (1.f + drive * 1.2f);
    const bool two = (type == 1 || type == 3);
    float lastMod = 0.f, lastCut = cutoff, outPk = 0.f;

    for (int i = 0; i < total; ++i)
    {
        // Detektor
        float x = det[(size_t) i];
        hpState += hpC * (x - hpState);
        x -= hpState;
        const float a = std::abs (x);
        env += (a - env) * (a > env ? atkC : relC);
        const float db = Decibels::gainToDecibels (env + 1e-6f, -120.f);
        const float t01 = jlimit (0.f, 1.f, (db - thr) / 18.f);
        const float mod = std::pow (t01, curve);
        lastMod = mod;

        const float fc = jlimit (20.f, 0.45f * (float) sr, cutoff * std::pow (2.f, scAmt * 5.f * mod));
        lastCut = fc;
        const float g = std::tan (kPi * fc / (float) sr);
        const float dry0 = L[i], dry1 = R[i];
        float outs[2];
        for (int c = 0; c < 2; ++c)
        {
            const float in = (c == 0 ? dry0 : dry1);
            const float v = drive > 0.001f ? std::tanh (in * drv) * drvNorm : in;
            float lp, bp, hp;
            sv[c][0].tick (v, g, k, lp, bp, hp);
            float y;
            switch (type)
            {
                case 0: case 1: y = lp; break;
                case 2: case 3: y = hp; break;
                case 4: y = bp * k; break;
                default: y = v - bp * k; break;   // Notch
            }
            if (two)
            {
                float l2, b2, h2;
                sv[c][1].tick (y, g, jmax (0.5f, k), l2, b2, h2);
                y = (type == 1) ? l2 : h2;
            }
            outs[c] = y;
        }
        const float dg = (1.f - duck * mod) * outG;
        const float o0 = (dry0 * (1.f - mixP) + outs[0] * mixP) * dg;
        const float o1 = (dry1 * (1.f - mixP) + outs[1] * mixP) * dg;
        L[i] = o0; R[i] = o1;
        peakIn = jmax (peakIn, std::abs (dry0), std::abs (dry1));
        outPk = jmax (outPk, std::abs (o0), std::abs (o1));
    }
    dispMod = lastMod;
    dispCut = lastCut;
    dispIn = jmax (peakIn, dispIn.load() * 0.85f);
    dispOut = jmax (outPk, dispOut.load() * 0.85f);
}

void SideFilterProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void SideFilterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* SideFilterProcessor::createEditor() { return new SideFilterEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SideFilterProcessor(); }
