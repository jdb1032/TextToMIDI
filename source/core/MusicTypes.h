#pragma once
#include <string>
#include <vector>

struct WordToken
{
    std::string text;           // cleaned word (no surrounding punctuation)
    int         length;         // character count of cleaned word
    int         syllables;      // heuristic estimate
    bool        startsWithVowel;
    bool        repeated;       // true if this word appeared earlier in the input
    char        punctuationAfter; // '\0' if none; ',', '.', '!', '?', ';', ':'
    bool        capitalized;    // first character is uppercase
    int         sentenceIndex;  // which sentence (0-based) this word belongs to
    int         positionInSentence;
    int         sentenceLength; // total word count of its sentence
};

struct MusicNote
{
    double      startBeat      = 0.0;   // position in beats from the start of the sequence
    double      durationBeats  = 0.0;   // note-on duration in beats (before staccato shortening)
    int         midiPitch      = 60;    // 0–127
    int         velocity       = 72;    // 0–127
    bool        staccato       = false; // shorten note at render time (punctuation or plosive ending)
    bool        accent         = false; // fricative/affricate onset — velocity already boosted
    std::string motifLabel;             // "" = first occurrence; "var-1"/"var-2"/"var-3+" for repeats
    // CMU syllable data — populated when CMU dict is loaded, empty/default otherwise
    std::string vowelPhoneme;           // vowel nucleus without stress digit, e.g. "OW", "AH"
    int         stressLevel    = -1;    // -1 = no CMU data; 0=unstressed, 1=primary, 2=secondary
    int         sylIndex       = 0;     // 0-based index of this syllable within its source word
};
