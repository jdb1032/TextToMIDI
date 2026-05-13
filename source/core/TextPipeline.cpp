#include "TextPipeline.h"
#include "DynamicsEngine.h"
#include "PhraseEngine.h"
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

    PhraseEngine   phraseEngine;
    RhythmEngine   rhythmEngine;
    PitchEngine    pitchEngine(m_pitchConfig);
    DynamicsEngine dynamicsEngine;

    auto arcs        = phraseEngine.process(tokens);
    auto rhythmData  = rhythmEngine.process(tokens);
    auto pitches     = pitchEngine.process(tokens, arcs);
    auto velocities  = dynamicsEngine.process(tokens);
    const auto& motifLabels = pitchEngine.getMotifLabels();

    std::vector<MusicNote> notes;
    notes.reserve(tokens.size());

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const auto& tok = tokens[i];
        MusicNote note{};
        note.startBeat     = rhythmData[i].startBeat;
        note.durationBeats = rhythmData[i].noteDuration;
        note.midiPitch     = pitches[i];
        note.velocity      = velocities[i];
        // Staccato: comma, semicolon = short gap; exclamation = punchy accent
        note.staccato      = (tok.punctuationAfter == ','
                           || tok.punctuationAfter == ';'
                           || tok.punctuationAfter == '!');
        note.motifLabel    = (i < motifLabels.size()) ? motifLabels[i] : "";
        notes.push_back(note);
    }

    return notes;
}
