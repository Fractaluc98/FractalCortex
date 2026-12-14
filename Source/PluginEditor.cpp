#include "PluginEditor.h"

using namespace ui;
static constexpr int kBaseW = 1120, kBaseH = 700;

juce::Font ui::mono (float h, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}
juce::Font ui::sans (float h, bool bold)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

static void drawSpaced (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Font f, float kern,
                        juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f.withExtraKerningFactor (kern));
    g.drawText (s, r, j, false);
}

static void drawRivet (juce::Graphics& g, float cx, float cy)
{
    juce::ColourGradient gr (col::titanHi, cx - 1.5f, cy - 1.5f, col::titanLo, cx + 2.f, cy + 2.f, true);
    g.setGradientFill (gr);
    g.fillEllipse (cx - 3.f, cy - 3.f, 6.f, 6.f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cx - 3.f, cy - 3.f, 6.f, 6.f, 0.8f);
}

static void drawPlate (juce::Graphics& g, juce::Rectangle<int> ri, const juce::String& title, juce::Colour accent)
{
    auto r = ri.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0, 3), 6.f);
    juce::ColourGradient gr (col::plateTop.withAlpha (0.94f), r.getX(), r.getY(), col::plateBot.withAlpha (0.96f), r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 6.f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
    g.setColour (col::titanHi.withAlpha (0.18f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 6, r.getRight() - 6);
    for (auto p : { r.getTopLeft() + juce::Point<float> (8, 8), r.getTopRight() + juce::Point<float> (-8, 8),
                    r.getBottomLeft() + juce::Point<float> (8, -8), r.getBottomRight() + juce::Point<float> (-8, -8) })
        drawRivet (g, p.x, p.y);
    if (title.isNotEmpty())
    {
        g.setColour (accent);
        g.fillRect (r.getX() + 18, r.getY() + 12, 3.f, 11.f);
        g.setColour (accent.brighter (0.2f));
        drawSpaced (g, title, { r.getX() + 26, r.getY() + 8, 300, 18 }, mono (11.f, true), 0.25f);
    }
}

// ============================================================ LookAndFeel
CortexLookAndFeel::CortexLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, col::plateBot);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::rust);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::copper);
    setColour (juce::AlertWindow::backgroundColourId, col::plateTop);
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::edge);
    setColour (juce::TextEditor::backgroundColourId, col::bg);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::edge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::copper);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

void CortexLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const bool bipolar = (bool) s.getProperties()["bipolar"];
    const bool verdi = (bool) s.getProperties()["verdi"];
    const auto accent = verdi ? col::verdigris : col::copper;
    const auto accentHi = verdi ? col::verdiHi : col::copperHi;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const float size = std::min (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (size, size);
    const auto c = r.getCentre();
    const float rad = size * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const float alpha = s.isEnabled() ? 1.f : 0.35f;

    // scale ticks
    g.setColour (col::titanMid.withAlpha (0.45f * alpha));
    for (int t = 0; t <= 10; ++t)
    {
        const float a = a0 + (a1 - a0) * (float) t / 10.f;
        const auto p1 = c.getPointOnCircumference (rad - 0.5f, a), p2 = c.getPointOnCircumference (rad - 3.5f, a);
        g.drawLine ({ p1, p2 }, t % 5 == 0 ? 1.4f : 0.8f);
    }
    // track
    const float tr = rad - 6.f;
    juce::Path track; track.addCentredArc (c.x, c.y, tr, tr, 0, a0, a1, true);
    g.setColour (juce::Colours::black.withAlpha (0.7f * alpha));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // value arc
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    juce::Path arc; arc.addCentredArc (c.x, c.y, tr, tr, 0, std::min (from, ang), std::max (from, ang), true);
    g.setColour (accent.withAlpha (0.35f * alpha));
    g.strokePath (arc, juce::PathStrokeType (6.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accentHi.withAlpha (alpha));
    g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // titanium body
    const float br = rad - 11.f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - br, c.y - br + 2.5f, br * 2, br * 2);
    juce::ColourGradient body (col::titanHi.withAlpha (alpha), c.x - br * 0.6f, c.y - br * 0.8f, col::titanLo.withAlpha (alpha), c.x + br * 0.6f, c.y + br, false);
    body.addColour (0.45, col::titanMid.withAlpha (alpha));
    g.setGradientFill (body);
    g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
    // brushed rings
    for (float k = 0.25f; k < 0.95f; k += 0.12f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawEllipse (c.x - br * k, c.y - br * k, br * 2 * k, br * 2 * k, 0.7f);
    }
    // cap
    const float cr = br * 0.62f;
    juce::ColourGradient cap (col::titanLo.brighter (0.3f), c.x, c.y - cr, col::plateBot, c.x, c.y + cr, false);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
    g.setColour (col::titanHi.withAlpha (0.25f));
    g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 0.8f);
    // pointer
    const auto p1 = c.getPointOnCircumference (cr * 0.25f, ang), p2 = c.getPointOnCircumference (br - 1.5f, ang);
    g.setColour (accentHi.withAlpha (alpha));
    g.drawLine ({ p1, p2 }, 2.2f);
}

void CortexLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                          juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre ((float) w, 10.f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 3.f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r, 3.f, 1.f);
    auto fill = r.reduced (1.5f).withRight (pos);
    const bool verdi = (bool) s.getProperties()["verdi"];
    juce::ColourGradient gr (verdi ? col::verdigris.darker (0.4f) : col::rust, fill.getX(), 0, verdi ? col::verdiHi : col::copperHi, fill.getRight(), 0, false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (fill, 2.f);
}

void CortexLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    juce::ColourGradient gr (on ? col::copper : col::titanLo.brighter (0.15f), 0, r.getY(), on ? col::rust : col::plateBot, 0, r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 3.f);
    if (on)
    {
        g.setColour (col::copperHi.withAlpha (0.25f));
        g.drawRoundedRectangle (r.expanded (1.f), 4.f, 2.f);
    }
    g.setColour (over ? col::titanHi.withAlpha (0.7f) : col::edge);
    g.drawRoundedRectangle (r, 3.f, 1.f);
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r, 3.f); }
}

void CortexLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? juce::Colours::white : col::text.withAlpha (b.isEnabled() ? 1.f : 0.35f));
    drawSpaced (g, b.getButtonText(), b.getLocalBounds().toFloat(), mono (11.f, true), 0.12f, juce::Justification::centred);
}

void CortexLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 3.f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r, 3.f, 1.f);
    juce::Path arrow;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (col::copper);
    g.fillPath (arrow);
}

void CortexLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void CortexLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::plateBot);
    g.setColour (col::edge);
    g.drawRect (0, 0, w, h);
}

// ============================================================ Knob / Combo
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& n, bool bipolar, bool verdi) : name (n)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.getProperties().set ("verdi", verdi);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.onValueChange = [this] { repaint(); };
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::label);
    drawSpaced (g, name.toUpperCase(), r.removeFromTop (14), mono (9.5f, true), 0.2f, juce::Justification::centred);
    g.setColour (slider.isEnabled() ? col::text : col::label);
    drawSpaced (g, slider.getTextFromValue (slider.getValue()), r.removeFromBottom (16), mono (11.f), 0.02f, juce::Justification::centred);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14); r.removeFromBottom (16);
    slider.setBounds (r);
}

LabeledCombo::LabeledCombo (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& n) : name (n)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
        box.addItemList (p->choices, 1);
    addAndMakeVisible (box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, box);
}

void LabeledCombo::paint (juce::Graphics& g)
{
    if (name.isEmpty()) return;
    g.setColour (col::label);
    drawSpaced (g, name.toUpperCase(), getLocalBounds().removeFromTop (13).toFloat(), mono (9.5f, true), 0.2f, juce::Justification::centred);
}

void LabeledCombo::resized()
{
    auto r = getLocalBounds();
    if (name.isNotEmpty()) r.removeFromTop (14);
    box.setBounds (r);
}

// ============================================================ WebView
juce::Point<float> WebView::nodePos (int i) const
{
    // left web cells on the left arc, right web cells on the right arc
    static const float angDeg[cortex::kCells] = { -112.f, -158.f, 158.f, 112.f, -68.f, -22.f, 22.f, 68.f };
    auto r = getLocalBounds().toFloat().reduced (40.f, 30.f);
    const auto c = r.getCentre();
    const float a = juce::degreesToRadians (angDeg[i]);
    return { c.x + std::cos (a) * r.getWidth() * 0.47f, c.y + std::sin (a) * r.getHeight() * 0.47f };
}

void WebView::tick()
{
    for (int i = 0; i < cortex::kCells; ++i)
    {
        const auto f = proc.engine.fireFlashCounter[i].load();
        if (f != lastFlash[i]) { lastFlash[i] = f; flash[i] = 1.f; }
        flash[i] *= 0.86f;
    }
    phase += 0.02f;
    repaint();
}

void WebView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (bounds, 4.f);
    // faint grid
    g.setColour (col::titanMid.withAlpha (0.05f));
    for (float x = bounds.getX(); x < bounds.getRight(); x += 16.f) g.drawVerticalLine ((int) x, bounds.getY(), bounds.getBottom());
    for (float y = bounds.getY(); y < bounds.getBottom(); y += 16.f) g.drawHorizontalLine ((int) y, bounds.getX(), bounds.getRight());

    auto& s = proc.apvts;
    auto v = [&] (const char* id) { return s.getRawParameterValue (id)->load(); };
    const float webV = v ("web"), skew = v ("skew"), couple = v ("couple"), focus = v ("focus");
    const float webL = juce::jlimit (0.f, 1.f, webV + skew * 0.35f), webR = juce::jlimit (0.f, 1.f, webV - skew * 0.35f);
    const auto M = cortex::buildWebMatrix (webL, webR, couple);

    float f[cortex::kCells], lvl[cortex::kCells];
    for (int i = 0; i < cortex::kCells; ++i) { f[i] = proc.engine.fValue[i].load(); lvl[i] = proc.engine.cellLevel[i].load(); }

    const auto centre = bounds.getCentre();
    // connections
    for (int i = 0; i < cortex::kCells; ++i)
        for (int j = i + 1; j < cortex::kCells; ++j)
        {
            const float w = std::max (std::abs (M[(size_t) i][(size_t) j]), std::abs (M[(size_t) j][(size_t) i]));
            if (w < 0.02f) continue;
            const auto a = nodePos (i), b = nodePos (j);
            const float act = std::max (f[i], f[j]);
            const bool sameSide = (i < 4) == (j < 4);
            const auto c1 = sameSide ? (i < 4 ? col::copper : col::verdigris) : col::titanHi;
            juce::Path p;
            const auto mid = (a + b) * 0.5f + (centre - (a + b) * 0.5f) * 0.18f;
            p.startNewSubPath (a); p.quadraticTo (mid, b);
            g.setColour (c1.withAlpha (juce::jlimit (0.04f, 0.9f, w * 0.55f + act * 0.4f)));
            g.strokePath (p, juce::PathStrokeType (0.6f + w * 2.2f + act * 1.2f));
            // travelling spark
            if (w > 0.25f)
            {
                const float tpos = std::fmod (phase * (0.5f + w) + (float) (i * 3 + j) * 0.13f, 1.f);
                juce::Point<float> sp = a + (b - a) * tpos;
                g.setColour (c1.withAlpha (0.25f + act * 0.6f));
                g.fillEllipse (sp.x - 1.6f, sp.y - 1.6f, 3.2f, 3.2f);
            }
        }
    // input node + send lines
    g.setColour (col::titanMid.withAlpha (0.5f));
    for (int i = 0; i < cortex::kCells; ++i)
    {
        const float send = 1.f + (f[i] - 1.f) * focus;
        g.setColour (col::titanHi.withAlpha (0.05f + 0.3f * send));
        g.drawLine ({ centre, nodePos (i) }, 0.6f + send);
    }
    {
        juce::ColourGradient gr (col::titanHi, centre.x - 6, centre.y - 6, col::titanLo, centre.x + 8, centre.y + 8, true);
        g.setGradientFill (gr);
        g.fillEllipse (centre.x - 11, centre.y - 11, 22, 22);
        g.setColour (col::label);
        drawSpaced (g, "INPUT", { centre.x - 30, centre.y + 13, 60, 12 }, mono (8.5f), 0.2f, juce::Justification::centred);
    }

    // nodes
    const double bpm = proc.getBpm();
    double sizeMs = v ("sizeSync") > 0.5f ? cortex::kNoteBeats[(int) v ("sizeNote")] * 60000.0 / std::max (20.0, bpm) : v ("size");
    for (int i = 0; i < cortex::kCells; ++i)
    {
        const auto p = nodePos (i);
        const bool left = i < 4;
        const auto acc = left ? col::copper : col::verdigris;
        const auto accHi = left ? col::copperHi : col::verdiHi;
        const float act = std::max (f[i], flash[i]);
        // glow
        if (act > 0.02f)
        {
            juce::ColourGradient glow (accHi.withAlpha (0.55f * act), p.x, p.y, accHi.withAlpha (0.f), p.x + 34.f, p.y, true);
            g.setGradientFill (glow);
            g.fillEllipse (p.x - 34, p.y - 34, 68, 68);
        }
        // self feedback ring (diagonal of the matrix)
        const float self = std::abs (M[(size_t) i][(size_t) i]);
        g.setColour (acc.withAlpha (0.25f + self * 0.6f));
        g.drawEllipse (p.x - 19, p.y - 19, 38, 38, 0.8f + self * 2.f);
        // body: titanium disc
        juce::ColourGradient body (col::titanHi, p.x - 6, p.y - 8, col::titanLo, p.x + 8, p.y + 12, false);
        g.setGradientFill (body);
        g.fillEllipse (p.x - 13, p.y - 13, 26, 26);
        // core: level
        const float lv = juce::jlimit (0.f, 1.f, std::sqrt (lvl[i]) * 1.4f);
        g.setColour (acc.interpolatedWith (accHi, act).withAlpha (0.35f + 0.65f * std::max (lv, act)));
        const float cr = 5.f + 4.f * std::max (lv, act);
        g.fillEllipse (p.x - cr, p.y - cr, cr * 2, cr * 2);
        // label
        const double ms = sizeMs * (double) cortex::cellTimeRatio (i, left ? webL : webR) * (left ? 1.0 + 0.3 * skew : 1.0 - 0.3 * skew);
        g.setColour (col::label);
        const juce::String txt = "C" + juce::String (i + 1) + "  " + (ms >= 1000.0 ? juce::String (ms / 1000.0, 2) + "s" : juce::String ((int) std::round (ms)) + "ms");
        const float lx = left ? p.x - 96.f : p.x + 22.f;
        drawSpaced (g, txt, { lx, p.y - 6, 74, 12 }, mono (9.f), 0.05f, left ? juce::Justification::centredRight : juce::Justification::centredLeft);
    }

    // caption
    const juce::String region = webV < 0.34f ? "ISOLATED" : webV < 0.67f ? "ECHO RING" : "ENTANGLED ROOM";
    static const char* trig[] = { "FIRED BY INPUT", "FIRED BY CLOCK", "FIRED BY INPUT + CLOCK", "FIRED BY HAND" };
    const int ti = juce::jlimit (0, 3, (int) v ("trigger"));
    g.setColour (col::label);
    drawSpaced (g, region + "  /  " + ((int) v ("mode") == cortex::ModeCycle ? juce::String ("FREE CYCLE") : juce::String (trig[ti])),
                bounds.reduced (10, 6).removeFromTop (14), mono (9.f), 0.15f);
    drawSpaced (g, "LEFT WEB", bounds.reduced (10, 6).removeFromBottom (14), mono (9.f), 0.2f);
    drawSpaced (g, "RIGHT WEB  /  COUPLED " + juce::String ((int) std::round (couple * 100.f)) + " %", bounds.reduced (10, 6).removeFromBottom (14),
                mono (9.f), 0.2f, juce::Justification::centredRight);
}

void WebView::mouseDown (const juce::MouseEvent& e)
{
    int best = -1; float bd = 30.f;
    for (int i = 0; i < cortex::kCells; ++i)
    {
        const float d = e.position.getDistanceFrom (nodePos (i));
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) proc.engine.cellFireRequest.fetch_or (1u << best);
}

// ============================================================ FunctionLanes
void FunctionLanes::tick()
{
    for (int i = 0; i < cortex::kCells; ++i) hist[i][writePos] = proc.engine.fValue[i].load();
    writePos = (writePos + 1) % N;
    repaint();
}

void FunctionLanes::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, 4.f);
    const float laneH = r.getHeight() / cortex::kCells;
    const float x0 = r.getX() + 26.f, w = r.getWidth() - 32.f;
    for (int i = 0; i < cortex::kCells; ++i)
    {
        const float top = r.getY() + laneH * (float) i, bot = top + laneH - 3.f;
        const bool left = i < 4;
        const auto acc = left ? col::copper : col::verdigris, accHi = left ? col::copperHi : col::verdiHi;
        g.setColour (col::titanMid.withAlpha (0.12f));
        g.drawHorizontalLine ((int) bot + 1, x0, x0 + w);
        g.setColour (col::label);
        drawSpaced (g, "C" + juce::String (i + 1), { r.getX() + 4, top, 22, laneH }, mono (9.f), 0.05f);

        juce::Path line, fill;
        for (int k = 0; k < N; ++k)
        {
            const float val = hist[i][(writePos + k) % N];
            const float x = x0 + w * (float) k / (float) (N - 1);
            const float y = bot - val * (laneH - 7.f);
            if (k == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, bot); fill.lineTo (x, y); }
            else { line.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (x0 + w, bot); fill.closeSubPath();
        juce::ColourGradient gr (acc.withAlpha (0.35f), 0, top, acc.withAlpha (0.02f), 0, bot, false);
        g.setGradientFill (gr);
        g.fillPath (fill);
        g.setColour (accHi);
        g.strokePath (line, juce::PathStrokeType (1.3f));
    }
}

void FunctionLanes::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, cortex::kCells - 1, (int) (e.position.y / ((float) getHeight() / cortex::kCells)));
    proc.engine.cellFireRequest.fetch_or (1u << i);
}

// ============================================================ Editor
FractalCortexEditor::FractalCortexEditor (FractalCortexProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      modeBox (p.apvts, "mode", ""), triggerBox (p.apvts, "trigger", "Trigger"), clockBox (p.apvts, "clockNote", "Clock"),
      sizeNoteBox (p.apvts, "sizeNote", ""), shapeBox (p.apvts, "shape", "Shape"),
      kWeb (p.apvts, "web", "Web", false), kSize (p.apvts, "size", "Size", false), kDecay (p.apvts, "decay", "Decay", false),
      kDiffuse (p.apvts, "diffuse", "Diffuse", false), kColor (p.apvts, "color", "Color", true),
      kCouple (p.apvts, "couple", "Couple", false, true), kSkew (p.apvts, "skew", "Skew", true, true),
      kRise (p.apvts, "rise", "Rise", false), kFall (p.apvts, "fall", "Fall", false), kCurve (p.apvts, "curve", "Curve", true),
      kStrength (p.apvts, "strength", "Strength", false), kSpread (p.apvts, "spread", "Spread", true), kSpan (p.apvts, "span", "Span", false),
      kFocus (p.apvts, "focus", "Focus", false, true), kBloom (p.apvts, "bloom", "Bloom", true, true), kBend (p.apvts, "bend", "Bend", true, true),
      kOsc (p.apvts, "osc", "Osc", false, true), kRate (p.apvts, "rate", "Rate", false, true),
      kMix (p.apvts, "mix", "Mix", false), kOut (p.apvts, "output", "Output", true)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    buildBackground();

    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &presetBox, &prevBtn, &nextBtn, &saveBtn, &deleteBtn, &folderBtn, &undoBtn, &web, &lanes, &freezeBtn, &randomBtn, &mutateBtn,
             &fireBtn, &resetBtn, &thruBtn, &syncBtn, &senseSlider, &modeBox, &triggerBox, &clockBox, &sizeNoteBox, &shapeBox,
             &kWeb, &kSize, &kDecay, &kDiffuse, &kColor, &kCouple, &kSkew, &kRise, &kFall, &kCurve, &kStrength, &kSpread, &kSpan,
             &kFocus, &kBloom, &kBend, &kOsc, &kRate, &kMix, &kOut, &swellSlider })
        content.addAndMakeVisible (c);

    for (auto* b : { &freezeBtn, &thruBtn, &syncBtn }) b->setClickingTogglesState (true);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "freeze", freezeBtn);
    thruAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "thru", thruBtn);
    syncAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "sizeSync", syncBtn);

    for (auto* s : { &senseSlider, &swellSlider })
    {
        s->setSliderStyle (juce::Slider::LinearBar);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    }
    swellSlider.getProperties().set ("verdi", true);
    senseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "sense", senseSlider);
    swellAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "swell", swellSlider);
    senseSlider.onValueChange = [this] { content.repaint(); };
    swellSlider.onValueChange = [this] { content.repaint(); };

    fireBtn.onClick   = [this] { proc.engine.triggerRequest = true; };
    resetBtn.onClick  = [this] { proc.engine.resetRequest = true; };
    randomBtn.onClick = [this] { proc.randomizeFunctions(); proc.currentPresetName = proc.currentPresetName.upToFirstOccurrenceOf (" *", false, false) + " *"; refreshPresetBox(); };
    mutateBtn.onClick = [this] { proc.mutateFunctions(); proc.currentPresetName = proc.currentPresetName.upToFirstOccurrenceOf (" *", false, false) + " *"; refreshPresetBox(); };
    undoBtn.onClick   = [this] { proc.undoLast(); };
    prevBtn.onClick   = [this] { stepPreset (-1); };
    nextBtn.onClick   = [this] { stepPreset (1); };
    saveBtn.onClick   = [this] { savePresetDialog(); };
    deleteBtn.onClick = [this] { deletePresetDialog(); };
    folderBtn.onClick = [] { FractalCortexProcessor::getPresetFolder().startAsProcess(); };

    fireBtn.setTooltip ("Fire the web (uses the current mode)");
    presetBox.setTextWhenNothingSelected ("Init");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0 && idx < (int) presets.size() && presets[(size_t) idx].name != proc.currentPresetName)
            proc.loadPreset (presets[(size_t) idx]);
    };
    refreshPresetBox();

    const double scale = (double) proc.apvts.state.getProperty ("uiScale", 1.0);
    setResizable (true, true);
    setResizeLimits ((int) (kBaseW * 0.6), (int) (kBaseH * 0.6), kBaseW * 2, kBaseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize ((int) (kBaseW * juce::jlimit (0.6, 2.0, scale)), (int) (kBaseH * juce::jlimit (0.6, 2.0, scale)));
    layoutContent();
    startTimerHz (30);
}

FractalCortexEditor::~FractalCortexEditor()
{
    stopTimer();
    if (saveWindow) saveWindow->exitModalState (0);
    setLookAndFeel (nullptr);
}

void FractalCortexEditor::buildBackground()
{
    background = juce::Image (juce::Image::ARGB, kBaseW, kBaseH, true);
    juce::Random rng (77);
    {
        juce::Image::BitmapData bd (background, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < kBaseH; ++y)
        {
            const float streakRow = rng.nextFloat() * 4.f - 2.f; // brushed horizontal grain
            for (int x = 0; x < kBaseW; ++x)
            {
                const float n = (rng.nextFloat() - 0.5f) * 7.f + streakRow;
                const float vign = 1.f - 0.35f * std::pow (std::abs ((float) x / kBaseW - 0.5f) * 2.f, 2.f);
                const auto b = juce::jlimit (0, 255, (int) ((15.f + n) * vign));
                bd.setPixelColour (x, y, juce::Colour ((juce::uint8) b, (juce::uint8) juce::jlimit (0, 255, b + 2), (juce::uint8) juce::jlimit (0, 255, b + 4)));
            }
        }
    }
    juce::Graphics g (background);
    // rust and oxidation stains
    for (int k = 0; k < 26; ++k)
    {
        const float cx = rng.nextFloat() * kBaseW, cy = rng.nextFloat() * kBaseH, rr = 40.f + rng.nextFloat() * 180.f;
        const auto c = rng.nextFloat() < 0.75f ? col::rust : col::verdigris.darker (0.6f);
        juce::ColourGradient gr (c.withAlpha (0.05f + rng.nextFloat() * 0.07f), cx, cy, c.withAlpha (0.f), cx + rr, cy, true);
        g.setGradientFill (gr);
        g.fillEllipse (cx - rr, cy - rr * 0.7f, rr * 2, rr * 1.4f);
    }
    // fine scratches
    for (int k = 0; k < 160; ++k)
    {
        const float x = rng.nextFloat() * kBaseW, y = rng.nextFloat() * kBaseH, len = 10.f + rng.nextFloat() * 70.f;
        g.setColour (juce::Colours::white.withAlpha (0.015f + rng.nextFloat() * 0.025f));
        g.drawLine (x, y, x + len, y + (rng.nextFloat() - 0.5f) * 3.f, 0.6f);
    }
}

void FractalCortexEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

void FractalCortexEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale (scale));
    proc.apvts.state.setProperty ("uiScale", scale, nullptr);
}

void FractalCortexEditor::layoutContent()
{
    topBar = { 0, 0, kBaseW, 50 };
    webPanel = { 12, 58, 544, 328 };
    fnPanel  = { 564, 58, 544, 328 };
    secWeb    = { 12, 394, 300, 294 };
    secStereo = { 320, 394, 110, 294 };
    secFn     = { 438, 394, 300, 294 };
    secTouch  = { 746, 394, 254, 294 };
    secOut    = { 1008, 394, 100, 294 };

    // top bar
    prevBtn.setBounds (312, 13, 26, 24);
    presetBox.setBounds (342, 13, 230, 24);
    nextBtn.setBounds (576, 13, 26, 24);
    saveBtn.setBounds (614, 13, 62, 24);
    deleteBtn.setBounds (680, 13, 70, 24);
    folderBtn.setBounds (754, 13, 70, 24);
    undoBtn.setBounds (828, 13, 58, 24);

    // web panel
    freezeBtn.setBounds (webPanel.getRight() - 96, webPanel.getY() + 8, 80, 22);
    web.setBounds (webPanel.getX() + 12, webPanel.getY() + 36, webPanel.getWidth() - 24, webPanel.getHeight() - 48);

    // functions panel
    randomBtn.setBounds (fnPanel.getX() + 150, fnPanel.getY() + 8, 96, 22);
    mutateBtn.setBounds (fnPanel.getX() + 250, fnPanel.getY() + 8, 76, 22);
    modeBox.setBounds (fnPanel.getRight() - 150, fnPanel.getY() + 8, 134, 22);
    lanes.setBounds (fnPanel.getX() + 12, fnPanel.getY() + 36, fnPanel.getWidth() - 24, fnPanel.getHeight() - 84);
    const int by = fnPanel.getBottom() - 38;
    fireBtn.setBounds (fnPanel.getX() + 12, by, 74, 26);
    resetBtn.setBounds (fnPanel.getX() + 90, by, 74, 26);
    thruBtn.setBounds (fnPanel.getX() + 168, by, 74, 26);
    senseSlider.setBounds (fnPanel.getX() + 310, by + 4, 170, 18);

    auto knobAt = [] (juce::Component& k, juce::Rectangle<int> sec, int col, int row)
    {
        k.setBounds (sec.getX() + 8 + col * 96, sec.getY() + 28 + row * 108, 92, 104);
    };
    knobAt (kWeb, secWeb, 0, 0); knobAt (kSize, secWeb, 1, 0); knobAt (kDecay, secWeb, 2, 0);
    knobAt (kDiffuse, secWeb, 0, 1); knobAt (kColor, secWeb, 1, 1);
    syncBtn.setBounds (secWeb.getX() + 210, secWeb.getY() + 158, 78, 22);
    sizeNoteBox.setBounds (secWeb.getX() + 210, secWeb.getY() + 188, 78, 24);

    kCouple.setBounds (secStereo.getX() + 9, secStereo.getY() + 28, 92, 104);
    kSkew.setBounds (secStereo.getX() + 9, secStereo.getY() + 136, 92, 104);

    knobAt (kRise, secFn, 0, 0); knobAt (kFall, secFn, 1, 0); knobAt (kCurve, secFn, 2, 0);
    knobAt (kStrength, secFn, 0, 1); knobAt (kSpread, secFn, 1, 1); knobAt (kSpan, secFn, 2, 1);
    triggerBox.setBounds (secFn.getX() + 14, secFn.getBottom() - 46, 128, 38);
    clockBox.setBounds (secFn.getX() + 158, secFn.getBottom() - 46, 128, 38);

    auto touchAt = [] (juce::Component& k, juce::Rectangle<int> sec, int col, int row)
    {
        k.setBounds (sec.getX() + 4 + col * 82, sec.getY() + 28 + row * 108, 82, 104);
    };
    touchAt (kFocus, secTouch, 0, 0); touchAt (kBloom, secTouch, 1, 0); touchAt (kBend, secTouch, 2, 0);
    touchAt (kOsc, secTouch, 0, 1); touchAt (kRate, secTouch, 2, 1);
    shapeBox.setBounds (secTouch.getX() + 92, secTouch.getY() + 176, 70, 38);
    swellSlider.setBounds (secTouch.getX() + 62, secTouch.getBottom() - 30, 150, 18);

    kMix.setBounds (secOut.getX() + 4, secOut.getY() + 28, 92, 104);
    kOut.setBounds (secOut.getX() + 4, secOut.getY() + 136, 92, 104);
}

void FractalCortexEditor::paintContent (juce::Graphics& g)
{
    g.drawImageAt (background, 0, 0);

    // top bar: brushed titanium strip
    {
        auto r = topBar.toFloat();
        juce::ColourGradient gr (col::titanLo.brighter (0.25f), 0, r.getY(), col::plateBot, 0, r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRect (r);
        g.setColour (col::copper.withAlpha (0.7f));
        g.fillRect (r.getX(), r.getBottom() - 2.f, r.getWidth() * 0.5f, 2.f);
        g.setColour (col::verdigris.withAlpha (0.7f));
        g.fillRect (r.getCentreX(), r.getBottom() - 2.f, r.getWidth() * 0.5f, 2.f);

        // logo: hexagonal cortex mark + wordmark
        const float cx = 30.f, cy = 25.f;
        juce::Path hex;
        for (int k = 0; k < 6; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 6.f;
            const juce::Point<float> pt (cx + std::cos (a) * 12.f, cy + std::sin (a) * 12.f);
            if (k == 0) hex.startNewSubPath (pt); else hex.lineTo (pt);
        }
        hex.closeSubPath();
        g.setColour (col::copper);
        g.strokePath (hex, juce::PathStrokeType (1.6f));
        for (int k = 0; k < 6; k += 2)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 6.f;
            g.drawLine (cx, cy, cx + std::cos (a) * 12.f, cy + std::sin (a) * 12.f, 1.f);
        }
        g.setColour (col::verdiHi);
        g.fillEllipse (cx - 3, cy - 3, 6, 6);

        const auto f1 = sans (19.f, true).withExtraKerningFactor (0.18f), f2 = sans (19.f, false).withExtraKerningFactor (0.18f);
        const float w1 = juce::GlyphArrangement::getStringWidth (f1, "FRACTAL");
        juce::ColourGradient tg (col::titanHi, 50, 12, col::titanMid, 50, 38, false);
        g.setGradientFill (tg);
        g.setFont (f1);
        g.drawText ("FRACTAL", juce::Rectangle<float> (52, 9, w1 + 4, 32), juce::Justification::centredLeft, false);
        g.setColour (col::copperHi);
        g.setFont (f2);
        g.drawText ("CORTEX", juce::Rectangle<float> (52 + w1 + 8, 9, 110, 32), juce::Justification::centredLeft, false);
        g.setColour (col::label);
        drawSpaced (g, "PRESET", { 262, 13, 50, 24 }, mono (9.f, true), 0.2f);

        g.setColour (col::text.withAlpha (0.85f));
        drawSpaced (g, statusText, { 896, 13, 212, 24 }, mono (10.f), 0.05f, juce::Justification::centredRight);
    }

    drawPlate (g, webPanel, "THE WEB", col::copper);
    drawPlate (g, fnPanel, "FUNCTIONS", col::copper);
    drawPlate (g, secWeb, "WEB", col::copper);
    drawPlate (g, secStereo, "STEREO", col::verdigris);
    drawPlate (g, secFn, "FUNCTIONS", col::copper);
    drawPlate (g, secTouch, "TOUCH", col::verdigris);
    drawPlate (g, secOut, "OUTPUT", col::titanHi);

    g.setColour (col::label);
    drawSpaced (g, "MODE", { (float) fnPanel.getRight() - 196, (float) fnPanel.getY() + 8, 40, 22 }, mono (9.f, true), 0.2f);
    const int by = fnPanel.getBottom() - 38;
    drawSpaced (g, "SENSE", { (float) fnPanel.getX() + 256, (float) by, 50, 26 }, mono (9.f, true), 0.2f);
    g.setColour (col::text);
    drawSpaced (g, juce::String ((int) std::round (senseSlider.getValue() * 100)) + " %", { (float) fnPanel.getX() + 486, (float) by, 50, 26 }, mono (10.f), 0.f);
    g.setColour (col::label);
    drawSpaced (g, "SWELL", { (float) secTouch.getX() + 14, (float) secTouch.getBottom() - 34, 46, 26 }, mono (9.f, true), 0.2f);
    g.setColour (col::text);
    drawSpaced (g, juce::String ((int) std::round (swellSlider.getValue() * 100)) + "%", { (float) secTouch.getRight() - 40, (float) secTouch.getBottom() - 34, 36, 26 }, mono (10.f), 0.f);
    g.setColour (col::label.withAlpha (0.7f));
    drawSpaced (g, "CLICK A CELL OR A LANE TO FIRE IT", { (float) fnPanel.getX() + 150, (float) fnPanel.getBottom() - 12, 300, 10 }, mono (8.f), 0.15f);
}

void FractalCortexEditor::timerCallback()
{
    web.tick();
    lanes.tick();
    undoBtn.setEnabled (proc.canUndo());
    const bool sync = proc.apvts.getRawParameterValue ("sizeSync")->load() > 0.5f;
    kSize.slider.setEnabled (! sync);
    sizeNoteBox.box.setEnabled (sync);
    const int trig = (int) proc.apvts.getRawParameterValue ("trigger")->load();
    clockBox.box.setEnabled (trig == 1 || trig == 2);
    senseSlider.setEnabled (trig == 0 || trig == 2);

    const auto newStatus = "FIRES " + juce::String (proc.engine.firesTotal.load()) + "   ENERGY "
                         + juce::String (juce::jmax (-99.f, proc.engine.energyDb.load()), 1) + " dB";
    if (newStatus != statusText) { statusText = newStatus; content.repaint (topBar); }
    if (presetBox.getText() != proc.currentPresetName) refreshPresetBox();
}

void FractalCortexEditor::refreshPresetBox()
{
    presets = proc.getPresetList();
    presetBox.clear (juce::dontSendNotification);
    bool userHeader = false;
    int selected = -1;
    for (int k = 0; k < (int) presets.size(); ++k)
    {
        if (! presets[(size_t) k].factory && ! userHeader) { presetBox.addSeparator(); presetBox.addSectionHeading ("USER"); userHeader = true; }
        presetBox.addItem (presets[(size_t) k].name, k + 1);
        if (presets[(size_t) k].name == proc.currentPresetName) selected = k + 1;
    }
    if (selected > 0) presetBox.setSelectedId (selected, juce::dontSendNotification);
    else presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    deleteBtn.setEnabled (selected > 0 && ! presets[(size_t) selected - 1].factory);
}

void FractalCortexEditor::stepPreset (int delta)
{
    if (presets.empty()) return;
    int idx = -1;
    for (int k = 0; k < (int) presets.size(); ++k) if (presets[(size_t) k].name == proc.currentPresetName) idx = k;
    idx = ((idx < 0 ? 0 : idx + delta) + (int) presets.size()) % (int) presets.size();
    proc.loadPreset (presets[(size_t) idx]);
    refreshPresetBox();
}

void FractalCortexEditor::savePresetDialog()
{
    saveWindow = std::make_unique<juce::AlertWindow> ("SAVE PRESET", "Name for your preset:", juce::MessageBoxIconType::NoIcon, this);
    saveWindow->setLookAndFeel (&lnf);
    saveWindow->addTextEditor ("name", proc.currentPresetName.upToFirstOccurrenceOf (" *", false, false));
    saveWindow->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<FractalCortexEditor> safe (this);
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->saveWindow == nullptr) return;
        const auto name = safe->saveWindow->getTextEditorContents ("name");
        safe->saveWindow->setVisible (false);
        if (result == 1 && name.trim().isNotEmpty())
        {
            const auto legal = juce::File::createLegalFileName (name.trim());
            if (FractalCortexProcessor::getPresetFolder().getChildFile (legal + ".fcxpreset").existsAsFile())
            {
                // overwrite an existing user preset
                FractalCortexProcessor::getPresetFolder().getChildFile (legal + ".fcxpreset").moveToTrash();
            }
            safe->proc.saveUserPreset (name);
            safe->refreshPresetBox();
        }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->saveWindow.reset(); });
    }), false);
}

void FractalCortexEditor::deletePresetDialog()
{
    const auto name = proc.currentPresetName;
    juce::Component::SafePointer<FractalCortexEditor> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "DELETE PRESET",
        "Move \"" + name + "\" to the recycle bin?", "DELETE", "CANCEL", this,
        juce::ModalCallbackFunction::create ([safe, name] (int result)
        {
            if (safe == nullptr || result != 1) return;
            if (safe->proc.deleteUserPreset (name))
            {
                safe->proc.currentPresetName = "Init";
                safe->refreshPresetBox();
            }
        }));
}
