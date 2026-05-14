#include "TextPipeline.h"
#include "DynamicsEngine.h"
#include "PhraseEngine.h"
#include "RhythmEngine.h"
#include "Tokenizer.h"
#include <algorithm>
#include <numeric>

TextPipeline::TextPipeline(const PitchEngine::Config& pitchConfig, const CmuDict& cmuDict)
    : m_pitchConfig(pitchConfig), m_cmuDict(cmuDict)
{
}

double TextPipeline::stressWeight(int stress)
{
    switch (stress)
    {
        case 1:  return 1.5;  // primary:   longer, louder
        case 2:  return 1.2;  // secondary: moderate
        default: return 0.7;  // unstressed: shorter, quieter
    }
}

int TextPipeline::clampedNeighbor(int anchor, int semitoneDelta) const
{
    return std::clamp(anchor + semitoneDelta,
                      m_pitchConfig.rangeLow,
                      m_pitchConfig.rangeHigh);
}

PipelineOutput TextPipeline::process(const std::string& text)
{
    Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(text);
    if (tokens.empty()) return {};

    PhraseEngine   phraseEngine;
    RhythmEngine   rhythmEngine;
    PitchEngine    pitchEngine(m_pitchConfig);
    DynamicsEngine dynamicsEngine;

    auto arcs       = phraseEngine.process(tokens);
    auto rhythmData = rhythmEngine.process(tokens);
    auto pitches    = pitchEngine.process(tokens, arcs);
    auto velocities = dynamicsEngine.process(tokens);
    const auto& motifLabels = pitchEngine.getMotifLabels();

    PipelineOutput result;
    result.tokens = tokens;
    result.notes.reserve(tokens.size() * 2);
    result.sourceTokenIndex.reserve(tokens.size() * 2);

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const auto& tok       = tokens[i];
        int         anchor    = pitches[i];
        int         baseVel   = velocities[i];
        double      startBeat = rhythmData[i].startBeat;
        double      totalDur  = rhythmData[i].noteDuration;
        bool        punctStaccato = (tok.punctuationAfter == ','
                                  || tok.punctuationAfter == ';'
                                  || tok.punctuationAfter == '!');
        std::string motif = (i < motifLabels.size()) ? motifLabels[i] : "";

        auto syllables = m_cmuDict.getSyllables(tok.text);
        auto phonemes  = m_cmuDict.getPhonemes(tok.text);

        // ── Phoneme-based articulation ────────────────────────────────────────
        bool startsWithFricOrAff = !phonemes.empty()
            && (CmuDict::isFricative(phonemes.front())
             || CmuDict::isAffricate(phonemes.front()));

        bool endsWithPlosive = !phonemes.empty()
            && CmuDict::isPlosive(phonemes.back());

        if (syllables.size() <= 1)
        {
            // ── Single note (word not in dict, or monosyllable) ───────────────
            MusicNote note;
            note.startBeat     = startBeat;
            note.durationBeats = totalDur;
            note.midiPitch     = anchor;
            note.velocity      = baseVel;
            note.staccato      = punctStaccato || endsWithPlosive;
            note.motifLabel    = motif;
            note.sylIndex      = 0;

            if (!syllables.empty())
            {
                // Monosyllable from CMU: apply stress-based dynamics
                note.vowelPhoneme = syllables[0].vowelPhoneme;
                note.stressLevel  = syllables[0].stress;
                if (syllables[0].stress == 1)
                    note.velocity = std::clamp(note.velocity + 10, 20, 120);
            }

            if (startsWithFricOrAff)
            {
                note.accent   = true;
                note.velocity = std::clamp(note.velocity + 10, 20, 120);
            }

            result.notes.push_back(note);
            result.sourceTokenIndex.push_back(i);
        }
        else
        {
            // ── Multi-syllable expansion ──────────────────────────────────────
            // Distribute totalDur proportionally across syllables by stress weight
            double totalWeight = 0.0;
            for (const auto& syl : syllables)
                totalWeight += stressWeight(syl.stress);

            double sylStart = startBeat;

            for (std::size_t s = 0; s < syllables.size(); ++s)
            {
                const auto& syl    = syllables[s];
                double      weight = stressWeight(syl.stress);
                double      dur    = std::max(0.125, totalDur * (weight / totalWeight));
                bool        isLast = (s == syllables.size() - 1);

                MusicNote note;
                note.startBeat     = sylStart;
                note.durationBeats = dur;
                note.vowelPhoneme  = syl.vowelPhoneme;
                note.stressLevel   = syl.stress;
                note.sylIndex      = static_cast<int>(s);
                // Motif label only on the first syllable (it's the word's identity note)
                note.motifLabel    = (s == 0) ? motif : "";
                note.staccato      = punctStaccato || (isLast && endsWithPlosive);

                // ── Pitch ─────────────────────────────────────────────────────
                // Primary stress: anchor pitch (word's hash-identity note)
                // Secondary: one semitone below (close relative)
                // Unstressed: two semitones below (neighbor tone — creates speech-like motion)
                int pitch;
                switch (syl.stress)
                {
                    case 1:  pitch = anchor;                          break;
                    case 2:  pitch = clampedNeighbor(anchor, -1);    break;
                    default: pitch = clampedNeighbor(anchor, -2);    break;
                }
                note.midiPitch = pitch;

                // ── Velocity ──────────────────────────────────────────────────
                int vel = baseVel;
                if (syl.stress == 1)      vel += 15;
                else if (syl.stress == 2) vel += 5;
                else                      vel -= 12;
                // Fricative/affricate onset: boost first syllable only
                if (s == 0 && startsWithFricOrAff)
                {
                    vel += 10;
                    note.accent = true;
                }
                note.velocity = std::clamp(vel, 20, 120);

                result.notes.push_back(note);
                result.sourceTokenIndex.push_back(i);

                sylStart += dur;
            }
        }
    }

    return result;
}
