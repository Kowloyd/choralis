#include "Theme.h"
namespace theme {
juce::Image makeBackground (int w, int h, int fr) {
    juce::Image img (juce::Image::RGB, w, h, true); juce::Graphics g (img); juce::Random r (7); const auto W = (float) w, H = (float) h, F = (float) fr;
    auto plank = [&] (juce::Rectangle<float> b, bool horiz, const juce::Path& clip) {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (clip); const juce::Colour a (0xff7a4a26), c (0xff4e2c15);
        g.setGradientFill (juce::ColourGradient (a, b.getX(), b.getY(), c, horiz ? b.getX() : b.getRight(), horiz ? b.getBottom() : b.getY(), false)); g.fillRect (b);
        const float len = horiz ? b.getWidth() : b.getHeight(), wid = horiz ? b.getHeight() : b.getWidth();
        for (int i = 0; i < 26; ++i) { juce::Path p; float o = r.nextFloat() * wid; const float ph = r.nextFloat() * 6, am = 0.6f + r.nextFloat() * 1.8f, fq = 0.004f + r.nextFloat() * 0.008f; for (float t = 0; t <= len; t += 12) { const float q = o + am * std::sin (ph + t * fq); const auto pt = horiz ? juce::Point<float> (b.getX() + t, b.getY() + q) : juce::Point<float> (b.getX() + q, b.getY() + t); if (t == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
            g.setColour ((r.nextBool() ? juce::Colour (0xff2e1709) : juce::Colour (0xffa56c3c)).withAlpha (0.10f + 0.22f * r.nextFloat())); g.strokePath (p, juce::PathStrokeType (0.6f + r.nextFloat() * 1.1f)); } };
    juce::Path t, b, l, rr; t.addQuadrilateral (0, 0, W, 0, W - F, F, F, F); b.addQuadrilateral (0, H, W, H, W - F, H - F, F, H - F); l.addQuadrilateral (0, 0, F, F, F, H - F, 0, H); rr.addQuadrilateral (W, 0, W - F, F, W - F, H - F, W, H);      // mitred corners
    plank ({ 0, 0, W, F }, true, t); plank ({ 0, H - F, W, F }, true, b); plank ({ 0, 0, F, H }, false, l); plank ({ W - F, 0, F, H }, false, rr);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawLine (0, 0, F, F, 1); g.drawLine (W, 0, W - F, F, 1); g.drawLine (0, H, F, H - F, 1); g.drawLine (W, H, W - F, H - F, 1); g.setColour (juce::Colours::white.withAlpha (0.16f)); g.drawRect (0.0f, 0.0f, W, H, 1.0f);
    const juce::Rectangle<float> in (F, F, W - 2 * F, H - 2 * F); g.setGradientFill (juce::ColourGradient (panelHi, 0, F, panelLo, 0, H - F, false)); g.fillRect (in);
    for (int y = fr; y < h - fr; ++y) { g.setColour ((r.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.012f + 0.02f * r.nextFloat())); g.fillRect (fr, y, w - 2 * fr, 1); }                       // brushed texture
    for (int i = 0; i < 5; ++i) { g.setColour (juce::Colours::black.withAlpha (0.32f - 0.06f * (float) i)); g.drawRect (in.reduced ((float) i), 1); } return img;
}
void drawDisplay (juce::Graphics& g, juce::Rectangle<float> r) {
    g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (r.translated (0, 1), 4); g.setColour (juce::Colours::black); g.fillRoundedRectangle (r, 4); g.setColour (display); g.fillRoundedRectangle (r.reduced (1.5f), 3); g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX(), r.getCentreY(), false)); g.fillRoundedRectangle (r.reduced (1.5f), 3);
}
void drawButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& s, bool on, bool over, float ts) {
    r = r.reduced (2); if (on) for (int i = 3; i > 0; --i) { g.setColour (glow.withAlpha (0.20f)); g.fillRoundedRectangle (r.expanded ((float) i), 4 + (float) i); }
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.translated (0, 1.2f), 3.5f); const auto top = on ? juce::Colour (0xfffffbea) : juce::Colour (0xffe3dbc8), bot = on ? glow : juce::Colour (0xffb8ae97);
    g.setGradientFill (juce::ColourGradient (over ? top.brighter (0.12f) : top, r.getX(), r.getY(), bot, r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 3.5f); g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.3f)); g.drawLine (r.getX() + 3, r.getY() + 0.8f, r.getRight() - 3, r.getY() + 0.8f, 0.8f);
    g.setColour (ink); g.setFont (font (ts, true)); g.drawFittedText (s, r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.75f);
}
void drawKnob (juce::Graphics& g, juce::Rectangle<float> b, float v, float centre, KnobStyle st, bool over) {
    const float d = std::min (b.getWidth(), b.getHeight()); const auto c = b.getCentre(); const float R = d * 0.5f - 3; const float a0 = -2.356f, a1 = 2.356f, a = a0 + v * (a1 - a0);
    juce::Path tr; tr.addCentredArc (c.x, c.y, R + 1.5f, R + 1.5f, 0, a0, a1, true); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.strokePath (tr, juce::PathStrokeType (2.2f));
    juce::Path ar; const float ac = a0 + centre * (a1 - a0); ar.addCentredArc (c.x, c.y, R + 1.5f, R + 1.5f, 0, std::min (ac, a), std::max (ac, a), true); g.setColour (glow.withAlpha (over ? 1.0f : 0.75f)); g.strokePath (ar, juce::PathStrokeType (1.8f));
    const float o = R - 1.8f; g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillEllipse (c.x - o, c.y - o + 2, o * 2, o * 2);
    juce::ColourGradient al (juce::Colour (0xfff4f5f6), c.x - o * 0.7f, c.y - o, juce::Colour (0xff6c7075), c.x + o * 0.7f, c.y + o, false); al.addColour (0.35, juce::Colour (0xffa9adb2)); al.addColour (0.55, juce::Colour (0xffd8dadd)); g.setGradientFill (al); g.fillEllipse (c.x - o, c.y - o, o * 2, o * 2);     // aluminium rim
    const float i = o * 0.83f; juce::Colour hi (0xff34363a), lo (0xff0c0d0e), mark (cream); if (st == KnobStyle::Anthracite) { hi = juce::Colour (0xff5b5f65); lo = juce::Colour (0xff303338); } if (st == KnobStyle::Cream) { hi = juce::Colour (0xfffffaf0); lo = juce::Colour (0xffd3c9b2); mark = ink; }
    g.setGradientFill (juce::ColourGradient (hi, c.x, c.y - i, lo, c.x, c.y + i, false)); g.fillEllipse (c.x - i, c.y - i, i * 2, i * 2); g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawEllipse (c.x - i, c.y - i, i * 2, i * 2, 0.8f);
    g.setColour (mark); const juce::Point<float> dir (std::sin (a), -std::cos (a)); g.drawLine ({ c + dir * (i * 0.38f), c + dir * (i * 0.90f) }, std::max (1.6f, d * 0.05f));
}
Look::Look() {
    setColour (juce::PopupMenu::textColourId, green); setColour (juce::PopupMenu::highlightedBackgroundColourId, greenDim.withAlpha (0.6f)); setColour (juce::PopupMenu::highlightedTextColourId, cream); setColour (juce::PopupMenu::headerTextColourId, creamDim);
    setColour (juce::TextEditor::backgroundColourId, display); setColour (juce::TextEditor::textColourId, green); setColour (juce::TextEditor::highlightColourId, greenDim); setColour (juce::TextEditor::outlineColourId, line); setColour (juce::TextEditor::focusedOutlineColourId, greenDim); setColour (juce::CaretComponent::caretColourId, green);
    setColour (juce::ListBox::backgroundColourId, display); setColour (juce::TooltipWindow::backgroundColourId, display); setColour (juce::TooltipWindow::textColourId, green); setColour (juce::TooltipWindow::outlineColourId, line); setColour (juce::ResizableWindow::backgroundColourId, panel);
}
void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h) { g.fillAll (display); g.setColour (line); g.drawRect (0, 0, w, h); }
void Look::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vert, int s, int sz, bool over, bool) { g.setColour (greenDim.withAlpha (over ? 0.9f : 0.55f)); g.fillRoundedRectangle (vert ? juce::Rectangle<float> ((float) x + 2, (float) s, (float) w - 4, (float) sz) : juce::Rectangle<float> ((float) s, (float) y + 2, (float) sz, (float) h - 4), 3); }
}
