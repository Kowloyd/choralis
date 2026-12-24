#include "PluginProcessor.h"
using namespace choralis;
static const char* kExt = ".choralis";
PresetManager::PresetManager (ChoralisProcessor& p) : proc (p) { rescan(); favourites.addLines (userDirectory().getChildFile ("Favourites.txt").loadFileAsString()); }
juce::File PresetManager::userDirectory() {
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/CHORALIS");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("CHORALIS").getChildFile ("Presets");
   #endif
}
void PresetManager::rescan() {
    list.clear(); for (int i = 0; i < factoryCount(); ++i) { const auto f = factoryInfo (i); list.push_back ({ f.name, f.category, true, i, {} }); }
    auto files = userDirectory().findChildFiles (juce::File::findFiles, false, "*" + juce::String (kExt)); files.sort(); for (auto& f : files) list.push_back ({ f.getFileNameWithoutExtension(), "User", false, -1, f }); setCurrent (name, category);
}
void PresetManager::setCurrent (const juce::String& n, const juce::String& c) { name = n; category = c; cur = 0; for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].name == n && (c.isEmpty() || list[(size_t) i].category == c)) { cur = i; break; } }
void PresetManager::load (int i) {
    if (i < 0 || i >= (int) list.size()) return; const auto e = list[(size_t) i]; Patch p; if (e.factory) p = factoryPatch (e.index); else if (! readPatch (e.file.loadFileAsString().toStdString(), p)) return;
    proc.applyPatch (p); name = e.name; category = e.category; cur = i;
}
void PresetManager::step (int d) { const int n = (int) list.size(); load (((cur + d) % n + n) % n); }
bool PresetManager::save (const juce::String& nm) { const auto clean = juce::File::createLegalFileName (nm.trim()); if (clean.isEmpty() || ! userDirectory().createDirectory()) return false; Patch p = proc.capture(); p.name = clean.toStdString(); p.category = "User"; if (! userDirectory().getChildFile (clean + kExt).replaceWithText (writePatch (p))) return false; name = clean; category = "User"; rescan(); return true; }
bool PresetManager::rename (int i, const juce::String& to) { if (i < 0 || i >= (int) list.size() || list[(size_t) i].factory) return false; const auto e = list[(size_t) i]; const auto clean = juce::File::createLegalFileName (to.trim()); const auto dst = userDirectory().getChildFile (clean + kExt); if (clean.isEmpty() || dst.exists()) return false; Patch p; if (! readPatch (e.file.loadFileAsString().toStdString(), p)) return false; p.name = clean.toStdString(); if (! dst.replaceWithText (writePatch (p))) return false; e.file.deleteFile(); if (i == cur) name = clean; rescan(); return true; }
bool PresetManager::remove (int i) { if (i < 0 || i >= (int) list.size() || list[(size_t) i].factory) return false; const bool ok = list[(size_t) i].file.moveToTrash() || list[(size_t) i].file.deleteFile(); rescan(); return ok; }
bool PresetManager::isFavourite (const Entry& e) const { return favourites.contains (key (e)); }
void PresetManager::toggleFavourite (const Entry& e) { if (favourites.contains (key (e))) favourites.removeString (key (e)); else favourites.add (key (e)); saveFavourites(); }
void PresetManager::saveFavourites() { if (userDirectory().createDirectory()) userDirectory().getChildFile ("Favourites.txt").replaceWithText (favourites.joinIntoString ("\n")); }
bool PresetManager::importFile (const juce::File& f) { Patch p; if (! readPatch (f.loadFileAsString().toStdString(), p) || ! userDirectory().createDirectory()) return false; const auto n = f.getFileNameWithoutExtension(); if (! userDirectory().getChildFile (n + kExt).replaceWithText (writePatch (p))) return false; rescan(); for (int i = 0; i < (int) list.size(); ++i) if (! list[(size_t) i].factory && list[(size_t) i].name == n) load (i); return true; }
bool PresetManager::exportCurrent (const juce::File& f) { return f.replaceWithText (writePatch (proc.capture())); }
bool PresetManager::exportScope (const juce::File& f, PatchScope s, int sec) { return f.replaceWithText (writePatch (proc.capture(), s, sec)); }
bool PresetManager::importScope (const juce::File& f, int sec) { Patch p = proc.capture(); if (! readPatch (f.loadFileAsString().toStdString(), p, sec)) return false; proc.applyPatch (p); return true; }
