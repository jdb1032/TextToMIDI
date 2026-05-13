#include "PhraseEngine.h"

std::vector<float> PhraseEngine::process(const std::vector<WordToken>& tokens) const
{
    std::vector<float> arcs;
    arcs.reserve(tokens.size());

    for (const auto& token : tokens)
    {
        float arc = 0.0f;

        if (token.sentenceLength > 1)
        {
            // Normalised position in sentence [0.0, 1.0]
            float pos = static_cast<float>(token.positionInSentence)
                      / static_cast<float>(token.sentenceLength - 1);

            // Piecewise linear: rise 0→1 until 60% of sentence, then resolve 1→-0.5
            if (pos <= 0.6f)
                arc = pos / 0.6f;
            else
                arc = 1.0f - (pos - 0.6f) / 0.4f * 1.5f;
        }

        arcs.push_back(arc);
    }

    return arcs;
}
