#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Floating popup that shows the full note table after generation.
// Opened via the "Preview" button in PluginEditor; lives until closed or editor is destroyed.
class NotePreviewWindow : public juce::DocumentWindow
{
public:
    explicit NotePreviewWindow(const std::vector<PluginProcessor::NoteDebugInfo>& debugInfo);

    void closeButtonPressed() override { setVisible(false); }

    // Call after a new Generate to refresh the table in place
    void refresh(const std::vector<PluginProcessor::NoteDebugInfo>& debugInfo);

private:
    class ContentComponent : public juce::Component
    {
    public:
        ContentComponent();
        void setContent(const std::string& text);
        void resized() override;

    private:
        juce::TextEditor m_display;
    };

    ContentComponent* m_content = nullptr;

    static juce::String buildTableText(const std::vector<PluginProcessor::NoteDebugInfo>& info);
    static juce::String midiPitchToName(int pitch);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NotePreviewWindow)
};
