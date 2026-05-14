#pragma once
#include <JuceHeader.h>
#include "CmuDict.h"
#include "TextPipeline.h"
#include "Tokenizer.h"
#include <atomic>
#include <string>
#include <vector>

class PluginProcessor : public juce::AudioProcessor
{
public:
    // Combines token + note for the preview window (message-thread only)
    struct NoteDebugInfo
    {
        WordToken  token;
        MusicNote  note;
    };

    PluginProcessor();
    ~PluginProcessor() override;

    // Called from the message thread (editor Generate button or state restore)
    void regenerate(const std::string& text);

    // Exports the current sequence to a standard MIDI file (message thread)
    void exportToMidiFile(const juce::File& file) const;

    // ── Getters ──────────────────────────────────────────────────────────────
    juce::String                       getCurrentText()    const { return m_currentText; }
    int                                getNoteCount()      const { return m_noteCount.load(); }
    const std::vector<NoteDebugInfo>&  getDebugInfo()      const { return m_debugInfo; }

    const PitchEngine::Config& getPitchConfig()    const { return m_pitchConfig; }
    bool                       getFollowDawTempo() const { return m_followDawTempo.load(); }
    float                      getManualBpm()      const { return m_manualBpm.load(); }

    // ── Setters (message thread only) ────────────────────────────────────────
    void setPitchConfig(const PitchEngine::Config& cfg) { m_pitchConfig = cfg; }
    void setFollowDawTempo(bool follow)  { m_followDawTempo.store(follow); }
    void setManualBpm(float bpm)         { m_manualBpm.store(bpm); }

    // ── AudioProcessor interface ──────────────────────────────────────────────
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool                        hasEditor()    const override { return true; }

    const juce::String getName()       const override { return JucePlugin_Name; }
    bool               acceptsMidi()   const override { return false; }
    bool               producesMidi()  const override { return true; }
    bool               isMidiEffect()  const override { return false; }
    double             getTailLengthSeconds() const override { return 0.0; }

    int  getNumPrograms()    override { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    struct TimedEvent
    {
        double            beatTime;
        juce::MidiMessage message;
    };

    void buildEvents(const std::vector<MusicNote>& notes);

    // CMU Pronouncing Dictionary — loaded once at startup, query-only thereafter
    CmuDict                  m_cmuDict;

    // Pipeline config — message thread only, read by regenerate()
    PitchEngine::Config      m_pitchConfig;

    // Tempo — written from message thread, read from audio thread
    std::atomic<bool>        m_followDawTempo { true };
    std::atomic<float>       m_manualBpm      { 120.0f };
    // Last DAW BPM seen in processBlock — read by exportToMidiFile on message thread
    mutable std::atomic<float> m_lastDawBpm   { 120.0f };

    juce::String             m_currentText;
    std::atomic<int>         m_noteCount { 0 };

    // Debug info — written and read on message thread only, no locking needed
    std::vector<NoteDebugInfo> m_debugInfo;

    mutable juce::SpinLock   m_eventsLock;
    std::vector<TimedEvent>  m_events;  // sorted by beatTime; protected by m_eventsLock

    // Transport tracking (audio thread only — no locking needed)
    bool   m_wasPlaying      { false };
    double m_lastPpqPosition { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
