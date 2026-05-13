#include "Tokenizer.h"
#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

std::vector<WordToken> Tokenizer::tokenize(const std::string& text)
{
    std::vector<WordToken> tokens;
    std::set<std::string>  seenWords;

    int sentenceIndex    = 0;
    int posInSentence    = 0;
    bool sentenceEnded   = false;

    std::istringstream stream(text);
    std::string        rawToken;

    while (stream >> rawToken)
    {
        if (sentenceEnded)
        {
            ++sentenceIndex;
            posInSentence = 0;
            sentenceEnded = false;
        }

        WordToken token{};

        // Extract trailing punctuation (last char only)
        if (!rawToken.empty())
        {
            char last = rawToken.back();
            if (last == ',' || last == '.' || last == '!' || last == '?'
                || last == ';' || last == ':')
            {
                token.punctuationAfter = last;
                rawToken.pop_back();
            }
        }

        // Strip leading non-alphanumeric chars (quotes, parentheses, etc.)
        while (!rawToken.empty() && !std::isalnum(static_cast<unsigned char>(rawToken.front())))
            rawToken.erase(rawToken.begin());

        if (rawToken.empty())
        {
            // Punctuation-only token — advance sentence state and skip
            if (token.punctuationAfter == '.' || token.punctuationAfter == '!'
                || token.punctuationAfter == '?')
                sentenceEnded = true;
            continue;
        }

        token.text       = rawToken;
        token.length     = static_cast<int>(rawToken.size());
        token.capitalized = std::isupper(static_cast<unsigned char>(rawToken.front())) != 0;
        token.startsWithVowel = isVowel(static_cast<char>(std::tolower(static_cast<unsigned char>(rawToken.front()))));
        token.syllables  = estimateSyllables(rawToken);

        std::string lower = rawToken;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        token.repeated = seenWords.count(lower) > 0;
        seenWords.insert(lower);

        token.sentenceIndex      = sentenceIndex;
        token.positionInSentence = posInSentence++;
        token.sentenceLength     = 0; // filled in second pass below

        tokens.push_back(token);

        if (token.punctuationAfter == '.' || token.punctuationAfter == '!'
            || token.punctuationAfter == '?')
            sentenceEnded = true;
    }

    // Second pass: fill sentenceLength for each token
    std::vector<int> sentenceCounts(sentenceIndex + 1, 0);
    for (const auto& t : tokens)
        sentenceCounts[t.sentenceIndex]++;
    for (auto& t : tokens)
        t.sentenceLength = sentenceCounts[t.sentenceIndex];

    return tokens;
}

int Tokenizer::estimateSyllables(const std::string& word)
{
    if (word.empty()) return 1;

    std::string lower = word;
    std::transform(lower.begin(), lower.end(), lower.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    int  count        = 0;
    bool prevWasVowel = false;

    for (char c : lower)
    {
        bool v = isVowel(c);
        if (v && !prevWasVowel) ++count;
        prevWasVowel = v;
    }

    // Trailing 'y' after a consonant is syllabic ("quickly", "very", "sky")
    if (lower.size() >= 2 && lower.back() == 'y'
            && !isVowel(lower[lower.size() - 2]))
        ++count;

    // Silent trailing 'e' ("take", "smoke") — but NOT "-Cle" endings ("table", "little")
    // where the 'e' is part of a syllabic consonant cluster.
    bool isCleEnding = (lower.size() >= 3
                        && lower.back() == 'e'
                        && lower[lower.size() - 2] == 'l'
                        && !isVowel(lower[lower.size() - 3]));
    if (lower.size() > 2 && lower.back() == 'e'
            && !isVowel(lower[lower.size() - 2]) && !isCleEnding)
        --count;

    // Silent '-ed' suffix ("walked"=1, "talked"=1) unless '-ted'/'-ded' ("wanted"=2)
    if (lower.size() >= 3 && lower.back() == 'd'
            && lower[lower.size() - 2] == 'e')
    {
        char beforeE = lower[lower.size() - 3];
        if (beforeE != 't' && beforeE != 'd')
            --count;
    }

    return std::max(1, count);
}

bool Tokenizer::isVowel(char c)
{
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u';
}
