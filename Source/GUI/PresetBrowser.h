#pragma once
#include "PluginEditor.h"
class PresetBrowser final : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener {
public:
    PresetBrowser (ChoralisProcessor&, std::function<void()> close, std::function<void (bool, std::function<void (juce::File)>)> file); ~PresetBrowser() override; void paint (juce::Graphics&) override; void resized() override; void refill();
private:
    struct Cats final : juce::ListBoxModel { PresetBrowser& o; explicit Cats (PresetBrowser& b) : o (b) {} int getNumRows() override { return o.cats.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void selectedRowsChanged (int) override; } catModel;
    int getNumRows() override { return (int) rows.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked (int, const juce::MouseEvent&) override; void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override; void returnKeyPressed (int) override; void textEditorTextChanged (juce::TextEditor& t) override { if (&t == &search) refill(); }
    int selected() const { const int r = list.getSelectedRow(); return r >= 0 && r < (int) rows.size() ? rows[(size_t) r] : -1; } void say (const juce::String& s) { message = s; repaint(); }
    ChoralisProcessor& proc; std::function<void()> close; juce::StringArray cats; std::vector<int> rows; juce::ListBox catList, list; juce::TextEditor search, name; std::vector<std::unique_ptr<PushButton>> buttons; juce::String message;
};
