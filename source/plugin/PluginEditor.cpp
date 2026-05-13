#include "PluginEditor.h"
#include <algorithm>

// ── MidiDragZone ──────────────────────────────────────────────────────────────

PluginEditor::MidiDragZone::MidiDragZone(PluginProcessor& p)
    : m_processor(p)
{
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void PluginEditor::MidiDragZone::paint(juce::Graphics& g)
{
    bool hasNotes = m_processor.getNoteCount() > 0;

    juce::Colour bg     = m_hovered && hasNotes ? juce::Colour(0xff3a7a3a) : juce::Colour(0xff2a4a2a);
    juce::Colour border = hasNotes ? juce::Colour(0xff4caf50) : juce::Colour(0xff444444);
    juce::Colour text   = hasNotes ? juce::Colour(0xff4caf50) : juce::Colour(0xff666666);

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
    // Read initial state from processor
    {
        const auto& cfg = processor.getPitchConfig();
        m_rootSemitone   = cfg.rootMidi - 60; // rootMidi is always in [60,71]
        if (m_rootSemitone < 0) m_rootSemitone += 12;
        m_scaleIntervals = cfg.scaleIntervals;
    }

    // ── Text editor ──────────────────────────────────────────────────────────
    m_textEditor.setMultiLine(true, true);
    m_textEditor.setReturnKeyStartsNewLine(true);
    m_textEditor.setScrollbarsShown(true);
    m_textEditor.setReadOnly(false);
    m_textEditor.setCaretVisible(true);
    m_textEditor.setText(processor.getCurrentText(), juce::dontSendNotification);
    m_textEditor.setFont(juce::FontOptions(15.0f));
    addAndMakeVisible(m_textEditor);

    // ── Generate / Preview / Drag ─────────────────────────────────────────────
    m_generateButton.onClick = [this] { onGenerate(); };
    addAndMakeVisible(m_generateButton);

    m_previewButton.onClick = [this] { onPreview(); };
    addAndMakeVisible(m_previewButton);

    addAndMakeVisible(m_dragZone);

    // ── Status label ─────────────────────────────────────────────────────────
    m_statusLabel.setJustificationType(juce::Justification::centredLeft);
    m_statusLabel.setFont(juce::FontOptions(12.0f));
    {
        int n = processor.getNoteCount();
        m_statusLabel.setText(n > 0 ? juce::String(n) + " notes ready"
                                    : "Type text above, then click Generate",
                              juce::dontSendNotification);
    }
    addAndMakeVisible(m_statusLabel);

    // ── Scale row ─────────────────────────────────────────────────────────────
    // Root note
    for (int i = 0; i < 12; ++i)
        m_rootComboBox.addItem(kNoteNames[i], i + 1);
    m_rootComboBox.setSelectedId(m_rootSemitone + 1, juce::dontSendNotification);
    m_rootComboBox.onChange = [this] { onRootChanged(); };
    addAndMakeVisible(m_rootComboBox);

    // Scale type (presets + Custom)
    for (int i = 0; i < static_cast<int>(kScalePresets.size()); ++i)
        m_scaleTypeComboBox.addItem(kScalePresets[i].name, i + 1);
    m_scaleTypeComboBox.addSeparator();
    m_scaleTypeComboBox.addItem("Custom", static_cast<int>(kScalePresets.size()) + 1);
    updatePresetCombo();
    m_scaleTypeComboBox.onChange = [this] { onScalePresetChanged(); };
    addAndMakeVisible(m_scaleTypeComboBox);

    // Edit toggle button
    m_scaleEditButton.setClickingTogglesState(true);
    m_scaleEditButton.onClick = [this]
    {
        m_scaleEditorVisible = m_scaleEditButton.getToggleState();
        resized();
        repaint();
    };
    addAndMakeVisible(m_scaleEditButton);

    // Note toggle buttons (C through B)
    for (int i = 0; i < 12; ++i)
    {
        m_noteButtons[i].setButtonText(kNoteNames[i]);
        m_noteButtons[i].setClickingTogglesState(false);
        m_noteButtons[i].onClick = [this, i] { onNoteToggled(i); };
        addAndMakeVisible(m_noteButtons[i]);
    }
    updateNoteButtons();

    // ── Tempo row ─────────────────────────────────────────────────────────────
    m_followDawButton.setClickingTogglesState(true);
    m_followDawButton.setToggleState(processor.getFollowDawTempo(), juce::dontSendNotification);
    m_followDawButton.onClick = [this] { onFollowDawToggled(); };
    addAndMakeVisible(m_followDawButton);

    m_bpmLabel.setText("BPM:", juce::dontSendNotification);
    m_bpmLabel.setJustificationType(juce::Justification::centredRight);
    m_bpmLabel.setFont(juce::FontOptions(12.0f));
    addAndMakeVisible(m_bpmLabel);

    m_bpmSlider.setRange(40.0, 240.0, 0.5);
    m_bpmSlider.setValue(static_cast<double>(processor.getManualBpm()), juce::dontSendNotification);
    m_bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    m_bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    m_bpmSlider.onValueChange = [this] { onBpmChanged(); };
    m_bpmSlider.setEnabled(!processor.getFollowDawTempo());
    addAndMakeVisible(m_bpmSlider);

    setSize(520, 420);
    setResizable(true, true);
}

PluginEditor::~PluginEditor()
{
    m_previewWindow.reset();
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced(10);

    // 1. Bottom button row
    auto bottomRow = area.removeFromBottom(30);
    m_generateButton.setBounds(bottomRow.removeFromLeft(110));
    bottomRow.removeFromLeft(6);
    m_previewButton.setBounds(bottomRow.removeFromLeft(70));
    bottomRow.removeFromLeft(6);
    m_dragZone.setBounds(bottomRow.removeFromLeft(110));
    bottomRow.removeFromLeft(8);
    m_statusLabel.setBounds(bottomRow);
    area.removeFromBottom(8);

    // 2. Tempo row
    auto tempoRow = area.removeFromBottom(26);
    m_followDawButton.setBounds(tempoRow.removeFromLeft(100));
    tempoRow.removeFromLeft(8);
    m_bpmLabel.setBounds(tempoRow.removeFromLeft(34));
    tempoRow.removeFromLeft(4);
    m_bpmSlider.setBounds(tempoRow);
    area.removeFromBottom(6);

    // 3. Scale editor (collapsible 12-note toggle row)
    if (m_scaleEditorVisible)
    {
        auto editRow = area.removeFromBottom(28);
        int btnW = editRow.getWidth() / 12;
        for (int i = 0; i < 12; ++i)
        {
            int w = (i == 11) ? editRow.getWidth() : btnW;
            m_noteButtons[i].setBounds(editRow.removeFromLeft(w));
        }
        area.removeFromBottom(4);
    }
    else
    {
        for (auto& btn : m_noteButtons)
            btn.setBounds({});
    }

    // 4. Scale selector row
    auto scaleRow = area.removeFromBottom(26);
    m_rootComboBox.setBounds(scaleRow.removeFromLeft(68));
    scaleRow.removeFromLeft(6);
    m_scaleTypeComboBox.setBounds(scaleRow.removeFromLeft(148));
    scaleRow.removeFromLeft(6);
    m_scaleEditButton.setBounds(scaleRow.removeFromLeft(52));
    area.removeFromBottom(8);

    // 5. Text editor fills remaining space
    m_textEditor.setBounds(area);
}

// ── Generate / Preview ────────────────────────────────────────────────────────

void PluginEditor::onGenerate()
{
    auto text = m_textEditor.getText().toStdString();
    if (text.empty()) return;

    m_processor.regenerate(text);

    int count = m_processor.getNoteCount();
    m_statusLabel.setText(juce::String(count) + " notes ready \xe2\x80\x94 drag zone active",
                          juce::dontSendNotification);
    m_dragZone.repaint();

    if (m_previewWindow != nullptr && m_previewWindow->isVisible())
        m_previewWindow->refresh(m_processor.getDebugInfo());
}

void PluginEditor::onPreview()
{
    if (m_previewWindow == nullptr)
        m_previewWindow = std::make_unique<NotePreviewWindow>(m_processor.getDebugInfo());
    else
    {
        m_previewWindow->refresh(m_processor.getDebugInfo());
        m_previewWindow->setVisible(true);
        m_previewWindow->toFront(true);
    }
}

// ── Scale helpers ─────────────────────────────────────────────────────────────

void PluginEditor::updateNoteButtons()
{
    for (int s = 0; s < 12; ++s)
    {
        // Interval from current root to this semitone
        int interval = (s - m_rootSemitone + 12) % 12;
        bool active  = std::find(m_scaleIntervals.begin(), m_scaleIntervals.end(), interval)
                       != m_scaleIntervals.end();

        m_noteButtons[s].setToggleState(active, juce::dontSendNotification);

        // Root note: always active, darker highlight
        bool isRoot = (interval == 0);
        if (isRoot)
        {
            m_noteButtons[s].setColour(juce::TextButton::buttonColourId,    juce::Colour(0xff1a6a8a));
            m_noteButtons[s].setColour(juce::TextButton::buttonOnColourId,  juce::Colour(0xff1a6a8a));
            m_noteButtons[s].setColour(juce::TextButton::textColourOffId,   juce::Colours::white);
        }
        else if (active)
        {
            m_noteButtons[s].setColour(juce::TextButton::buttonColourId,    juce::Colour(0xff2e7d32));
            m_noteButtons[s].setColour(juce::TextButton::buttonOnColourId,  juce::Colour(0xff2e7d32));
            m_noteButtons[s].setColour(juce::TextButton::textColourOffId,   juce::Colours::white);
        }
        else
        {
            m_noteButtons[s].setColour(juce::TextButton::buttonColourId,    juce::Colour(0xff333333));
            m_noteButtons[s].setColour(juce::TextButton::buttonOnColourId,  juce::Colour(0xff333333));
            m_noteButtons[s].setColour(juce::TextButton::textColourOffId,   juce::Colour(0xff888888));
        }
    }
}

void PluginEditor::updatePresetCombo()
{
    int idx = findPresetIndex(m_scaleIntervals);
    if (idx >= 0)
        m_scaleTypeComboBox.setSelectedId(idx + 1, juce::dontSendNotification);
    else
        m_scaleTypeComboBox.setSelectedId(static_cast<int>(kScalePresets.size()) + 1,
                                          juce::dontSendNotification);
}

void PluginEditor::applyScaleAndRegenerate()
{
    PitchEngine::Config cfg;
    cfg.rootMidi       = 60 + m_rootSemitone;
    cfg.scaleIntervals = m_scaleIntervals;
    cfg.rangeLow       = cfg.rootMidi - 12;
    cfg.rangeHigh      = cfg.rootMidi + 12;

    m_processor.setPitchConfig(cfg);

    auto text = m_textEditor.getText().toStdString();
    if (!text.empty())
    {
        m_processor.regenerate(text);
        int count = m_processor.getNoteCount();
        m_statusLabel.setText(juce::String(count) + " notes ready \xe2\x80\x94 drag zone active",
                              juce::dontSendNotification);
        m_dragZone.repaint();
        if (m_previewWindow != nullptr && m_previewWindow->isVisible())
            m_previewWindow->refresh(m_processor.getDebugInfo());
    }
}

void PluginEditor::onScalePresetChanged()
{
    int id = m_scaleTypeComboBox.getSelectedId();
    int customId = static_cast<int>(kScalePresets.size()) + 1;
    if (id <= 0 || id == customId) return; // "Custom" selected — don't overwrite toggles

    m_scaleIntervals = kScalePresets[id - 1].intervals;
    updateNoteButtons();
    applyScaleAndRegenerate();
}

void PluginEditor::onRootChanged()
{
    int id = m_rootComboBox.getSelectedId();
    if (id <= 0) return;
    m_rootSemitone = id - 1;
    updateNoteButtons();
    applyScaleAndRegenerate();
}

void PluginEditor::onNoteToggled(int semitone)
{
    int interval = (semitone - m_rootSemitone + 12) % 12;
    if (interval == 0) return; // root is always in the scale

    auto it = std::find(m_scaleIntervals.begin(), m_scaleIntervals.end(), interval);
    if (it != m_scaleIntervals.end())
    {
        // Remove — but keep at least 2 notes
        if (m_scaleIntervals.size() > 2)
            m_scaleIntervals.erase(it);
    }
    else
    {
        m_scaleIntervals.push_back(interval);
        std::sort(m_scaleIntervals.begin(), m_scaleIntervals.end());
    }

    updateNoteButtons();
    updatePresetCombo(); // might switch to "Custom"
    applyScaleAndRegenerate();
}

// ── Tempo helpers ─────────────────────────────────────────────────────────────

void PluginEditor::onFollowDawToggled()
{
    bool follow = m_followDawButton.getToggleState();
    m_processor.setFollowDawTempo(follow);
    m_bpmSlider.setEnabled(!follow);
}

void PluginEditor::onBpmChanged()
{
    m_processor.setManualBpm(static_cast<float>(m_bpmSlider.getValue()));
}
