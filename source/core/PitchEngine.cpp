#include "PitchEngine.h"
#include <algorithm>
#include <functional>
#include <map>
#include <string>

PitchEngine::PitchEngine(const Config& config)
    : m_config(config)
{
}

std::vector<int> PitchEngine::process(const std::vector<WordToken>& tokens,
                                      const std::vector<float>&    phraseArcs)
{
    const bool hasArcs = (phraseArcs.size() == tokens.size());

    std::map<std::string, int> wordPitchCache;
    std::vector<int>           pitches;
    pitches.reserve(tokens.size());

    int prevPitch = m_config.rootMidi;

    for (std::size_t i = 0; i < tokens.size(); ++i)
    {
        const auto& token = tokens[i];

        std::string lower = token.text;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        int pitch;

        if (token.repeated)
        {
            auto it = wordPitchCache.find(lower);
            pitch   = (it != wordPitchCache.end()) ? it->second : prevPitch;
        }
        else
        {
            int degree = wordToScaleDegree(token);
            pitch      = scaleDegreeToMidi(degree);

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

            // Question sentence ending: nudge pitch up by 3 semitones for rising inflection
            if (token.punctuationAfter == '?' &&
                token.positionInSentence == token.sentenceLength - 1 &&
                pitch + 3 <= m_config.rangeHigh)
            {
                pitch += 3;
            }

            pitch = std::clamp(pitch, m_config.rangeLow, m_config.rangeHigh);
            wordPitchCache[lower] = pitch;
        }

        pitches.push_back(pitch);
        prevPitch = pitch;
    }

    return pitches;
}

int PitchEngine::scaleDegreeToMidi(int degree) const
{
    int n = static_cast<int>(m_config.scaleIntervals.size());
    if (n == 0) return m_config.rootMidi;

    // degree wraps across octaves: every n steps = one octave up
    int octaveOffset = degree / n;
    int step         = degree % n;

    return m_config.rootMidi + m_config.scaleIntervals[step] + octaveOffset * 12;
}

int PitchEngine::wordToScaleDegree(const WordToken& token) const
{
    int n = static_cast<int>(m_config.scaleIntervals.size());
    if (n == 0) return 0;
    std::size_t hash = std::hash<std::string>{}(token.text);
    return static_cast<int>(hash % static_cast<std::size_t>(n));
}
