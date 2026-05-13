#include "PluginEditor.h"

// ── MidiDragZone ──────────────────────────────────────────────────────────────

PluginEditor::MidiDragZone::MidiDragZone(PluginProcessor& p)
    : m_processor(p)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void PluginEditor::MidiDragZone::paint(juce::Graphics& g)
{
    bool hasNotes = m_processor.getNoteCount() > 0;

    juce::Colour bg = m_hovered && hasNotes
        ? juce::Colour(0xff3a7a3a)
        : juce::Colour(0xff2a4a2a);
    juce::Colour border = hasNotes
        ? juce::Colour(0xff4caf50)
        : juce::Colour(0xff444444);
    juce::Colour text = hasNotes
        ? juce::Colour(0xff4caf50)
        : juce::Colour(0xff666666);

    g.setColour(bg);
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f);
    g.setColour(border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f, 1.0f);

    g.setColour(text);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("Drag to DAW", getLocalBounds(), juce::Justification::centred, false);
}

void PluginEditor::MidiDragZone::mouseDown(const juce::MouseEvent& /*e*/)
{
    m_dragging = false;
}

void PluginEditor::MidiDragZone::mouseDrag(const juce::MouseEvent& e)
{
    if (m_dragging || m_processor.getNoteCount() == 0) return;
    if (e.getDistanceFromDragStart() < 5) return;

    m_dragging = true;

    auto tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                        .getChildFile("TextToMIDI_" + juce::String(juce::Time::currentTimeMillis()) + ".mid");

    m_processor.exportToMidiFile(tempFile);

    if (tempFile.existsAsFile())
    {
        juce::StringArray files;
        files.add(tempFile.getFullPathName());
        juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false, this);
    }
}

void PluginEditor::MidiDragZone::mouseUp(const juce::MouseEvent& /*e*/)
{
    m_dragging = false;
}

// ── PluginEditor ──────────────────────────────────────────────────────────────

PluginEditor::PluginEditor(PluginProcessor& processor)
    : AudioProcessorEditor(&processor), m_processor(processor), m_dragZone(processor)
{
    // Text editor
    m_textEditor.setMultiLine(true, true);
    m_textEditor.setReturnKeyStartsNewLine(true);
    m_textEditor.setScrollbarsShown(true);
    m_textEditor.setReadOnly(false);
    m_textEditor.setCaretVisible(true);
    m_textEditor.setText(processor.getCurrentText(), juce::dontSendNotification);
    m_textEditor.setFont(juce::FontOptions(15.0f));
    addAndMakeVisible(m_textEditor);

    // Generate button
    m_generateButton.onClick = [this] { onGenerate(); };
    addAndMakeVisible(m_generateButton);

    // Preview button
    m_previewButton.onClick = [this] { onPreview(); };
    addAndMakeVisible(m_previewButton);

    // Drag zone
    addAndMakeVisible(m_dragZone);

    // Status label
    m_statusLabel.setJustificationType(juce::Justification::centredLeft);
    m_statusLabel.setFont(juce::FontOptions(12.0f));
    int noteCount = processor.getNoteCount();
    if (noteCount > 0)
        m_statusLabel.setText(juce::String(noteCount) + " notes ready",
                              juce::dontSendNotification);
    else
        m_statusLabel.setText("Type text above, then click Generate",
                              juce::dontSendNotification);
    addAndMakeVisible(m_statusLabel);

    setSize(520, 300);
    setResizable(true, true);
}

PluginEditor::~PluginEditor()
{
    // Ensure the preview window doesn't outlive its owner
    m_previewWindow.reset();
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced(10);

    // Bottom row: [Generate 110] [Preview 70] [Drag zone 110] [status ...]
    auto bottomRow = area.removeFromBottom(30);
    m_generateButton.setBounds(bottomRow.removeFromLeft(110));
    bottomRow.removeFromLeft(6);
    m_previewButton.setBounds(bottomRow.removeFromLeft(70));
    bottomRow.removeFromLeft(6);
    m_dragZone.setBounds(bottomRow.removeFromLeft(110));
    bottomRow.removeFromLeft(8);
    m_statusLabel.setBounds(bottomRow);

    area.removeFromBottom(8);
    m_textEditor.setBounds(area);
}

void PluginEditor::onGenerate()
{
    auto text = m_textEditor.getText().toStdString();
    if (text.empty()) return;

    m_processor.regenerate(text);

    int count = m_processor.getNoteCount();
    m_statusLabel.setText(juce::String(count) + " notes ready — drag zone active",
                          juce::dontSendNotification);
    m_dragZone.repaint();

    // Auto-refresh the preview window if it's open
    if (m_previewWindow != nullptr && m_previewWindow->isVisible())
        m_previewWindow->refresh(m_processor.getDebugInfo());
}

void PluginEditor::onPreview()
{
    if (m_previewWindow == nullptr)
    {
        m_previewWindow = std::make_unique<NotePreviewWindow>(m_processor.getDebugInfo());
    }
    else
    {
        m_previewWindow->refresh(m_processor.getDebugInfo());
        m_previewWindow->setVisible(true);
        m_previewWindow->toFront(true);
    }
}
