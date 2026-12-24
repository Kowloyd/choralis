#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Core/Presets/Patch.h"
class ChoralisProcessor;
// Factory bank (compiled in) + user presets on disk. Message thread only.
class PresetManager {
public:
    explicit PresetManager (ChoralisProcessor&);
    struct Entry { juce::String name, category; bool factory = true; int index = 0; juce::File file; };
    const std::vector<Entry>& entries() const { return list; }
    void rescan(); void load (int entry); void step (int delta); int current() const { return cur; }
    juce::String currentName() const { return name; } juce::String currentCategory() const { return category; } void setCurrent (const juce::String& n, const juce::String& c);
    bool save (const juce::String& name); bool rename (int entry, const juce::String& to); bool remove (int entry);
    bool isFavourite (const Entry&) const; void toggleFavourite (const Entry&);
    bool importFile (const juce::File&); bool exportCurrent (const juce::File&);
    bool exportScope (const juce::File&, choralis::PatchScope, int section); bool importScope (const juce::File&, int section);
    static juce::File userDirectory();
private:
    static juce::String key (const Entry& e) { return (e.factory ? "F:" : "U:") + e.name; }
    ChoralisProcessor& proc; std::vector<Entry> list; int cur = 0; juce::String name { "Concert Choir AH" }, category; juce::StringArray favourites; void saveFavourites();
};
