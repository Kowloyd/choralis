#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Core/Params/ParamTable.h"
// Host-visible parameter backed by the framework-free table in Core/Params.
class ChoralisParameter final : public juce::RangedAudioParameter {
public:
    explicit ChoralisParameter (int i) : RangedAudioParameter (juce::ParameterID { info (i).id, 1 }, info (i).name, juce::AudioProcessorParameterWithIDAttributes().withAutomatable (info (i).automatable)),
        index (i), meta (info (i)), range (meta.min, meta.max, [this] (float, float, float n) { return meta.toPlain (n); }, [this] (float, float, float v) { return meta.toNorm (v); }, [this] (float, float, float v) { return meta.clamp (v); }), value (meta.def) {}
    float plain() const { return value.load (std::memory_order_relaxed); }
    void setPlainNotifying (float v) { const float n = meta.toNorm (v); if (std::abs (n - getValue()) > 1.0e-7f) setValueNotifyingHost (n); }
    float getValue() const override { return meta.toNorm (plain()); }
    void setValue (float n) override { value.store (meta.toPlain (n), std::memory_order_relaxed); }
    float getDefaultValue() const override { return meta.toNorm (meta.def); }
    int getNumSteps() const override { return meta.steps() > 0 ? meta.steps() : juce::AudioProcessor::getDefaultNumParameterSteps(); }
    bool isDiscrete() const override { return meta.steps() > 0; }
    bool isBoolean() const override { return meta.kind == choralis::Kind::Bool; }
    juce::String getText (float n, int len) const override { const juce::String s = juce::String (meta.text (meta.toPlain (n))).trim(); return len > 0 ? s.substring (0, len) : s; }
    float getValueForText (const juce::String& t) const override {
        for (int i = 0; i < (int) meta.choices.size(); ++i) if (t.trim().equalsIgnoreCase (juce::String (meta.choices[(size_t) i]))) return meta.toNorm ((float) i);
        if (isBoolean()) return t.trim().equalsIgnoreCase ("on") ? 1.0f : t.getFloatValue();
        if (meta.unit == "note") for (int n = 0; n < 128; ++n) if (t.trim().equalsIgnoreCase (juce::String (choralis::noteName (n)))) return meta.toNorm ((float) n);
        if (meta.unit == "vowel") { const int v = juce::String ("AEIOU").indexOfChar (juce::CharacterFunctions::toUpperCase (t.trim()[0])); if (v >= 0) return meta.toNorm ((float) v + (t.containsChar ('%') ? t.fromFirstOccurrenceOf (" ", false, false).getFloatValue() / 100.0f : 0.0f)); }
        const float f = t.getFloatValue(); return meta.toNorm (t.containsChar ('%') ? f / 100.0f : f); }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    const int index; const choralis::ParamInfo& meta;
private:
    static const choralis::ParamInfo& info (int i) { return choralis::paramTable()[(size_t) i]; }
    juce::NormalisableRange<float> range; std::atomic<float> value;
};
