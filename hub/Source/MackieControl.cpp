#include "MackieControl.h"

namespace
{
    constexpr int lcdRowLength = 56;
    constexpr int lcdCellWidth = 7;

    // MCU 7-segment display code -> character.
    char timeCharFromCode(int value)
    {
        const int code = value & 0x3F;                // bit 6 is the dot
        return (char)(code < 0x20 ? code + 0x40 : code);
    }

    juce::String findDeviceId(const juce::Array<juce::MidiDeviceInfo>& devices, const juce::String& name)
    {
        for (const auto& device : devices)
            if (device.name == name)
                return device.identifier;

        return {};
    }
}

MackieControl::MackieControl()
{
    lcd = juce::String::repeatedString(" ", lcdRowLength * 2);
    timeDigits.fill(' ');
}

MackieControl::~MackieControl()
{
    close();
    cancelPendingUpdate();
}

juce::StringArray MackieControl::getInputNames()
{
    juce::StringArray names;

    for (const auto& device : juce::MidiInput::getAvailableDevices())
        names.add(device.name);

    return names;
}

juce::StringArray MackieControl::getOutputNames()
{
    juce::StringArray names;

    for (const auto& device : juce::MidiOutput::getAvailableDevices())
        names.add(device.name);

    return names;
}

bool MackieControl::open(const juce::String& inputName, const juce::String& outputName)
{
    close();

    const auto inputId = findDeviceId(juce::MidiInput::getAvailableDevices(), inputName);
    const auto outputId = findDeviceId(juce::MidiOutput::getAvailableDevices(), outputName);

    if (inputId.isNotEmpty())
    {
        input = juce::MidiInput::openDevice(inputId, this);

        if (input != nullptr)
            input->start();
    }

    if (outputId.isNotEmpty())
        output = juce::MidiOutput::openDevice(outputId);

    if (onStateChanged != nullptr)
        onStateChanged();

    return input != nullptr && output != nullptr;
}

void MackieControl::close()
{
    if (input != nullptr)
        input->stop();

    input.reset();
    output.reset();

    const juce::ScopedLock lock(queueLock);
    queue.clear();
}

// ============================================================
// FROM STUDIO ONE
// ============================================================

void MackieControl::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    // MIDI thread: hand over to the message thread.
    {
        const juce::ScopedLock lock(queueLock);
        queue.push_back(message);
    }

    triggerAsyncUpdate();
}

void MackieControl::handleAsyncUpdate()
{
    std::vector<juce::MidiMessage> messages;

    {
        const juce::ScopedLock lock(queueLock);
        messages.swap(queue);
    }

    if (messages.empty())
        return;

    for (const auto& message : messages)
        process(message);

    if (onStateChanged != nullptr)
        onStateChanged();
}

void MackieControl::process(const juce::MidiMessage& message)
{
    if (message.isSysEx())
    {
        // F0 00 00 66 14 12 <offset> <text...> F7 : LCD text
        const auto* data = message.getSysExData();
        const int size = message.getSysExDataSize();

        // Device IDs: 0x14 MCU, 0x15 MCU extender, 0x10/0x11 Logic Control variants.
        if (size >= 6 && data[0] == 0x00 && data[1] == 0x00 && data[2] == 0x66
            && (data[3] == 0x14 || data[3] == 0x15 || data[3] == 0x10 || data[3] == 0x11)
            && data[4] == 0x12)
        {
            decodeLcd(data + 5, size - 5);
        }

        return;
    }

    if (message.isNoteOnOrOff())
    {
        const int note = message.getNoteNumber();
        const bool on = message.isNoteOn() && message.getVelocity() > 0;

        leds[note] = on;
        ledVelocities[note] = message.isNoteOn() ? (int)message.getVelocity() : 0;
        ++ledCounts[note];

        if (note >= selectFirst && note < selectFirst + 8)
            bank[(size_t)(note - selectFirst)].selected = on;

        return;
    }

    if (message.isPitchWheel())
    {
        // Faders: pitch bend on MIDI channels 1-8 (9 = master).
        const int channel = message.getChannel() - 1;

        if (channel >= 0 && channel < 8)
            bank[(size_t)channel].fader = (float)message.getPitchWheelValue() / 16383.0f;

        return;
    }

    if (message.isChannelPressure())
    {
        // Meters: D0, value = (strip << 4) | level (0..12; 14 clip, 15 clear clip)
        ++meterMessages;
        const int value = message.getChannelPressureValue();
        const int strip = (value >> 4) & 0x07;
        const int level = value & 0x0F;

        // MCU meter steps (0..12) in dBFS, as on Mackie hardware.
        static constexpr float stepDb[] = { -60.0f, -60.0f, -50.0f, -40.0f, -30.0f, -20.0f,
                                            -14.0f, -10.0f, -8.0f, -6.0f, -4.0f, -2.0f, 0.0f };

        if (level <= 12)
        {
            auto& target = bank[(size_t)strip];
            target.meterDb = stepDb[level];
            target.meterTime = juce::Time::getMillisecondCounter();
        }

        return;
    }

    if (message.isController())
    {
        // Time display: CC 0x40..0x49, 0x40 = rightmost digit
        const int number = message.getControllerNumber();

        if (number >= 0x40 && number <= 0x49)
            timeDigits[(size_t)(number - 0x40)] = timeCharFromCode(message.getControllerValue());
    }
}

void MackieControl::decodeLcd(const juce::uint8* data, int size)
{
    if (size < 1)
        return;

    const int offset = data[0];

    for (int i = 1; i < size; ++i)
    {
        const int position = offset + i - 1;

        if (position >= lcdRowLength * 2)
            break;

        const auto character = (juce::juce_wchar)(data[i] < 0x20 ? ' ' : data[i]);
        lcd = lcd.replaceSection(position, 1, juce::String::charToString(character));
    }

    // Upper row: 8 cells of 7 characters = the channel names.
    for (int strip = 0; strip < 8; ++strip)
        bank[(size_t)strip].name = lcd.substring(strip * lcdCellWidth, (strip + 1) * lcdCellWidth).trim();
}

juce::String MackieControl::getSelectedName() const
{
    for (const auto& strip : bank)
        if (strip.selected)
            return strip.name;

    return {};
}

juce::String MackieControl::getTimeDisplay() const
{
    juce::String text;

    for (int i = (int)timeDigits.size() - 1; i >= 0; --i)
        text << timeDigits[(size_t)i];

    return text;
}

juce::String MackieControl::getLcdRow(int row) const
{
    return lcd.substring(row * lcdRowLength, (row + 1) * lcdRowLength);
}

bool MackieControl::decayMeters()
{
    // Studio One sends a level only when it changes; like MCU hardware, the
    // meter falls on its own in between (here ~20 dB per second).
    const auto now = juce::Time::getMillisecondCounter();
    bool moved = false;

    for (auto& strip : bank)
    {
        if (strip.meterDb > -60.0f && now - strip.meterTime > 100)
        {
            strip.meterDb = juce::jmax(-60.0f, strip.meterDb - 0.7f);
            moved = true;
        }
    }

    return moved;
}

int MackieControl::getLedVelocity(int note) const
{
    const auto it = ledVelocities.find(note);
    return it != ledVelocities.end() ? it->second : -1;
}

int MackieControl::getMessageCount(int note) const
{
    const auto it = ledCounts.find(note);
    return it != ledCounts.end() ? it->second : 0;
}

bool MackieControl::isLedOn(int note) const
{
    const auto it = leds.find(note);
    return it != leds.end() && it->second;
}

// ============================================================
// TO STUDIO ONE
// ============================================================

void MackieControl::pressButton(int note)
{
    if (output == nullptr)
        return;

    output->sendMessageNow(juce::MidiMessage::noteOn(1, note, (juce::uint8)127));
    output->sendMessageNow(juce::MidiMessage::noteOn(1, note, (juce::uint8)0));
}

void MackieControl::setFaderTouch(int channel, bool touched)
{
    if (output == nullptr || channel < 0 || channel >= 8)
        return;

    output->sendMessageNow(juce::MidiMessage::noteOn(1, faderTouchFirst + channel,
                                                     (juce::uint8)(touched ? 127 : 0)));
}

void MackieControl::setFader(int channel, float value)
{
    if (output == nullptr || channel < 0 || channel >= 8)
        return;

    const int position = juce::jlimit(0, 16383, juce::roundToInt(value * 16383.0f));
    bank[(size_t)channel].fader = value;
    output->sendMessageNow(juce::MidiMessage::pitchWheel(channel + 1, position));
}
