#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <array>

namespace ID
{
    constexpr auto role = "role", channel = "channel", source = "source", type = "type", cutoff = "cutoff", res = "res",
                   drive = "drive", scAmt = "scAmt", duck = "duck", scGain = "scGain", thr = "thr", atk = "atk", rel = "rel",
                   curve = "curve", detHpf = "detHpf", mix = "mix", outGain = "outGain", bypass = "bypass";
}

// Gemeinsamer Audio-Puffer zwischen Plugin-Instanzen (gleicher Prozess, z. B. FL Studio)
struct SideBus
{
    static constexpr int N = 16384;
    std::array<std::atomic<float>, N> buf {};
    std::atomic<uint64_t> wpos { 0 };
    std::atomic<uint32_t> lastWriteMs { 0 };
    static SideBus& get (int ch);
};

class SideFilterProcessor : public juce::AudioProcessor
{
public:
    SideFilterProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SideFilter"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Anzeige
    std::atomic<float> dispMod { 0.f }, dispCut { 800.f }, dispIn { 0.f }, dispOut { 0.f };
    std::atomic<bool> dispConnected { false };

private:
    struct Svf
    {
        float ic1 = 0, ic2 = 0;
        void reset() { ic1 = ic2 = 0; }
        inline void tick (float v0, float g, float k, float& lp, float& bp, float& hp)
        {
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
            lp = v2; bp = v1; hp = v0 - k * v1 - v2;
        }
    };
    double sr = 44100.0;
    Svf sv[2][2];           // [Kanal][Stufe]
    float hpState = 0, env = 0;
    uint64_t scBlockCounter = 0;
    std::vector<float> det;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SideFilterProcessor)
};
