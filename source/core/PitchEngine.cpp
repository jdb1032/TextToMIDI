#include "PitchEngine.h"
#include "MotifRegistry.h"
#include <algorithm>
#include <cctype>
#include <functional>
#include <string>

PitchEngine::PitchEngine(const Config& config)
    : m_config(config)
{
}

std::vector<int> PitchEngine::process(const std::vector<WordToken>& tokens,
                                      const std::vector<float>&    phraseArcs)
{
    const bool hasArcs = (phraseArcs.size() == tokens.size());
    const int  n       = static_cast<int>(m_config.scaleIntervals.size());

    MotifRegistry registry;
    m_motifLabels.clear();
    m_motifLabels.reserve(tokens.size());

    std::vector<int> pitches;
    pitches.reserve(tokens.size());

    int prevPitch = m_config.rootMidi;

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const auto& token = tokens[i];

        auto [motif, repeatIndex] = registry.getMotifAndCount(token.text);

        int baseDegree = (n > 0) ? wordToScaleDegree(token) : 0;
        int degree;

        if (repeatIndex == 0)
        {
            // First occurrence: bias degree by hash-derived motif offset
            degree = ((baseDegree + motif.degreeOffset) % n + n) % n;
        }
        else
        {
            // Repeat: cycle through three variations so the word sounds related but not stuck
            int variation = (repeatIndex - 1) % 3;
            if (variation == 0)
                degree = (n - baseDegree) % n;          // inversion: mirror around root
            else if (variation == 1)
                degree = (baseDegree + 2) % n;          // transposition: +2 scale steps
            else
                degree = ((baseDegree + motif.degreeOffset) % n + n) % n; // reinforcement
        }

        int pitch = (n > 0) ? scaleDegreeToMidi(degree) : m_config.rootMidi;

        // Apply motif register shift for first occurrence (hash-derived lower register)
        if (repeatIndex == 0 && motif.registerShift != 0)
        {
            int shifted = pitch + motif.registerShift;
            if (shifted >= m_config.rangeLow && shifted <= m_config.rangeHigh)
                pitch = shifted;
        }

        // Soft contour: nudge toward the previous pitch's register
        int diff = pitch - prevPitch;
        if (diff > 5 && prevPitch > m_config.rootMidi)
            pitch -= 12;
        else if (diff < -5 && prevPitch < m_config.rootMidi)
            pitch += 12;

        // Phrase arc: peak arc nudges to upper register, resolve nudges down
        if (hasArcs)
        {
            float arc = phraseArcs[i];
            if (arc > 0.7f && pitch + 12 <= m_config.rangeHigh)
                pitch += 12;
            else if (arc < -0.3f && pitch - 12 >= m_config.rangeLow)
                pitch -= 12;
        }

        // Question sentence ending: rising inflection (+3 semitones)
        if (token.punctuationAfter == '?' &&
            token.positionInSentence == token.sentenceLength - 1 &&
            pitch + 3 <= m_config.rangeHigh)
        {
            pitch += 3;
        }

        pitch = std::clamp(pitch, m_config.rangeLow, m_config.rangeHigh);

        pitches.push_back(pitch);
        prevPitch = pitch;

        if (repeatIndex == 0)       m_motifLabels.push_back("");
        else if (repeatIndex == 1)  m_motifLabels.push_back("var-1");
        else if (repeatIndex == 2)  m_motifLabels.push_back("var-2");
        else                        m_motifLabels.push_back("var-3+");
    }

    return pitches;
}

int PitchEngine::scaleDegreeToMidi(int degree) const
{
    int n = static_cast<int>(m_config.scaleIntervals.size());
    if (n == 0) return m_config.rootMidi;

    int octaveOffset = degree / n;
    int step         = degree % n;
    return m_config.rootMidi + m_config.scaleIntervals[step] + octaveOffset * 12;
}

int PitchEngine::wordToScaleDegree(const WordToken& token) const
{
    int n = static_cast<int>(m_config.scaleIntervals.size());
    if (n == 0) return 0;

    std::string lower = token.text;
    std::transform(lower.begin(), lower.end(), lower.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    return static_cast<int>(std::hash<std::string>{}(lower) % static_cast<std::size_t>(n));
}
