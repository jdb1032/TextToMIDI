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
    double      startBeat;      // position in beats from the start of the sequence
    double      durationBeats;  // note-on duration in beats (before any staccato shortening)
    int         midiPitch;      // 0–127
    int         velocity;       // 0–127
    bool        staccato;       // if true, actual sounding duration is shortened at render time
    std::string motifLabel;     // "" = first occurrence; "var-1"/"var-2"/"var-3+" for repeats
};
