#pragma once
#include "Controls.h"
class PresetBrowser;
// A page: titled groups with automatic grids, plus free-form components.
class Page : public juce::Component {
public:
    explicit Page (ChoralisProcessor& p) : proc (p) {}
    void group (juce::String title, juce::Rectangle<int> area, std::vector<int> ids, int columns, theme::KnobStyle = theme::KnobStyle::Black, int lockGroup = -1, int section = -1);
    template <typename T, typename... A> T& add (juce::Rectangle<int> r, A&&... a) { auto c = std::make_unique<T> (std::forward<A> (a)...); auto& ref = *c; c->setBounds (r); addAndMakeVisible (*c); if constexpr (requires { ref.poll(); }) polls.push_back ([&ref] { ref.poll(); }); items.push_back (std::move (c)); return ref; }
    void control (int index, juce::Rectangle<int>, juce::String label, theme::KnobStyle);
    void frame (juce::String title, juce::Rectangle<int> r) { frames.push_back ({ std::move (title), r }); } void caption (juce::String t, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centredLeft) { captions.push_back ({ std::move (t), r, j }); }
    void paint (juce::Graphics&) override; void poll() { for (auto& f : polls) f(); }
    static juce::String shortLabel (const choralis::ParamInfo&, int section);
private:
    struct Frame { juce::String t; juce::Rectangle<int> r; }; struct Cap { juce::String t; juce::Rectangle<int> r; juce::Justification j; }; ChoralisProcessor& proc; std::vector<std::unique_ptr<juce::Component>> items; std::vector<std::function<void()>> polls; std::vector<Frame> frames; std::vector<Cap> captions;
};
class ChoralisEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr int kW = 1400, kH = 900, kFrame = 24; enum PageId { Main, Sop, Alt, Ten, Bar, Engine, Harmony, Animator, Sequencer, Modulation, Effects, Settings, NumPages };
    explicit ChoralisEditor (ChoralisProcessor&); ~ChoralisEditor() override; void resized() override; void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void showPage (int); void showBrowser (bool); void refresh(); void setScale (float);
private:
    struct Root final : juce::Component { juce::Image bg; void paint (juce::Graphics& g) override { g.drawImageAt (bg, 0, 0); g.setColour (theme::cream); g.setFont (theme::font (27, true).withExtraKerningFactor (0.16f)); g.drawText ("CHORALIS", 42, 40, 230, 34, juce::Justification::centredLeft); g.setColour (theme::creamDim); g.setFont (theme::font (11.5f).withExtraKerningFactor (0.10f)); g.drawText ("CINEMATIC FORMANT CHOIR", 43, 73, 230, 16, juce::Justification::centredLeft); } } root;
    class Display; void timerCallback() override { refresh(); } void build (Page&, int); void buildMain (Page&); void buildSection (Page&, int); void buildEngine (Page&); void buildHarmony (Page&); void buildAnimator (Page&); void buildSequencer (Page&); void buildModulation (Page&); void buildEffects (Page&); void buildSettings (Page&); void sectionTabs (Page&, int y); void choose (bool save, const juce::String& title, const juce::String& ext, std::function<void (juce::File)>); void randomMenu();
    ChoralisProcessor& proc; theme::Look look; std::unique_ptr<Page> header, page; std::unique_ptr<Display> display; std::unique_ptr<juce::MidiKeyboardComponent> keys; std::unique_ptr<PresetBrowser> browser; std::unique_ptr<juce::FileChooser> chooser; juce::TooltipWindow tips { &root, 700 }; int current = -1, section = 0, pending = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoralisEditor)
};
