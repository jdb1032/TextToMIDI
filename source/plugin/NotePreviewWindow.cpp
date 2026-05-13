#include "NotePreviewWindow.h"
#include <iomanip>
#include <sstream>

// ── ContentComponent ──────────────────────────────────────────────────────────

NotePreviewWindow::ContentComponent::ContentComponent()
{
    m_display.setMultiLine(true, false);
    m_display.setReadOnly(true);
    m_display.setScrollbarsShown(true);
    m_display.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
    m_display.setColour(juce::TextEditor::backgroundColourId,  juce::Colour(0xff1e1e1e));
    m_display.setColour(juce::TextEditor::textColourId,        juce::Colour(0xffd4d4d4));
    m_display.setColour(juce::TextEditor::outlineColourId,     juce::Colour(0xff444444));
    addAndMakeVisible(m_display);
    setSize(680, 400);
}

void NotePreviewWindow::ContentComponent::setContent(const std::string& text)
{
    m_display.setText(text, juce::dontSendNotification);
    m_display.moveCaretToTop(false);
}

void NotePreviewWindow::ContentComponent::resized()
{
    m_display.setBounds(getLocalBounds().reduced(4));
}

// ── NotePreviewWindow ─────────────────────────────────────────────────────────

NotePreviewWindow::NotePreviewWindow(const std::vector<PluginProcessor::NoteDebugInfo>& debugInfo)
    : DocumentWindow("Note Preview — Text To MIDI",
                     juce::Colour(0xff2d2d2d),
                     DocumentWindow::closeButton | DocumentWindow::minimiseButton)
{
    m_content = new ContentComponent();
    setContentOwned(m_content, true);

    setResizable(true, false);
    setTopLeftPosition(100, 100);

    refresh(debugInfo);
    setVisible(true);
}

void NotePreviewWindow::refresh(const std::vector<PluginProcessor::NoteDebugInfo>& debugInfo)
{
    if (m_content)
        m_content->setContent(buildTableText(debugInfo).toStdString());
}

juce::String NotePreviewWindow::buildTableText(
    const std::vector<PluginProcessor::NoteDebugInfo>& info)
{
    if (info.empty())
        return "No notes generated yet. Type text and click Generate.";

    std::ostringstream out;

    // ── Summary line ──────────────────────────────────────────────────────────
    double totalBeats = 0.0;
    for (const auto& d : info)
        totalBeats = std::max(totalBeats, d.note.startBeat + d.note.durationBeats);

    out << info.size() << " notes  |  "
        << std::fixed << std::setprecision(2) << totalBeats << " beats\n\n";

    // ── Header ────────────────────────────────────────────────────────────────
    out << std::left
        << std::setw(14) << "Word"
        << std::setw(6)  << "MIDI"
        << std::setw(6)  << "Note"
        << std::setw(8)  << "Beat"
        << std::setw(8)  << "Dur"
        << std::setw(6)  << "Vel"
        << std::setw(5)  << "Syl"
        << std::setw(7)  << "Punct"
        << std::setw(8)  << "Motif"
        << "Flags\n";
    out << std::string(74, '-') << "\n";

    // ── Rows ──────────────────────────────────────────────────────────────────
    for (const auto& d : info)
    {
        const auto& tok  = d.token;
        const auto& note = d.note;

        // Word (truncated to 13 chars so columns stay aligned)
        std::string word = tok.text;
        if (static_cast<int>(word.size()) > 13) word = word.substr(0, 12) + "~";

        // Flags column
        std::string flags;
        if (tok.repeated)    flags += "repeat ";
        if (tok.capitalized) flags += "CAPS ";
        if (note.staccato)   flags += "staccato ";
        if (tok.length <= 2) flags += "filler";
        if (flags.empty())   flags = "-";

        // Punctuation display
        std::string punct = (tok.punctuationAfter != '\0')
                            ? std::string(1, tok.punctuationAfter)
                            : "-";

        // Motif column: blank for first occurrence, "var-N" for repeats
        std::string motif = note.motifLabel.empty() ? "-" : note.motifLabel;

        out << std::left
            << std::setw(14) << word
            << std::setw(6)  << note.midiPitch
            << std::setw(6)  << midiPitchToName(note.midiPitch).toStdString()
            << std::setw(8)  << std::fixed << std::setprecision(2) << note.startBeat
            << std::setw(8)  << note.durationBeats
            << std::setw(6)  << note.velocity
            << std::setw(5)  << tok.syllables
            << std::setw(7)  << punct
            << std::setw(8)  << motif
            << flags
            << "\n";
    }

    return juce::String(out.str());
}

juce::String NotePreviewWindow::midiPitchToName(int pitch)
{
    static const char* names[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    int octave = (pitch / 12) - 1;
    return juce::String(names[pitch % 12]) + juce::String(octave);
}
