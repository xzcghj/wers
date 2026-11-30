#include "SzlifProcessor.h"
#include "ui/SzlifEditor.h"

namespace szl {

namespace {
constexpr juce::uint32 kStateMagic = 0x535a4c31; // "SZL1"
constexpr int kHeaderBytes = 12;
constexpr double kBypassSeconds = 0.02;
// Less music than this and the integrated loudness is still guessing.
constexpr float kMinMeasuredSeconds = 3.0f;
// How long each matching step listens, how close is close enough, and how many steps at most.
constexpr float kListenSeconds = 6.0f, kMatchTolerance = 0.3f;
constexpr int kMaxMatchSteps = 6;
} // namespace

SzlifProcessor::SzlifProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "SZLIF", createParameterLayout()),
      presets_(apvts_, juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("WERS").getChildFile("presets").getChildFile("szlif"),
               factoryPresets(), presetExcludedIds()),
      reader_(apvts_) {
    dry_.setSize(2, kChunk);
    spare_.setSize(1, kChunk);
    engine_.prepare(fs_, kChunk);
    setLatencySamples(engine_.latency());
}

void SzlifProcessor::prepareToPlay(double sampleRate, int) {
    fs_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    engine_.prepare(fs_, kChunk);
    engine_.setParams(reader_.read());
    setLatencySamples(engine_.latency());
    bypassStep_ = static_cast<float>(1.0 / (kBypassSeconds * fs_));
    bypassMix_ = reader_.bypassed() ? 1.0f : 0.0f;
}

void SzlifProcessor::reset() { engine_.reset(); }

bool SzlifProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

juce::AudioProcessorParameter* SzlifProcessor::getBypassParameter() const { return apvts_.getParameter(ids::bypass); }

void SzlifProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { processAudio(buffer, reader_.bypassed()); }

void SzlifProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { processAudio(buffer, true); }

void SzlifProcessor::processAudio(juce::AudioBuffer<float>& buffer, bool bypassed) noexcept {
    juce::ScopedNoDenormals noDenormals;
    const int ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels();
    const int total = buffer.getNumSamples();
    if (outs < 1 || buffer.getNumChannels() < outs || total == 0) return;
    engine_.setParams(reader_.read());

    for (int from = 0; from < total; from += kChunk) {
        const int n = juce::jmin(kChunk, total - from);
        float* left = buffer.getWritePointer(0, from);
        // A mono input feeds both sides; a mono output works on a spare second channel.
        float* right = outs > 1 ? buffer.getWritePointer(1, from) : spare_.getWritePointer(0);
        if (ins == 1 || outs == 1) juce::FloatVectorOperations::copy(right, left, n);
        float* dl = dry_.getWritePointer(0);
        float* dr = dry_.getWritePointer(1);
        engine_.process(left, right, n, dl, dr);
        // The plain signal comes back with the same delay, so the crossfade never combs.
        if (bypassed || bypassMix_ > 0.0f) {
            const float target = bypassed ? 1.0f : 0.0f;
            for (int i = 0; i < n; ++i) {
                bypassMix_ = target > bypassMix_ ? juce::jmin(target, bypassMix_ + bypassStep_) : juce::jmax(target, bypassMix_ - bypassStep_);
                left[i] += bypassMix_ * (dl[i] - left[i]);
                right[i] += bypassMix_ * (dr[i] - right[i]);
            }
        }
    }
}

std::optional<float> SzlifProcessor::matchTarget() {
    const auto& m = engine_.meters;
    const float measured = m.integrated.load(std::memory_order_relaxed);
    if (m.seconds.load(std::memory_order_relaxed) < kMinMeasuredSeconds || measured < -60.0f) return std::nullopt;
    lastMatch_.reset(); // a new match starts from the first step
    matchSteps_ = 0;
    const float change = matchStep(measured);
    matchState_ = MatchState::Listening;
    return change;
}

float SzlifProcessor::matchStep(float measured) {
    auto* drive = apvts_.getParameter(ids::drive);
    const float now = drive->convertFrom0to1(drive->getValue());
    // The limiter takes back part of every dB pushed into it. After one step there are two measurements,
    // and the slope between them says how much: the next step allows for it (the secant method).
    float slope = 1.0f;
    if (lastMatch_ && std::abs(now - lastMatch_->drive) > 0.3f)
        slope = juce::jlimit(0.2f, 1.0f, (measured - lastMatch_->loudness) / (now - lastMatch_->drive));
    lastMatch_ = MatchPoint{ now, measured };
    const float wanted = juce::jlimit(0.0f, 24.0f, now + (reader_.target() - measured) / slope);
    drive->beginChangeGesture();
    drive->setValueNotifyingHost(drive->convertTo0to1(wanted));
    drive->endChangeGesture();
    resetLoudness();
    ++matchSteps_;
    lastMatchChange_ = wanted - now;
    return lastMatchChange_;
}

bool SzlifProcessor::updateMatching() {
    if (matchState_ != MatchState::Listening) return false;
    const auto& m = engine_.meters;
    if (m.seconds.load(std::memory_order_relaxed) < kListenSeconds) return false;
    const float measured = m.integrated.load(std::memory_order_relaxed);
    if (measured < -60.0f) return false;
    const float gap = reader_.target() - measured;
    const float drive = state().getRawParameterValue(ids::drive)->load();
    // On target, out of steps, or pinned at the end of the knob: done.
    if (std::abs(gap) <= kMatchTolerance || matchSteps_ >= kMaxMatchSteps || (gap > 0.0f && drive >= 23.95f) || (gap < 0.0f && drive <= 0.05f)) {
        matchState_ = MatchState::Done;
        return false;
    }
    matchStep(measured);
    return true;
}

void SzlifProcessor::getStateInformation(juce::MemoryBlock& dest) {
    juce::MemoryOutputStream out(dest, false);
    out.writeInt(static_cast<int>(kStateMagic));
    out.writeInt(kStateVersion);
    auto tree = apvts_.copyState();
    tree.setProperty("uiScale", uiScale_.load(), nullptr);
    tree.setProperty("band", selectedBand_.load(), nullptr);
    tree.appendChild(presets_.toTree(), nullptr);
    juce::MemoryOutputStream xml;
    if (auto e = tree.createXml()) e->writeTo(xml, juce::XmlElement::TextFormat().withoutHeader().singleLine());
    out.writeInt(static_cast<int>(xml.getDataSize()));
    out.write(xml.getData(), xml.getDataSize());
}

void SzlifProcessor::setStateInformation(const void* data, int size) {
    if (data == nullptr || size < kHeaderBytes) return;
    juce::MemoryInputStream in(data, static_cast<size_t>(size), false);
    if (static_cast<juce::uint32>(in.readInt()) != kStateMagic) return;
    if (in.readInt() < 1) return;
    const int xmlSize = in.readInt();
    if (xmlSize <= 0 || xmlSize > in.getNumBytesRemaining()) return;
    juce::MemoryBlock xmlData;
    in.readIntoMemoryBlock(xmlData, xmlSize);
    const auto e = juce::parseXML(xmlData.toString());
    if (e == nullptr || !e->hasTagName(apvts_.state.getType().toString())) return;
    auto tree = juce::ValueTree::fromXml(*e);
    if (!tree.isValid()) return;
    const auto presetTree = tree.getChildWithName(wers::ui::PresetStore::treeType());
    if (presetTree.isValid()) {
        presets_.fromTree(presetTree);
        tree.removeChild(presetTree, nullptr);
    }
    // What the file does not mention takes its default, so older projects keep loading.
    for (auto* param : getParameters()) {
        auto* withId = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (withId == nullptr || tree.getChildWithProperty("id", withId->paramID).isValid()) continue;
        juce::ValueTree child("PARAM");
        child.setProperty("id", withId->paramID, nullptr);
        child.setProperty("value", withId->convertFrom0to1(withId->getDefaultValue()), nullptr);
        tree.appendChild(child, nullptr);
    }
    uiScale_.store(juce::jlimit(0.6f, 2.0f, static_cast<float>(tree.getProperty("uiScale", 1.0f))));
    setSelectedBand(static_cast<int>(tree.getProperty("band", 0)));
    apvts_.replaceState(tree);
}

juce::AudioProcessorEditor* SzlifProcessor::createEditor() { return new SzlifEditor(*this); }

} // namespace szl

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new szl::SzlifProcessor(); }
