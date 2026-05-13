#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

static constexpr int kMidiChannel    = 1;
static constexpr int kTicksPerBeat   = 480;
static constexpr int kDefaultBpm     = 120;
static constexpr int kMicrosecsPerBeat = 60'000'000 / kDefaultBpm; // 500 000 μs at 120 BPM

PluginProcessor::PluginProcessor()
    : AudioProcessor(BusesProperties()
        .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

PluginProcessor::~PluginProcessor() = default;

void PluginProcessor::regenerate(const std::string& text)
{
    // Run the full pipeline on the message thread
    Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(text);

    TextPipeline pipeline;
    auto notes = pipeline.process(text);

    m_currentText = juce::String(text);
    m_noteCount.store(static_cast<int>(notes.size()));

    // Build combined debug info (message thread only — no lock needed)
    m_debugInfo.clear();
    m_debugInfo.reserve(notes.size());
    for (std::size_t i = 0; i < notes.size() && i < tokens.size(); ++i)
        m_debugInfo.push_back({ tokens[i], notes[i] });

    buildEvents(notes);
}

void PluginProcessor::buildEvents(const std::vector<MusicNote>& notes)
{
    std::vector<TimedEvent> events;
    events.reserve(notes.size() * 2);

    for (const auto& note : notes)
    {
        auto vel = static_cast<juce::uint8>(std::clamp(note.velocity, 0, 127));

        events.push_back({ note.startBeat,
            juce::MidiMessage::noteOn(kMidiChannel, note.midiPitch, vel) });

        double offBeat = note.startBeat + note.durationBeats;
        if (note.staccato)
            offBeat = note.startBeat + note.durationBeats * 0.5;

        events.push_back({ offBeat,
            juce::MidiMessage::noteOff(kMidiChannel, note.midiPitch) });
    }

    std::sort(events.begin(), events.end(),
        [](const TimedEvent& a, const TimedEvent& b) {
            return a.beatTime < b.beatTime;
        });

    juce::SpinLock::ScopedLockType lock(m_eventsLock);
    m_events = std::move(events);
}

void PluginProcessor::exportToMidiFile(const juce::File& file) const
{
    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote(kTicksPerBeat);

    juce::MidiMessageSequence track;
    // Tempo event at tick 0
    track.addEvent(juce::MidiMessage::tempoMetaEvent(kMicrosecsPerBeat), 0);

    {
        juce::SpinLock::ScopedLockType lock(m_eventsLock);
        for (const auto& ev : m_events)
        {
            auto tickTime = static_cast<int>(ev.beatTime * kTicksPerBeat);
            track.addEvent(ev.message, tickTime);
        }
    }

    track.updateMatchedPairs();
    midiFile.addTrack(track);

    juce::FileOutputStream outputStream(file);
    if (outputStream.openedOk())
        midiFile.writeTo(outputStream);
}

void PluginProcessor::prepareToPlay(double /*sampleRate*/, int /*samplesPerBlock*/)
{
    m_wasPlaying      = false;
    m_lastPpqPosition = 0.0;
}

void PluginProcessor::releaseResources() {}

bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // VSTi: stereo output, no audio input required
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::disabled();
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                   juce::MidiBuffer&         midiMessages)
{
    buffer.clear();
    midiMessages.clear(); // discard any incoming MIDI — we generate our own

    auto* head = getPlayHead();
    if (head == nullptr) return;

    auto pos = head->getPosition();
    if (!pos.hasValue()) return;

    bool   isPlaying = pos->getIsPlaying();
    double ppq       = pos->getPpqPosition().orFallback(0.0);
    double bpm       = pos->getBpm().orFallback(120.0);

    // Send all-notes-off when transport stops
    if (m_wasPlaying && !isPlaying)
    {
        midiMessages.addEvent(juce::MidiMessage::allNotesOff(kMidiChannel), 0);
        m_wasPlaying = false;
        return;
    }

    if (!isPlaying) return;

    // Detect transport jump / loop-back — send all-notes-off to avoid hanging notes
    if (m_wasPlaying && ppq < m_lastPpqPosition - 0.1)
        midiMessages.addEvent(juce::MidiMessage::allNotesOff(kMidiChannel), 0);

    m_wasPlaying = true;

    double samplesPerBeat = getSampleRate() * 60.0 / bpm;
    double startBeat      = ppq;
    double endBeat        = startBeat + buffer.getNumSamples() / samplesPerBeat;

    {
        juce::SpinLock::ScopedTryLockType tryLock(m_eventsLock);
        if (tryLock.isLocked())
        {
            for (const auto& ev : m_events)
            {
                if (ev.beatTime >= startBeat && ev.beatTime < endBeat)
                {
                    int offset = static_cast<int>((ev.beatTime - startBeat) * samplesPerBeat);
                    offset = std::clamp(offset, 0, buffer.getNumSamples() - 1);
                    midiMessages.addEvent(ev.message, offset);
                }
            }
        }
    }

    m_lastPpqPosition = ppq;
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor(*this);
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream stream(destData, false);
    stream.writeString(m_currentText);
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::MemoryInputStream stream(data, static_cast<std::size_t>(sizeInBytes), false);
    auto text = stream.readString();
    if (text.isNotEmpty())
        regenerate(text.toStdString());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
