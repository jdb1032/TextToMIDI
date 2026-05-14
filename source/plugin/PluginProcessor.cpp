#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

static constexpr int kMidiChannel  = 1;
static constexpr int kTicksPerBeat = 480;

// Locate cmudict.dict relative to the plugin/app binary.
// Checked in order: next to the binary, then in ../Resources/ (VST3 bundle layout).
static juce::File findCmuDictFile()
{
    auto appFile = juce::File::getSpecialLocation(juce::File::currentApplicationFile);

    auto candidate = appFile.getSiblingFile("cmudict.dict");
    if (candidate.existsAsFile()) return candidate;

    // VST3 bundle: binary is in Contents/x86_64-win/, resources live in Contents/Resources/
    candidate = appFile.getParentDirectory()
                       .getParentDirectory()
                       .getChildFile("Resources/cmudict.dict");
    if (candidate.existsAsFile()) return candidate;

    return {};
}

PluginProcessor::PluginProcessor()
    : AudioProcessor(BusesProperties()
        .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    auto dictFile = findCmuDictFile();
    if (dictFile.existsAsFile())
        m_cmuDict.load(dictFile.getFullPathName().toStdString());
}

PluginProcessor::~PluginProcessor() = default;

void PluginProcessor::regenerate(const std::string& text)
{
    // TextPipeline orchestrates all engines and expands multi-syllable words
    TextPipeline   pipeline(m_pitchConfig, m_cmuDict);
    PipelineOutput result = pipeline.process(text);

    m_currentText = juce::String(text);
    m_noteCount.store(static_cast<int>(result.notes.size()));

    // Build debug info using the back-mapping (notes.size() >= tokens.size() with syllables)
    m_debugInfo.clear();
    m_debugInfo.reserve(result.notes.size());
    for (std::size_t i = 0; i < result.notes.size(); ++i)
    {
        std::size_t ti = (i < result.sourceTokenIndex.size()) ? result.sourceTokenIndex[i] : 0;
        if (ti < result.tokens.size())
            m_debugInfo.push_back({ result.tokens[ti], result.notes[i] });
    }

    buildEvents(result.notes);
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
    // Determine effective BPM for export
    float effectiveBpm = m_followDawTempo.load()
                       ? m_lastDawBpm.load()
                       : m_manualBpm.load();
    if (effectiveBpm < 1.0f) effectiveBpm = 120.0f; // guard against zero

    // Scale tick positions so the clip occupies the correct number of beats in the DAW
    // timeline. 120 BPM is our reference: at 75 BPM notes spread 1.6× further apart,
    // at 170 BPM they compress. DAWs ignore the tempo meta-event when importing clips,
    // so baking the speed into tick positions is the only reliable approach.
    static constexpr float kReferenceBpm = 120.0f;
    float tickScale = kReferenceBpm / effectiveBpm;

    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote(kTicksPerBeat);

    juce::MidiMessageSequence track;
    // Tempo meta at the reference BPM (tick positions already encode the speed)
    track.addEvent(juce::MidiMessage::tempoMetaEvent(
        static_cast<int>(60'000'000.0f / kReferenceBpm)), 0);

    {
        juce::SpinLock::ScopedLockType lock(m_eventsLock);
        for (const auto& ev : m_events)
        {
            auto tickTime = static_cast<int>(ev.beatTime * kTicksPerBeat * tickScale);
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
    midiMessages.clear();

    auto* head = getPlayHead();
    if (head == nullptr) return;

    auto pos = head->getPosition();
    if (!pos.hasValue()) return;

    bool   isPlaying = pos->getIsPlaying();
    double ppq       = pos->getPpqPosition().orFallback(0.0);
    double dawBpm    = pos->getBpm().orFallback(120.0);

    // Keep last known DAW BPM available for exportToMidiFile (message thread reads it)
    m_lastDawBpm.store(static_cast<float>(dawBpm));

    // Choose effective BPM: DAW or manual
    double bpm = m_followDawTempo.load()
               ? dawBpm
               : static_cast<double>(m_manualBpm.load());

    // Send all-notes-off when transport stops
    if (m_wasPlaying && !isPlaying)
    {
        midiMessages.addEvent(juce::MidiMessage::allNotesOff(kMidiChannel), 0);
        m_wasPlaying = false;
        return;
    }

    if (!isPlaying) return;

    // Detect playhead jump / loop-back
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
    juce::XmlElement root("TextToMIDIState");
    root.setAttribute("text",      m_currentText);
    root.setAttribute("followDaw", m_followDawTempo.load() ? 1 : 0);
    root.setAttribute("bpm",       static_cast<double>(m_manualBpm.load()));
    root.setAttribute("rootMidi",  m_pitchConfig.rootMidi);

    // Scale intervals as comma-separated string
    juce::String intervals;
    for (int i = 0; i < static_cast<int>(m_pitchConfig.scaleIntervals.size()); ++i)
    {
        if (i > 0) intervals += ",";
        intervals += juce::String(m_pitchConfig.scaleIntervals[i]);
    }
    root.setAttribute("scale", intervals);

    copyXmlToBinary(root, destData);
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);

    if (xml != nullptr && xml->hasTagName("TextToMIDIState"))
    {
        // Restore tempo
        m_followDawTempo.store(xml->getIntAttribute("followDaw", 1) != 0);
        m_manualBpm.store(static_cast<float>(xml->getDoubleAttribute("bpm", 120.0)));

        // Restore scale config
        m_pitchConfig.rootMidi = xml->getIntAttribute("rootMidi", 60);

        juce::String scaleStr = xml->getStringAttribute("scale", "0,2,4,5,7,9,11");
        m_pitchConfig.scaleIntervals.clear();
        juce::StringArray tokens;
        tokens.addTokens(scaleStr, ",", "");
        for (auto& t : tokens)
        {
            int v = t.trim().getIntValue();
            m_pitchConfig.scaleIntervals.push_back(v);
        }
        if (m_pitchConfig.scaleIntervals.empty())
            m_pitchConfig.scaleIntervals = { 0, 2, 4, 5, 7, 9, 11 };

        // Update range to be centred on root
        m_pitchConfig.rangeLow  = m_pitchConfig.rootMidi - 12;
        m_pitchConfig.rangeHigh = m_pitchConfig.rootMidi + 12;

        // Regenerate if text exists
        auto text = xml->getStringAttribute("text", "");
        if (text.isNotEmpty())
            regenerate(text.toStdString());
    }
    else
    {
        // Legacy fallback: old state was a plain string
        juce::MemoryInputStream stream(data, static_cast<std::size_t>(sizeInBytes), false);
        auto text = stream.readString();
        if (text.isNotEmpty())
            regenerate(text.toStdString());
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
