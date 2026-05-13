#include "TextPipeline.h"
#include "DynamicsEngine.h"
#include "RhythmEngine.h"
#include "Tokenizer.h"

TextPipeline::TextPipeline(const PitchEngine::Config& pitchConfig)
    : m_pitchConfig(pitchConfig)
{
}

std::vector<MusicNote> TextPipeline::process(const std::string& text)
{
    Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(text);
    if (tokens.empty()) return {};

    RhythmEngine  rhythmEngine;
    PitchEngine   pitchEngine(m_pitchConfig);
    DynamicsEngine dynamicsEngine;

    auto rhythmData  = rhythmEngine.process(tokens);
    auto pitches     = pitchEngine.process(tokens);
    auto velocities  = dynamicsEngine.process(tokens);

    std::vector<MusicNote> notes;
    notes.reserve(tokens.size());

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        MusicNote note{};
        note.startBeat    = rhythmData[i].startBeat;
        note.durationBeats = rhythmData[i].noteDuration;
        note.midiPitch    = pitches[i];
        note.velocity     = velocities[i];
        note.staccato     = (tokens[i].punctuationAfter == ','
                          || tokens[i].punctuationAfter == ';');
        notes.push_back(note);
    }

    return notes;
}
