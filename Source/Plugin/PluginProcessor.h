#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Core/ChoralisEngine.h"
#include "../Core/Presets/Patch.h"
#include "ChoralisParameter.h"
#include "PresetManager.h"

class ChoralisProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    ChoralisProcessor(); ~ChoralisProcessor() override;
    void prepareToPlay (double, int) override; void releaseResources() override {} void reset() override { resetReq = true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CHORALIS"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } bool isMidiEffect() const override { return false; } bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 20.0; }
    // Host program list = factory bank
    int getNumPrograms() override { return choralis::factoryCount(); } int getCurrentProgram() override { return juce::jlimit (0, getNumPrograms() - 1, program.load()); }
    void setCurrentProgram (int) override; const juce::String getProgramName (int i) override { return choralis::factoryInfo (i).name; } void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;

    // ---- message-thread API used by the GUI -----------------------------------------------
    ChoralisParameter& param (int i) { return *params[(size_t) i]; } float value (int i) const { return params[(size_t) i]->plain(); }
    choralis::Patch capture() const; void applyPatch (const choralis::Patch&, bool keepSession = true);
    choralis::ModSlot slot (int i) const; void setSlot (int i, choralis::ModSlot); int assignMod (int source, int target, float depth);       // returns slot or -1 when full
    void randomise (choralis::RandomScope, int section); bool locked (int i) const { return locks[(size_t) i]; } void setLocked (int i, bool b) { locks[(size_t) i] = b; } void lockGroup (choralis::Group, int section, bool); bool groupLocked (choralis::Group, int section) const;
    void storeMorph (int slot); void clearMorph(); bool morphUsed (int s) const { return morphSet[(size_t) s]; } void morphRandom();
    void toggleAB(); bool isB() const { return abIsB; } void copyAB();
    void startLearn (int index) { learn = index; } int learning() const { return learn; } int ccFor (int index) const; void clearCc (int index);
    const choralis::ChoralisEngine::Status& status() const { return engine.status(); }
    juce::MidiKeyboardState keyboard; PresetManager presets; juce::String lastTouched; std::atomic<float> cpu { 0 }; float uiScale = 1.0f; void panic() { panicReq = true; }
private:
    void timerCallback() override; void applyMorph (float x, float y);
    std::vector<ChoralisParameter*> params; choralis::ChoralisEngine engine; choralis::ParamArray base {}; choralis::ModSlots slots {};
    struct AtomicSlot { std::atomic<int> source { 0 }, target { -1 }; std::atomic<float> depth { 0 }; }; std::array<AtomicSlot, choralis::kModSlots> shared;
    std::array<choralis::MidiEvent, 2048> events; choralis::LockSet locks; std::array<choralis::Patch, 4> morphSlots; std::array<bool, 4> morphSet {}; float lastX = 0, lastY = 0; choralis::Patch abOther; bool abIsB = false, abInit = false;
    std::array<std::atomic<int>, 128> ccMap; std::array<std::atomic<int>, 128> ccValue; std::atomic<int> lastCc { -1 }; std::atomic<int> learn { -1 }; std::atomic<bool> resetReq { false }, panicReq { false }; std::atomic<int> program { 140 }; juce::Random rnd;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoralisProcessor)
};
