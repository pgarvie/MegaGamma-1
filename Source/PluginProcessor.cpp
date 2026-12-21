#include "PluginProcessor.h"
#include "PluginEditor.h"

MegaGammaProcessor::MegaGammaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MEGAGAMMA1", createParameterLayout())
{
    apvts.state.setProperty ("presetName", "Init", nullptr);
}

void MegaGammaProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    hostBend = 0.0f;
}

bool MegaGammaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

mg::Params MegaGammaProcessor::readParams() const
{
    mg::Params p;
    p.masterVolume = raw ("volume") / 10.0f;
    p.tsTune       = raw ("tsTune") / 3.0f;
    p.polyTune     = raw ("polyTune") / 2.5f;
    p.lfoWave      = (int) std::lround (raw ("lfoWave"));
    p.autoTrigger  = raw ("autoTrigger") > 0.5f;
    p.tsMod        = raw ("tsMod") / 10.0f;
    p.filterMod    = raw ("filterMod") / 10.0f;
    p.glide        = raw ("glide") / 10.0f;
    p.lfoRate      = (raw ("lfoRate") - 1.0f) / 4.0f;
    p.sync         = raw ("sync") > 0.5f;
    p.ts1Oct       = (int) std::lround (raw ("ts1Oct"));
    p.ts1Wave      = (int) std::lround (raw ("ts1Wave"));
    p.detune       = raw ("detune") / 2.0f;
    p.ts2Oct       = (int) std::lround (raw ("ts2Oct"));
    p.ts2Wave      = (int) std::lround (raw ("ts2Wave"));
    p.sustainIn    = (int) std::lround (raw ("sustain")) == 1;
    p.vcaMode      = (int) std::lround (raw ("vcaMode"));
    p.rise         = raw ("rise") / 10.0f;
    p.fall         = raw ("fall") / 10.0f;
    p.tracking     = (int) std::lround (raw ("tracking"));
    p.cutoff       = raw ("cutoff") / 10.0f;
    p.peakEmph     = raw ("peakEmph") / 10.0f;
    p.contouredCutoff = raw ("contouredCutoff") / 10.0f;
    p.mixTone1 = raw ("mixTone1") / 10.0f; p.mixTone2 = raw ("mixTone2") / 10.0f; p.mixNoise = raw ("mixNoise") / 10.0f;
    p.mixBell  = raw ("mixBell") / 10.0f;  p.mixPoly  = raw ("mixPoly") / 10.0f;
    p.ageYear = raw ("ageYear"); p.masterTuneCents = raw ("masterTune"); p.velocityAmount = raw ("velocity");
    p.modWheelPitchSt = raw ("wheelPitch"); p.modWheelFilterOct = raw ("wheelFilter"); p.bendRangeSt = raw ("bendRange");
    auto& s = p.service;
    s.polyA = raw ("svPolyA"); s.hiEnd = raw ("svHiEnd"); s.lowEnd = raw ("svLowEnd");
    s.ts1Ref = raw ("svTs1Ref"); s.ts2Ref = raw ("svTs2Ref"); s.ts1Scale = raw ("svTs1Scale"); s.ts2Scale = raw ("svTs2Scale");
    s.ts1HiFreq = raw ("svTs1Hi"); s.ts2HiFreq = raw ("svTs2Hi"); s.squareDuty = raw ("svDuty");
    s.filterCentreHz = raw ("svCentre"); s.filterScale = raw ("svFScale"); s.emphasisKmax = raw ("svKmax"); s.vcaBalance = raw ("svVcaBal");
    return p;
}

int MegaGammaProcessor::mapNote (int n, bool fold)
{
    if (! fold) return n;
    while (n < mg::kLowNote) n += 12;
    while (n > mg::kHighNote) n -= 12;
    return n;
}

void MegaGammaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    const bool fold = (int) std::lround (raw ("outOfRange")) == 1;
    engine.setParams (readParams());

    std::vector<float>& scratch = scratchBuffer;
    if ((int) scratch.size() < numSamples) scratch.resize ((size_t) numSamples);
    int pos = 0;
    auto renderUpTo = [&] (int end)
    {
        end = juce::jlimit (pos, numSamples, end);
        if (end > pos) { engine.process (scratch.data() + pos, end - pos); pos = end; }
    };
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        renderUpTo (meta.samplePosition);
        if (m.isNoteOn())            engine.noteOn (mapNote (m.getNoteNumber(), fold), m.getVelocity());
        else if (m.isNoteOff())      engine.noteOff (mapNote (m.getNoteNumber(), fold));
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isPitchWheel())   engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    }
    renderUpTo (numSamples);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, scratch.data(), numSamples);
    lfoLed.store (engine.lfoLed());
}

juce::AudioProcessorEditor* MegaGammaProcessor::createEditor() { return new MegaGammaEditor (*this); }

void MegaGammaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void MegaGammaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// ------------------------------------------------------------------ presets
void MegaGammaProcessor::resetAllToDefault (bool includeOptionsAndService)
{
    for (const auto& s : pid::all())
    {
        const bool extra = pid::isService (s.id) || std::strcmp (s.id, "ageYear") == 0 || std::strcmp (s.id, "masterTune") == 0
                        || std::strcmp (s.id, "velocity") == 0 || std::strcmp (s.id, "wheelPitch") == 0
                        || std::strcmp (s.id, "wheelFilter") == 0 || std::strcmp (s.id, "bendRange") == 0 || std::strcmp (s.id, "outOfRange") == 0;
        if (extra && ! includeOptionsAndService) continue;
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.def));
    }
}

void MegaGammaProcessor::loadFactoryPreset (int index)
{
    index = juce::jlimit (0, numFactoryPresets() - 1, index);
    resetAllToDefault (false);
    const auto& pr = factory::presets[index];
    for (size_t i = 0; i < pr.count; ++i)
        if (auto* p = apvts.getParameter (pr.values[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (pr.values[i].v));
    setCurrentPresetName (pr.name);
}

juce::File MegaGammaProcessor::userPresetDir() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("PLEXIS Labs").getChildFile ("MegaGamma-1").getChildFile ("Presets");
}
juce::StringArray MegaGammaProcessor::userPresetNames() const
{
    juce::StringArray names;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.mg1preset")) names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}
bool MegaGammaProcessor::saveUserPreset (const juce::String& nameIn)
{
    const auto name = juce::File::createLegalFileName (nameIn.trim());
    if (name.isEmpty()) return false;
    auto dir = userPresetDir();
    if (! dir.createDirectory()) return false;
    auto state = apvts.copyState();
    state.setProperty ("presetName", name, nullptr);
    if (auto xml = state.createXml())
        if (xml->writeTo (dir.getChildFile (name + ".mg1preset")))
        { setCurrentPresetName (name); return true; }
    return false;
}
bool MegaGammaProcessor::loadUserPreset (const juce::String& name)
{
    auto f = userPresetDir().getChildFile (name + ".mg1preset");
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (apvts.state.getType()))
        { apvts.replaceState (juce::ValueTree::fromXml (*xml)); setCurrentPresetName (name); return true; }
    return false;
}

// Plugin entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MegaGammaProcessor();
}
