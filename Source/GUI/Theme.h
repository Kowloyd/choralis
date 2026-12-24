#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
// Anthracite panel in a wooden frame; aluminium-rimmed knobs; cream back-lit buttons; black display, green text.
namespace theme {
const juce::Colour panel { 0xff2b2d30 }, panelHi { 0xff35383c }, panelLo { 0xff1f2123 }, line { 0xff46494e }, cream { 0xfff1e9d6 }, creamDim { 0xffb9b2a1 }, glow { 0xffffd56a }, display { 0xff050705 }, green { 0xff5dff86 }, greenDim { 0xff2f8f4a }, ink { 0xff26241f }, text { 0xffd9d5cb };
inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
inline juce::Font mono (float h, bool bold = false) { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Image makeBackground (int w, int h, int frame);
void drawDisplay (juce::Graphics&, juce::Rectangle<float>);
void drawButton (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool on, bool over, float textSize);
enum class KnobStyle { Black, Anthracite, Cream };
void drawKnob (juce::Graphics&, juce::Rectangle<float>, float norm, float modCentre, KnobStyle, bool over);
class Look final : public juce::LookAndFeel_V4 { public: Look(); void drawPopupMenuBackground (juce::Graphics&, int, int) override; juce::Font getPopupMenuFont() override { return font (15); } void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override; };
}
