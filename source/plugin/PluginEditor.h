#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "NotePreviewWindow.h"
#include "ScaleLibrary.h"
#include <array>

class PluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // ── Drag zone ─────────────────────────────────────────────────────────────
    class MidiDragZone : public juce::Component
    {
    public:
        explicit MidiDragZone(PluginProcessor& p);
        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e)   override;

    private:
        PluginProcessor& m_processor;
        bool             m_dragging { false };
        bool             m_hovered  { false };

        void mouseEnter(const juce::MouseEvent&) override { m_hovered = true;  repaint(); }
        void mouseExit(const juce::MouseEvent&)  override { m_hovered = false; repaint(); }
    };

    // ── Data ──────────────────────────────────────────────────────────────────
    PluginProcessor& m_processor;

    // Current scale state (mirrors processor state for UI display)
    int              m_rootSemitone       { 0 };
    std::vector<int> m_scaleIntervals     { 0, 2, 4, 5, 7, 9, 11 };
    bool             m_scaleEditorVisible { false };

    // ── Widgets ───────────────────────────────────────────────────────────────
    juce::TextEditor  m_textEditor;
    juce::TextButton  m_generateButton  { "Generate" };
    juce::TextButton  m_previewButton   { "Preview"  };
    MidiDragZone      m_dragZone;
    juce::Label       m_statusLabel;

    // Scale row
    juce::ComboBox   m_rootComboBox;
    juce::ComboBox   m_scaleTypeComboBox;
    juce::TextButton m_scaleEditButton { "Edit" };

    // 12 chromatic note toggle buttons (index 0=C, 1=C#, ... 11=B)
    std::array<juce::TextButton, 12> m_noteButtons;

    // Tempo row
    juce::TextButton m_followDawButton { "Follow DAW" };
    juce::Label      m_bpmLabel;
    juce::Slider     m_bpmSlider;

    std::unique_ptr<NotePreviewWindow> m_previewWindow;

    // ── Helpers ───────────────────────────────────────────────────────────────
    void onGenerate();
    void onPreview();
    void onScalePresetChanged();
    void onRootChanged();
    void onNoteToggled(int semitone);
    void onFollowDawToggled();
    void onBpmChanged();

    // Sync toggle button visuals to current m_rootSemitone + m_scaleIntervals
    void updateNoteButtons();
    // Set combo to matching preset or "Custom"
    void updatePresetCombo();
    // Push current scale config to processor and regenerate
    void applyScaleAndRegenerate();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
