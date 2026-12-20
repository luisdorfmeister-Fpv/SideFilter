#include "PluginEditor.h"
#include <complex>
#include <set>

using namespace juce;

namespace
{
    void drawSection (Graphics& g, Rectangle<int> r, const String& title)
    {
        auto f = r.toFloat();
        g.setColour (Neon::section); g.fillRoundedRectangle (f, 10.f);
        g.setColour (Colour (0xff3d6a91)); g.drawRoundedRectangle (f.reduced (0.5f), 10.f, 1.f);
        g.setFont (Neon::font (12.f, true)); g.setColour (Neon::navy);
        g.drawText (title, f.getX() + 14.f, f.getY() + 6.f, 200.f, 20.f, Justification::centredLeft);
    }
}

struct SideFilterEditor::Display : public Component
{
    explicit Display (SideFilterProcessor& p) : proc (p) { hist.assign (260, 0.f); }
    void push() { hist[(size_t) pos] = proc.dispMod.load(); pos = (pos + 1) % (int) hist.size(); repaint(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Neon::dark); g.fillRoundedRectangle (r, 10.f);
        auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        const bool sender = P (ID::role) > 0.5f;
        auto curveArea = r.reduced (12.f, 14.f).withTrimmedBottom (r.getHeight() * 0.3f);
        auto scopeArea = r.reduced (12.f, 8.f).withTop (curveArea.getBottom() + 14.f);
        auto fx = [&] (float hz) { return curveArea.getX() + curveArea.getWidth() * std::log (hz / 20.f) / std::log (1000.f); };
        g.setColour (Neon::line.withAlpha (0.7f));
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
            g.drawVerticalLine ((int) fx (f), curveArea.getY(), curveArea.getBottom());
        g.setColour (Neon::dim); g.setFont (Neon::font (9.f, true));
        for (auto f : { 100.f, 1000.f, 10000.f })
            g.drawText (f >= 1000.f ? String ((int) (f / 1000)) + "k" : String ((int) f), (int) fx (f) + 3, (int) curveArea.getBottom() - 12, 30, 12, Justification::left);

        if (sender)
        {
            g.setColour (Neon::text); g.setFont (Neon::font (18.f, true));
            g.drawText ("SENDER  -  KANAL " + String ((int) P (ID::channel)), curveArea, Justification::centred);
            g.setColour (Neon::dim); g.setFont (Neon::font (12.f));
            g.drawText ("Dieses Signal wird an den Empfänger-Kanal geschickt. Der Ton läuft unverändert weiter.",
                        curveArea.translated (0.f, 28.f), Justification::centred);
        }
        else
        {
            const float cutoff = P (ID::cutoff), amt = P (ID::scAmt);
            const float cur = jlimit (20.f, 20000.f, proc.dispCut.load());
            const float far = jlimit (20.f, 20000.f, cutoff * std::pow (2.f, amt * 5.f));
            g.setColour (Neon::violet.withAlpha (0.16f));
            g.fillRect (Rectangle<float> (fx (jmin (cutoff, far)), curveArea.getY(), std::abs (fx (far) - fx (cutoff)), curveArea.getHeight()));
            const float k = jmax (0.06f, 2.f - 1.94f * P (ID::res));
            const int type = (int) P (ID::type);
            const bool two = type == 1 || type == 3;
            auto curveFor = [&] (float fc, Colour c, float thick)
            {
                Path p;
                for (int i = 0; i <= 240; ++i)
                {
                    const float hz = 20.f * std::pow (1000.f, (float) i / 240.f), x = hz / fc;
                    std::complex<float> den (1.f - x * x, k * x), h;
                    if (type <= 1) h = 1.f / den;
                    else if (type <= 3) h = std::complex<float> (x * x, 0.f) / den;
                    else if (type == 4) h = std::complex<float> (0.f, k * x) / den;
                    else h = std::complex<float> (1.f - x * x, 0.f) / den;
                    float m = std::abs (h); if (two) m *= m;
                    const float db = jlimit (-36.f, 20.f, 20.f * std::log10 (jmax (1e-4f, m)));
                    const float y = curveArea.getY() + curveArea.getHeight() * (1.f - (db + 36.f) / 56.f);
                    const float xx = curveArea.getX() + curveArea.getWidth() * (float) i / 240.f;
                    if (i == 0) p.startNewSubPath (xx, y); else p.lineTo (xx, y);
                }
                g.setColour (c); g.strokePath (p, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
            };
            curveFor (cutoff, Colours::white.withAlpha (0.25f), 1.5f);
            curveFor (cur, Colours::white.withAlpha (0.95f), 2.6f);
            g.setColour (Neon::cyan);
            g.fillEllipse (fx (cur) - 5.f, curveArea.getY() + curveArea.getHeight() * (1.f - 36.f / 56.f) - 5.f, 10.f, 10.f);
            g.setColour (Neon::dim); g.setFont (Neon::font (11.f, true));
            g.drawText (String ((int) cur) + " Hz", curveArea.reduced (4.f), Justification::topLeft);
        }

        // Sidechain-Verlauf
        g.setColour (Neon::line.withAlpha (0.6f)); g.drawRoundedRectangle (scopeArea, 5.f, 1.f);
        Path p; const int n = (int) hist.size();
        for (int i = 0; i < n; ++i)
        {
            const float v = hist[(size_t) ((pos + i) % n)];
            const float x = scopeArea.getX() + 2.f + (scopeArea.getWidth() - 4.f) * (float) i / (float) (n - 1);
            const float y = scopeArea.getBottom() - 3.f - v * (scopeArea.getHeight() - 6.f);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        Path fill (p); fill.lineTo (scopeArea.getRight() - 2.f, scopeArea.getBottom() - 3.f); fill.lineTo (scopeArea.getX() + 2.f, scopeArea.getBottom() - 3.f); fill.closeSubPath();
        g.setGradientFill (ColourGradient (Neon::cyan.withAlpha (0.3f), 0.f, scopeArea.getY(), Neon::violet.withAlpha (0.02f), 0.f, scopeArea.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Colours::white.withAlpha (0.9f)); g.strokePath (p, PathStrokeType (1.8f));
        g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
        g.drawText ("SIDECHAIN", scopeArea.reduced (6.f, 3.f), Justification::topLeft);
    }
    SideFilterProcessor& proc;
    std::vector<float> hist;
    int pos = 0;
};

//==============================================================================
void SideFilterEditor::knob (const char* id, const String& label, bool bipolar)
{
    auto& it = knobs[id];
    it.k = std::make_unique<NeonKnob>();
    it.l = std::make_unique<Label> ("", label);
    it.l->setJustificationType (Justification::centred);
    it.l->setFont (Neon::font (10.f, true));
    it.l->setColour (Label::textColourId, Neon::navy);
    it.l->setInterceptsMouseClicks (false, false);
    if (bipolar) it.k->getProperties().set ("bipolar", true);
    addAndMakeVisible (*it.k); addAndMakeVisible (*it.l);
    it.a = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *it.k);
    auto* rp = proc.apvts.getParameter (id);
    it.k->textFromValueFunction = [rp] (double v)
    {
        auto t = rp->getText (rp->convertTo0to1 ((float) v), 8);
        if (t.containsChar ('.'))
        {
            const double a = std::abs (v);
            t = String (v, a >= 100.0 ? 0 : (a >= 10.0 ? 1 : 2));
        }
        return t + rp->getLabel();
    };
    it.k->valueFromTextFunction = [rp] (const String& t) { return (double) rp->convertFrom0to1 (rp->getValueForText (t)); };
    it.k->updateText();
    it.k->setDoubleClickReturnValue (true, rp->convertFrom0to1 (rp->getDefaultValue()));
    hostTargets.emplace_back (it.k.get(), String (id));
    it.k->addMouseListener (this, true);
}

void SideFilterEditor::put (const char* id, int cx, int y, int size)
{
    auto it = knobs.find (id);
    if (it == knobs.end()) return;
    it->second.k->setBounds (cx - size / 2 - 8, y, size + 16, size + 18);
    it->second.l->setBounds (cx - 40, y + size + 18, 80, 14);
}

SideFilterEditor::SideFilterEditor (SideFilterProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    display = std::make_unique<Display> (p);
    addAndMakeVisible (*display);
    auto param = [&] (const char* id) -> RangedAudioParameter& { return *p.apvts.getParameter (id); };
    rowRole   = std::make_unique<ChoiceRow> (param (ID::role), StringArray { "FILTER", "SEND" }, Neon::violet);
    rowSource = std::make_unique<ChoiceRow> (param (ID::source), StringArray { "INTERN", "HOST", "KANAL" });
    rowType   = std::make_unique<ChoiceRow> (param (ID::type), StringArray { "LP 12", "LP 24", "HP 12", "HP 24", "BAND", "NOTCH" });
    addAndMakeVisible (*rowRole); addAndMakeVisible (*rowSource); addAndMakeVisible (*rowType);

    btnBypass.setClickingTogglesState (true); addAndMakeVisible (btnBypass);
    aBypass = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::bypass, btnBypass);
    for (int i = 1; i <= 8; ++i) chBox.addItem ("Kanal " + String (i), i);
    addAndMakeVisible (chBox);
    aCh = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ID::channel, chBox);
    chLabel.setText ("SIDECHAIN-KANAL", dontSendNotification);
    chLabel.setFont (Neon::font (10.f, true)); chLabel.setColour (Label::textColourId, Neon::dim);
    addAndMakeVisible (chLabel);
    infoLabel.setFont (Neon::font (11.f, true)); infoLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (infoLabel);

    knob (ID::cutoff, "CUTOFF"); knob (ID::res, "RESONANZ"); knob (ID::drive, "DRIVE");
    knob (ID::scAmt, "FILTER AMOUNT", true); knob (ID::duck, "DUCK");
    knob (ID::scGain, "SC GAIN", true); knob (ID::thr, "THRESHOLD"); knob (ID::atk, "ATTACK");
    knob (ID::rel, "RELEASE"); knob (ID::curve, "CURVE"); knob (ID::detHpf, "DET. HPF");
    knob (ID::mix, "MIX"); knob (ID::outGain, "OUTPUT", true);
    for (auto* c : std::initializer_list<Component*> { rowRole.get(), rowSource.get(), rowType.get(), &btnBypass, &chBox })
    { hostTargets.emplace_back (c, String()); }
    hostTargets[hostTargets.size() - 5].second = ID::role;
    hostTargets[hostTargets.size() - 4].second = ID::source;
    hostTargets[hostTargets.size() - 3].second = ID::type;
    hostTargets[hostTargets.size() - 2].second = ID::bypass;
    hostTargets[hostTargets.size() - 1].second = ID::channel;
    for (size_t i = hostTargets.size() - 5; i < hostTargets.size(); ++i) hostTargets[i].first->addMouseListener (this, true);

    refreshRole();
    setSize (900, 540);
    startTimerHz (30);
}

SideFilterEditor::~SideFilterEditor() { stopTimer(); setLookAndFeel (nullptr); }

void SideFilterEditor::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || e.eventComponent == this) return;
    for (auto& [comp, id] : hostTargets)
    {
        if (comp != e.eventComponent && ! comp->isParentOf (e.eventComponent)) continue;
        if (auto* ctx = getHostContext())
            if (auto* param = proc.apvts.getParameter (id))
                if (auto menu = ctx->getContextMenuForParameter (param))
                    menu->showNativeMenu (e.getEventRelativeTo (this).getPosition());
        return;
    }
}

void SideFilterEditor::refreshRole()
{
    sender = proc.apvts.getRawParameterValue (ID::role)->load() > 0.5f;
    const std::set<String> always { ID::mix, ID::outGain };
    for (auto& kv : knobs)
    {
        const bool on = ! sender;
        kv.second.k->setEnabled (on); kv.second.l->setEnabled (on);
        kv.second.k->setAlpha (on ? 1.f : 0.3f); kv.second.l->setAlpha (on ? 1.f : 0.3f);
    }
    rowSource->setEnabled (! sender); rowSource->setAlpha (sender ? 0.3f : 1.f);
    rowType->setEnabled (! sender); rowType->setAlpha (sender ? 0.3f : 1.f);
    btnBypass.setEnabled (! sender); btnBypass.setAlpha (sender ? 0.3f : 1.f);
    repaint();
}

void SideFilterEditor::timerCallback()
{
    display->push();
    const bool s = proc.apvts.getRawParameterValue (ID::role)->load() > 0.5f;
    if (s != sender) refreshRole();
    const bool c = proc.dispConnected.load();
    const int src = (int) proc.apvts.getRawParameterValue (ID::source)->load();
    if (c != connected) connected = c;
    String txt; Colour col = Neon::dim;
    if (sender) { txt = "SENDET AUF KANAL " + String ((int) proc.apvts.getRawParameterValue (ID::channel)->load()); col = Neon::text; }
    else if (src == 2) { txt = connected ? "VERBUNDEN MIT KANAL " + String ((int) proc.apvts.getRawParameterValue (ID::channel)->load()) : "KEIN SENDER AUF KANAL " + String ((int) proc.apvts.getRawParameterValue (ID::channel)->load()); col = connected ? Neon::text : Neon::danger; }
    else txt = src == 1 ? "HOST-SIDECHAIN" : "INTERNES SIGNAL";
    infoLabel.setText (txt, dontSendNotification);
    infoLabel.setColour (Label::textColourId, col);
    repaint (0, 0, getWidth(), 48);
}

void SideFilterEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff6fa3cf), 0.f, 0.f, Colour (0xff4d7da7), 0.f, (float) getHeight(), false));
    g.fillAll();
    g.setColour (Neon::panel); g.fillRect (0, 0, getWidth(), 48);
    g.setColour (Neon::line); g.drawHorizontalLine (48, 0.f, (float) getWidth());
    g.setColour (Colours::white); g.setFont (Neon::font (22.f, true));
    g.drawText ("SIDEFILTER", 16, 0, 200, 48, Justification::centredLeft);
    g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
    g.drawText ("FILTER MIT SIDECHAIN", 16, 31, 200, 14, Justification::centredLeft);
    const float inL = jlimit (0.f, 1.f, proc.dispIn.load()), outL = jlimit (0.f, 1.f, proc.dispOut.load());
    const int mx = getWidth() - 70;
    g.setColour (Neon::panel2); g.fillRoundedRectangle ((float) mx, 14.f, 50.f, 6.f, 3.f); g.fillRoundedRectangle ((float) mx, 26.f, 50.f, 6.f, 3.f);
    g.setColour (Neon::cyan); g.fillRoundedRectangle ((float) mx, 14.f, 50.f * inL, 6.f, 3.f);
    g.setColour (Neon::violet); g.fillRoundedRectangle ((float) mx, 26.f, 50.f * outL, 6.f, 3.f);
    drawSection (g, secFilter, "FILTER");
    drawSection (g, secSc, "SIDECHAIN");
    drawSection (g, secOut, "AUSGANG");
}

void SideFilterEditor::resized()
{
    const int m = 16, gap = 12;
    rowRole->setBounds (230, 12, 150, 24);
    rowSource->setBounds (400, 12, 170, 24);
    chLabel.setBounds (590, 4, 120, 12);
    chBox.setBounds (590, 17, 100, 26);
    btnBypass.setBounds (710, 12, 80, 24);

    secDisp = { m, 58, getWidth() - 2 * m, 250 };
    display->setBounds (secDisp);
    infoLabel.setBounds (secDisp.getRight() - 370, secDisp.getY() + 6, 360, 18);
    infoLabel.toFront (false);
    const int by = secDisp.getBottom() + gap, bh = getHeight() - by - m;
    secFilter = { m, by, 330, bh };
    secSc     = { m + 330 + gap, by, 360, bh };
    secOut    = { m + 330 + gap + 360 + gap, by, getWidth() - m - (m + 330 + gap + 360 + gap), bh };

    rowType->setBounds (secFilter.getX() + 90, secFilter.getY() + 5, 230, 22);
    put (ID::cutoff, secFilter.getX() + 60, by + 38, 56);
    put (ID::res, secFilter.getCentreX() + 5, by + 38, 56);
    put (ID::drive, secFilter.getRight() - 60, by + 38, 56);

    put (ID::scAmt, secSc.getX() + 50, by + 34, 50);
    put (ID::duck, secSc.getX() + 120, by + 34, 50);
    put (ID::scGain, secSc.getX() + 190, by + 34, 40);
    put (ID::thr, secSc.getX() + 245, by + 34, 40);
    put (ID::detHpf, secSc.getX() + 300, by + 34, 40);
    put (ID::atk, secSc.getX() + 80, by + 120, 40);
    put (ID::rel, secSc.getX() + 180, by + 120, 40);
    put (ID::curve, secSc.getX() + 280, by + 120, 40);

    put (ID::mix, secOut.getX() + 45, by + 38, 50);
    put (ID::outGain, secOut.getRight() - 45, by + 38, 50);
}
