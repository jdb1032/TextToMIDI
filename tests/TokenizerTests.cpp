#include <catch2/catch_test_macros.hpp>
#include "Tokenizer.h"
#include "RhythmEngine.h"
#include "PitchEngine.h"
#include "DynamicsEngine.h"
#include "TextPipeline.h"

TEST_CASE("Tokenizer splits words correctly", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("Hello world");
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0].text == "Hello");
    CHECK(tokens[1].text == "world");
}

TEST_CASE("Tokenizer detects trailing punctuation", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("Hello, world.");
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0].punctuationAfter == ',');
    CHECK(tokens[1].punctuationAfter == '.');
}

TEST_CASE("Tokenizer detects capitalization", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("Hello world");
    CHECK(tokens[0].capitalized == true);
    CHECK(tokens[1].capitalized == false);
}

TEST_CASE("Tokenizer tracks repeated words", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("love makes love grow");
    CHECK(tokens[0].repeated == false); // first "love"
    CHECK(tokens[2].repeated == true);  // second "love"
}

TEST_CASE("Tokenizer estimates syllables", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("I love beautiful synthesizers");
    CHECK(tokens[0].syllables == 1); // I
    CHECK(tokens[1].syllables == 1); // love
    CHECK(tokens[2].syllables >= 3); // beautiful
}

TEST_CASE("Tokenizer assigns sentence indices", "[tokenizer]")
{
    Tokenizer tok;
    auto tokens = tok.tokenize("Hello world. How are you.");
    CHECK(tokens[0].sentenceIndex == 0);
    CHECK(tokens[1].sentenceIndex == 0);
    CHECK(tokens[2].sentenceIndex == 1);
}

TEST_CASE("RhythmEngine maps word length to duration", "[rhythm]")
{
    Tokenizer tok;
    RhythmEngine engine;

    auto tokens = tok.tokenize("I love synthesizers");
    auto rhythm = engine.process(tokens);

    REQUIRE(rhythm.size() == 3);
    CHECK(rhythm[0].noteDuration == 0.25); // "I" (1 char)
    CHECK(rhythm[1].noteDuration == 0.5);  // "love" (4 chars)
    CHECK(rhythm[2].noteDuration >= 2.0);  // "synthesizers" (12 chars)
}

TEST_CASE("RhythmEngine inserts rests after punctuation", "[rhythm]")
{
    Tokenizer tok;
    RhythmEngine engine;

    auto tokens = tok.tokenize("Hello, world.");
    auto rhythm = engine.process(tokens);

    REQUIRE(rhythm.size() == 2);
    // "Hello," — next beat = startBeat + duration + 0.25 rest
    double expectedNext = rhythm[0].startBeat + 0.25 /*rest after comma*/;
    CHECK(rhythm[1].startBeat >= expectedNext);
}

TEST_CASE("PitchEngine output stays in valid MIDI range", "[pitch]")
{
    Tokenizer tok;
    PitchEngine engine;

    auto tokens = tok.tokenize("The ocean breathes slowly.");
    auto pitches = engine.process(tokens);

    REQUIRE(pitches.size() == tokens.size());
    for (int p : pitches)
        CHECK((p >= 0 && p <= 127));
}

TEST_CASE("PitchEngine repeated words produce same pitch", "[pitch]")
{
    Tokenizer tok;
    PitchEngine engine;

    auto tokens  = tok.tokenize("love makes love grow");
    auto pitches = engine.process(tokens);

    REQUIRE(pitches.size() == 4);
    CHECK(pitches[0] == pitches[2]); // both "love" → same pitch
}

TEST_CASE("TextPipeline produces non-empty output", "[pipeline]")
{
    TextPipeline pipeline;
    auto notes = pipeline.process("The ocean breathes slowly.");
    CHECK(!notes.empty());
    CHECK(notes.size() == 4); // four words
}

TEST_CASE("TextPipeline is deterministic", "[pipeline]")
{
    TextPipeline p1, p2;
    const std::string text = "The ocean breathes slowly.";
    auto notes1 = p1.process(text);
    auto notes2 = p2.process(text);

    REQUIRE(notes1.size() == notes2.size());
    for (std::size_t i = 0; i < notes1.size(); ++i)
    {
        CHECK(notes1[i].midiPitch    == notes2[i].midiPitch);
        CHECK(notes1[i].durationBeats == notes2[i].durationBeats);
        CHECK(notes1[i].velocity     == notes2[i].velocity);
    }
}
