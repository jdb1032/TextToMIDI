#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "NotePreviewWindow.h"

class PluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // Drag zone: drag it to the DAW timeline to export a .mid file
    class MidiDragZone : public juce::Component
    {
    public:
        explicit MidiDragZone(PluginProcessor& p);

        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;

    private:
        PluginProcessor& m_processor;
        bool             m_dragging { false };
        bool             m_hovered  { false };

        void mouseEnter(const juce::MouseEvent&) override { m_hovered = true;  repaint(); }
        void mouseExit(const juce::MouseEvent&)  override { m_hovered = false; repaint(); }
    };

    PluginProcessor& m_processor;

    juce::TextEditor  m_textEditor;
    juce::TextButton  m_generateButton  { "Generate" };
    juce::TextButton  m_previewButton   { "Preview" };
    MidiDragZone      m_dragZone;
    juce::Label       m_statusLabel;

    std::unique_ptr<NotePreviewWindow> m_previewWindow;

    void onGenerate();
    void onPreview();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
