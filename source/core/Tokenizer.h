#pragma once
#include "MusicTypes.h"
#include <string>
#include <vector>

class Tokenizer
{
public:
    std::vector<WordToken> tokenize(const std::string& text);

private:
    static int  estimateSyllables(const std::string& word);
    static bool isVowel(char c);
};
