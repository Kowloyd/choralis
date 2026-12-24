#include "PluginProcessor.h"
#include "../GUI/PluginEditor.h"
using namespace choralis;

ChoralisProcessor::ChoralisProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), presets (*this) {
    // One host group per section keeps automation menus readable.
    const auto& t = paramTable(); params.reserve (t.size()); auto global = std::make_unique<juce::AudioProcessorParameterGroup> ("global", "Global", "|"); std::array<std::unique_ptr<juce::AudioProcessorParameterGroup>, 4> sec;
    for (int s = 0; s < 4; ++s) sec[(size_t) s] = std::make_unique<juce::AudioProcessorParameterGroup> ("section" + juce::String (s), sectionName (s), "|");
    for (int i = 0; i < kParams; ++i) { auto p = std::make_unique<ChoralisParameter> (i); params.push_back (p.get()); const int s = sectionOf (i); (s < 0 ? *global : *sec[(size_t) s]).addChild (std::move (p)); }
    addParameterGroup (std::move (global)); for (auto& s : sec) addParameterGroup (std::move (s));
    for (auto& c : ccMap) c = -1; for (auto& c : ccValue) c = -1;
    applyPatch (factoryPatch (140)); presets.setCurrent (factoryInfo (140).name, factoryInfo (140).category); startTimerHz (60);
}
ChoralisProcessor::~ChoralisProcessor() { stopTimer(); }
void ChoralisProcessor::prepareToPlay (double sr, int) { engine.prepare (sr); keyboard.reset(); }

void ChoralisProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) {
    const auto t0 = juce::Time::getHighResolutionTicks(); const int n = buf.getNumSamples(); if (n == 0 || buf.getNumChannels() < 2) return;
    if (resetReq.exchange (false)) engine.reset();
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    int ne = 0; if (panicReq.exchange (false)) events[(size_t) ne++] = { 0, 0xB0, 120, 0 };
    for (const auto m : midi) {
        if (m.numBytes < 2 || m.numBytes > 3 || ne >= (int) events.size()) continue; const auto* d = m.data; if (d[0] < 0x80 || d[0] >= 0xF0) continue;
        if ((d[0] & 0xF0) == 0xB0 && m.numBytes == 3) { const int cc = d[1] & 127; if (cc < 120 && cc != 64) { ccValue[(size_t) cc].store (d[2], std::memory_order_relaxed); lastCc.store (cc, std::memory_order_relaxed); } }     // parameter writes happen on the message thread
        events[(size_t) ne++] = { m.samplePosition, d[0], d[1], (uint8_t) (m.numBytes == 3 ? d[2] : 0) };
    }
    midi.clear(); for (size_t i = 0; i < params.size(); ++i) base[i] = params[i]->plain();
    for (size_t i = 0; i < slots.size(); ++i) slots[i] = { shared[i].source.load (std::memory_order_relaxed), shared[i].target.load (std::memory_order_relaxed), shared[i].depth.load (std::memory_order_relaxed) };
    Transport tr; if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { if (const auto b = pos->getBpm()) { tr.bpm = *b; tr.valid = true; } if (const auto q = pos->getPpqPosition()) { tr.ppq = *q; tr.playing = pos->getIsPlaying(); } }
    engine.process (buf.getWritePointer (0), buf.getWritePointer (1), n, base.data(), slots, events.data(), ne, tr);
    for (int c = 2; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * getSampleRate() / n; cpu.store (cpu.load() * 0.95f + 0.05f * (float) used);
}

void ChoralisProcessor::timerCallback() {
    const int l = learn, lc = lastCc.exchange (-1); if (l >= 0 && lc >= 0) { for (auto& c : ccMap) if (c == l) c = -1; ccMap[(size_t) lc] = l; learn = -1; }
    for (size_t i = 0; i < 128; ++i) { const int v = ccValue[i].exchange (-1); const int t = ccMap[i]; if (v >= 0 && t >= 0) params[(size_t) t]->setValueNotifyingHost ((float) v / 127.0f); }
    const float x = value (G::MorphX), y = value (G::MorphY); if (std::abs (x - lastX) + std::abs (y - lastY) > 1.0e-4f) { lastX = x; lastY = y; applyMorph (x, y); }
}
void ChoralisProcessor::applyMorph (float x, float y) {
    if (! (morphSet[0] || morphSet[1] || morphSet[2] || morphSet[3])) return;
    // Empty corners borrow a stored neighbour, so two slots already make a complete morph.
    const Patch* c[4]; for (int i = 0; i < 4; ++i) { static const int order[4][4] = { { 0, 2, 1, 3 }, { 1, 3, 0, 2 }, { 2, 0, 3, 1 }, { 3, 1, 2, 0 } }; c[i] = nullptr; for (int j : order[i]) if (morphSet[(size_t) j]) { c[i] = &morphSlots[(size_t) j]; break; } }
    const Patch m = morph (*c[0], *c[1], *c[2], *c[3], x, y); for (int i = 0; i < kParams; ++i) if (const auto g = paramTable()[(size_t) i].group; g != Group::Morph && g != Group::Midi && g != Group::Master) params[(size_t) i]->setPlainNotifying (m.v[(size_t) i]);
}
Patch ChoralisProcessor::capture() const { Patch p; p.name = presets.currentName().toStdString(); p.category = presets.currentCategory().toStdString(); for (int i = 0; i < kParams; ++i) p.v[(size_t) i] = value (i); for (int i = 0; i < kModSlots; ++i) p.mod[(size_t) i] = slot (i); return p; }
void ChoralisProcessor::applyPatch (const Patch& p, bool keep) {
    engine.requestDuck(); const auto& t = paramTable();
    for (int i = 0; i < kParams; ++i) { const auto g = t[(size_t) i].group; if (keep && (g == Group::Morph || g == Group::Midi)) continue; params[(size_t) i]->setPlainNotifying (p.v[(size_t) i]); }     // MIDI/MPE setup belongs to the session, not the sound
    for (int i = 0; i < kModSlots; ++i) setSlot (i, p.mod[(size_t) i]);
}
ModSlot ChoralisProcessor::slot (int i) const { const auto& s = shared[(size_t) i]; return { s.source, s.target, s.depth }; }
void ChoralisProcessor::setSlot (int i, ModSlot s) { auto& a = shared[(size_t) i]; a.source = 0; a.target = s.target; a.depth = s.depth; a.source = s.source; }
int ChoralisProcessor::assignMod (int src, int tgt, float d) { int f = -1; for (int i = 0; i < kModSlots; ++i) { const auto s = slot (i); if (s.source == src && s.target == tgt) { f = i; break; } if (f < 0 && s.source == 0) f = i; } if (f >= 0) setSlot (f, { src, tgt, d }); return f; }
void ChoralisProcessor::randomise (RandomScope sc, int sec) { Patch p = capture(); choralis::randomise (p, sc, sec, (uint32_t) rnd.nextInt (0x7FFFFFFF), locks); applyPatch (p); }
void ChoralisProcessor::lockGroup (Group g, int sec, bool b) { for (int i = 0; i < kParams; ++i) if (paramTable()[(size_t) i].group == g && (sec < 0 || sectionOf (i) == sec)) locks[(size_t) i] = b; }
bool ChoralisProcessor::groupLocked (Group g, int sec) const { for (int i = 0; i < kParams; ++i) if (paramTable()[(size_t) i].group == g && (sec < 0 || sectionOf (i) == sec) && ! locks[(size_t) i]) return false; return true; }
void ChoralisProcessor::storeMorph (int s) { morphSlots[(size_t) s] = capture(); morphSet[(size_t) s] = true; }
void ChoralisProcessor::clearMorph() { morphSet.fill (false); }
void ChoralisProcessor::morphRandom() { for (int s = 0; s < 4; ++s) if (! morphSet[(size_t) s]) { Patch p = capture(); choralis::randomise (p, RandomScope::Global, -1, (uint32_t) rnd.nextInt (0x7FFFFFFF), locks, 0.7f); morphSlots[(size_t) s] = p; morphSet[(size_t) s] = true; } params[G::MorphX]->setPlainNotifying (rnd.nextFloat()); params[G::MorphY]->setPlainNotifying (rnd.nextFloat()); }
void ChoralisProcessor::toggleAB() { Patch now = capture(); if (! abInit) { abOther = now; abInit = true; } applyPatch (abOther); presets.setCurrent (abOther.name, abOther.category); abOther = now; abIsB = ! abIsB; }
void ChoralisProcessor::copyAB() { abOther = capture(); abInit = true; }
int ChoralisProcessor::ccFor (int i) const { for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c] == i) return c; return -1; }
void ChoralisProcessor::clearCc (int i) { for (auto& c : ccMap) if (c == i) c = -1; }
void ChoralisProcessor::setCurrentProgram (int i) { if (i == program || i < 0 || i >= getNumPrograms()) return; program = i; applyPatch (factoryPatch (i)); presets.setCurrent (factoryInfo (i).name, factoryInfo (i).category); }

void ChoralisProcessor::getStateInformation (juce::MemoryBlock& out) {
    juce::XmlElement x ("CHORALIS"); x.setAttribute ("version", kStateVersion); x.setAttribute ("program", program.load()); x.setAttribute ("scale", (double) uiScale); auto text = [&] (const char* tag, const Patch& p) { x.createNewChildElement (tag)->addTextElement (writePatch (p)); };
    text ("PATCH", capture()); x.setAttribute ("isB", abIsB); if (abInit) text ("AB", abOther); for (int s = 0; s < 4; ++s) if (morphSet[(size_t) s]) text (("MORPH" + juce::String (s)).toRawUTF8(), morphSlots[(size_t) s]);
    auto* cc = x.createNewChildElement ("MIDILEARN"); for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c] >= 0) { auto* m = cc->createNewChildElement ("MAP"); m->setAttribute ("cc", c); m->setAttribute ("param", juce::String (paramTable()[(size_t) ccMap[(size_t) c].load()].id)); }
    juce::StringArray lk; for (int i = 0; i < kParams; ++i) if (locks[(size_t) i]) lk.add (paramTable()[(size_t) i].id); x.createNewChildElement ("LOCKS")->addTextElement (lk.joinIntoString (" ")); copyXmlToBinary (x, out);
}
void ChoralisProcessor::setStateInformation (const void* d, int n) {
    const auto x = getXmlFromBinary (d, n); if (! x || ! x->hasTagName ("CHORALIS")) return; auto text = [&] (const juce::String& tag, Patch& p) { auto* e = x->getChildByName (tag); return e && readPatch (e->getAllSubText().toStdString(), p); };
    Patch p; if (text ("PATCH", p)) { lastX = p.v[G::MorphX]; lastY = p.v[G::MorphY]; applyPatch (p, false); presets.setCurrent (p.name, p.category); } program = juce::jlimit (0, getNumPrograms() - 1, x->getIntAttribute ("program", 140)); uiScale = juce::jlimit (0.5f, 1.5f, (float) x->getDoubleAttribute ("scale", 1.0));
    abIsB = x->getBoolAttribute ("isB"); abInit = text ("AB", abOther); for (int s = 0; s < 4; ++s) { Patch m; if ((morphSet[(size_t) s] = text ("MORPH" + juce::String (s), m))) morphSlots[(size_t) s] = m; }
    for (auto& c : ccMap) c = -1; if (auto* cc = x->getChildByName ("MIDILEARN")) for (auto* m : cc->getChildIterator()) { const int c = m->getIntAttribute ("cc", -1), i = findParam (m->getStringAttribute ("param").toStdString()); if (c >= 0 && c < 128 && i >= 0) ccMap[(size_t) c] = i; }
    locks.reset(); if (auto* l = x->getChildByName ("LOCKS")) for (auto& s : juce::StringArray::fromTokens (l->getAllSubText(), " ", "")) if (const int i = findParam (s.toStdString()); i >= 0) locks[(size_t) i] = true;
}
juce::AudioProcessorEditor* ChoralisProcessor::createEditor() { return new ChoralisEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChoralisProcessor(); }
