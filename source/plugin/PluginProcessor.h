#pragma once
#include <JuceHeader.h>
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

    juce::String                       getCurrentText()    const { return m_currentText; }
    int                                getNoteCount()      const { return m_noteCount.load(); }
    const std::vector<NoteDebugInfo>&  getDebugInfo()      const { return m_debugInfo; }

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

    TextPipeline             m_pipeline;
    juce::String             m_currentText;
    std::atomic<int>         m_noteCount { 0 };

    // Debug info — written and read on message thread only, no locking needed
    std::vector<NoteDebugInfo> m_debugInfo;

    juce::SpinLock           m_eventsLock;
    std::vector<TimedEvent>  m_events;  // sorted by beatTime; protected by m_eventsLock

    // Transport tracking (audio thread only — no locking needed)
    bool   m_wasPlaying      { false };
    double m_lastPpqPosition { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
