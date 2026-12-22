#include "HardwareController.h"

namespace
{
    using Mode = HardwareController::Mode;

    constexpr juce::uint32 encoderRestMs = 700;   // learning: an encoder is done when it rests this long

    const char* modeName(Mode mode)
    {
        switch (mode)
        {
            case Mode::absolute:       return "abs";
            case Mode::twosComplement: return "rel2c";
            case Mode::offset64:       return "rel64";
            case Mode::signBit:        return "relsign";
            case Mode::latching:       return "latch";
            case Mode::momentary:      return "button";
        }

        return "abs";
    }

    Mode modeFromName(const juce::String& name)
    {
        for (auto m : { Mode::absolute, Mode::twosComplement, Mode::offset64, Mode::signBit,
                        Mode::latching, Mode::momentary })
            if (name == modeName(m))
                return m;

        return Mode::absolute;
    }

    bool allIn(const juce::Array<int>& values, std::initializer_list<juce::Range<int>> ranges)
    {
        for (int v : values)
        {
            bool inside = false;

            for (auto r : ranges)
                inside = inside || (v >= r.getStart() && v <= r.getEnd());

            if (!inside)
                return false;
        }

        return !values.isEmpty();
    }

    bool anyIn(const juce::Array<int>& values, juce::Range<int> range)
    {
        for (int v : values)
            if (v >= range.getStart() && v <= range.getEnd())
                return true;

        return false;
    }

    juce::String keyOf(bool note, int channel, int number)
    {
        return (note ? "n" : "c") + juce::String(channel) + ":" + juce::String(number);
    }
}

HardwareController::~HardwareController()
{
    close();
}

juce::StringArray HardwareController::getInputNames()
{
    juce::StringArray names;

    for (const auto& device : juce::MidiInput::getAvailableDevices())
        names.add(device.name);

    return names;
}

bool HardwareController::open(const juce::String& inputName)
{
    close();

    if (inputName.isEmpty())
        return false;

    for (const auto& device : juce::MidiInput::getAvailableDevices())
    {
        if (device.name == inputName)
        {
            input = juce::MidiInput::openDevice(device.identifier, this);

            if (input != nullptr)
                input->start();

            break;
        }
    }

    // The controller's output has the same name (values and LEDs back to it).
    for (const auto& device : juce::MidiOutput::getAvailableDevices())
        if (device.name == inputName)
            output = juce::MidiOutput::openDevice(device.identifier);

    return input != nullptr;
}

void HardwareController::close()
{
    if (input != nullptr)
    {
        input->stop();
        input.reset();
    }

    output.reset();

    const juce::ScopedLock sl(lock);
    pending.clear();
}

void HardwareController::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    if (!message.isController() && !message.isNoteOnOrOff())
        return;

    const juce::ScopedLock sl(lock);

    if (pending.size() < 1024)
        pending.push_back(message);
}

// ============================================================ default map (the sketch)

void HardwareController::setDefaultBindings()
{
    bindings.clear();

    // Section 1 (encoders 1..8): dynamics and filters; section 2 (9..18): EQ.
    // The order inside a section is the layout order of the panel; LEARN fixes it
    // if the wiring is different.
    const char* encoders[] = {
        "comp.ratio", "comp.threshold", "comp.release",
        "gate.range", "gate.threshold", "gate.release",
        "eq.hp_frequency", "eq.lp_frequency",
        "eq.hf_gain", "eq.hf_frequency",
        "eq.hmf_gain", "eq.hmf_frequency", "eq.hmf_q",
        "eq.lmf_gain", "eq.lmf_frequency", "eq.lmf_q",
        "eq.lf_gain", "eq.lf_frequency"
    };

    for (int i = 0; i < 18; ++i)
    {
        Binding b;
        b.channel = 1;
        b.number = i + 1;
        b.id = encoders[i];
        b.mode = Mode::absolute;
        bindings.push_back(b);
    }

    const std::pair<int, const char*> buttons[] = {
        { 20, "comp.fast_attack" }, { 21, "gate.expand" },
        { 22, "eq.hf_bell" }, { 23, "eq.lf_bell" }, { 24, "eq.in" }
    };

    for (const auto& [cc, id] : buttons)
    {
        Binding b;
        b.channel = 2;
        b.number = cc;
        b.id = id;
        b.mode = Mode::latching;
        bindings.push_back(b);
    }
}

// ============================================================ learning

void HardwareController::startLearning(const juce::StringArray& sequence)
{
    learning = true;
    learnSequence = sequence;
    learnedKeys.clear();
    moveToStep(0);
}

void HardwareController::moveToStep(int index)
{
    learnIndex = index;
    learnTarget = juce::isPositiveAndBelow(index, learnSequence.size()) ? learnSequence[index] : juce::String();
    learnSeen.clear();
    learnHistory.clear();
    learnKeyNote = learnKeyChannel = learnKeyNumber = -1;
    learnedCurrent = false;
    learnedCurrentIsButton = false;

    if (learnTarget.isEmpty())
        learning = false;   // all done

    if (onLearnTargetChanged != nullptr)
        onLearnTargetChanged(learnTarget);
}

void HardwareController::setLearnTarget(const juce::String& id)
{
    if (!learning || id == learnTarget)
        return;

    int index = learnSequence.indexOf(id);

    if (index < 0)
    {
        learnSequence.add(id);
        index = learnSequence.size() - 1;
    }

    moveToStep(index);
}

void HardwareController::skip()
{
    if (learning)
        moveToStep(learnIndex + 1);
}

void HardwareController::stopLearning()
{
    if (!learning)
        return;

    learning = false;
    learnTarget.clear();
    learnIndex = -1;

    if (onLearnTargetChanged != nullptr)
        onLearnTargetChanged({});
}

Mode HardwareController::detectMode(bool note, const juce::Array<int>& seen, const juce::Array<int>& history)
{
    if (note)
        return Mode::momentary;

    // A counter (as the sketch's encoders) moves one step at a time: 1, 2, 3 or 40, 39.
    // Relative codes repeat their step instead (1, 1, 1 or 127, 127).
    if (history.size() >= 2)
    {
        bool counter = true;

        for (int i = 1; i < history.size(); ++i)
            counter = counter && std::abs(history[i] - history[i - 1]) == 1;

        if (counter)
            return Mode::absolute;
    }

    // 127 / 0 only: a button (the sketch's buttons latch: every message is a press).
    if (allIn(seen, { { 0, 0 }, { 127, 127 } }) && (seen.contains(0) || seen.size() == 1))
        return Mode::latching;

    // Relative codes keep to small steps around their zero.
    if (allIn(seen, { { 1, 15 }, { 113, 127 } }) && !anyIn(seen, { 65, 79 }) && seen.size() > 1)
        return Mode::twosComplement;

    if (allIn(seen, { { 1, 15 }, { 65, 79 } }) && anyIn(seen, { 65, 79 }))
        return Mode::signBit;

    if (allIn(seen, { { 49, 79 } }) && !seen.contains(64) && anyIn(seen, { 49, 62 }) && anyIn(seen, { 66, 79 }))
        return Mode::offset64;

    return Mode::absolute;
}

void HardwareController::learn(bool note, int channel, int number, int value, juce::uint32 now)
{
    const auto key = keyOf(note, channel, number);
    const bool sameAsCurrent = note == (learnKeyNote == 1) && channel == learnKeyChannel && number == learnKeyNumber;

    if (!sameAsCurrent)
    {
        // Still turning an encoder of an earlier step: not a new control.
        if (learnedKeys.contains(key))
            return;

        // The current control is done: a new hardware control belongs to the next one.
        if (learnedCurrent)
            moveToStep(learnIndex + 1);

        if (!learning)
            return;

        learnSeen.clear();
        learnHistory.clear();
        learnKeyNote = note ? 1 : 0;
        learnKeyChannel = channel;
        learnKeyNumber = number;
    }

    if (learnSeen.size() < 64)
        learnSeen.addIfNotAlreadyThere(value);

    if (learnHistory.size() < 64)
        learnHistory.add(value);

    const auto mode = detectMode(note, learnSeen, learnHistory);
    auto target = learnTarget;
    const bool button = mode == Mode::latching || mode == Mode::momentary;

    if (button)
        if (const auto it = buttonTargets.find(target); it != buttonTargets.end())
            target = it->second;

    // One binding per hardware control and per target (a push button and the encoder
    // it sits on are different targets: both kept).
    bindings.erase(std::remove_if(bindings.begin(), bindings.end(), [&](const Binding& b)
    {
        const bool sameKey = b.note == note && b.channel == channel && b.number == number;
        return sameKey || (b.id == target && b.isButton() == button);
    }), bindings.end());

    Binding b;
    b.note = note;
    b.channel = channel;
    b.number = number;
    b.id = target;
    b.mode = mode;
    b.lastValue = value;
    bindings.push_back(b);

    learnedKeys.addIfNotAlreadyThere(key);
    learnedCurrent = true;
    learnedCurrentIsButton = button;
    lastLearnTime = now;

    if (onLearned != nullptr)
        onLearned(b);

    if (button)
        moveToStep(learnIndex + 1);   // a press is complete at once
}

// ============================================================ running

float HardwareController::deltaFrom(Binding& b, int value)
{
    switch (b.mode)
    {
        case Mode::twosComplement: return (float)(value < 64 ? value : value - 128) / 64.0f;
        case Mode::offset64:       return (float)(value - 64) / 64.0f;
        case Mode::signBit:        return (float)((value & 64) != 0 ? -(value & 63) : value) / 64.0f;
        case Mode::absolute:
        {
            // One counter step = 1/127 of the range (the counter is set back to the value).
            const int steps = b.lastValue < 0 ? 0 : value - b.lastValue;
            b.lastValue = value;
            return (float)steps / 127.0f;
        }
        case Mode::latching:
        case Mode::momentary:      return 0.0f;
    }

    return 0.0f;
}

std::vector<HardwareController::Event> HardwareController::poll()
{
    std::vector<juce::MidiMessage> messages;
    {
        const juce::ScopedLock sl(lock);
        messages.swap(pending);
    }

    const auto now = juce::Time::getMillisecondCounter();
    std::vector<Event> events;

    for (const auto& m : messages)
    {
        const bool note = m.isNoteOnOrOff();
        const int channel = m.getChannel();
        const int number = note ? m.getNoteNumber() : m.getControllerNumber();
        const int value = note ? (m.isNoteOn() ? juce::jmax(1, (int)m.getVelocity()) : 0)
                               : m.getControllerValue();

        lastMessageText = (note ? "NOTE " : "CC ") + juce::String(number) + " ch" + juce::String(channel)
                        + " = " + juce::String(value);

        if (learning)
        {
            if (!(note && value == 0))   // note off: nothing to learn
                learn(note, channel, number, value, now);

            continue;
        }

        for (auto& b : bindings)
        {
            if (b.note != note || b.channel != channel || b.number != number)
                continue;

            if (b.mode == Mode::latching || (b.mode == Mode::momentary && value > 0))
                events.push_back({ b.id, true, 0.0f });
            else if (const float delta = deltaFrom(b, value); delta != 0.0f)
                events.push_back({ b.id, false, delta });
        }
    }

    // Learning: an encoder that rests is done; the next step starts.
    if (learning && learnedCurrent && !learnedCurrentIsButton && now - lastLearnTime > encoderRestMs)
        moveToStep(learnIndex + 1);

    return events;
}

void HardwareController::sendValue(const juce::String& id, float normalizedValue)
{
    if (output == nullptr)
        return;

    const int value = juce::jlimit(0, 127, juce::roundToInt(normalizedValue * 127.0f));

    for (auto& b : bindings)
    {
        if (b.id != id || b.note)
            continue;

        if (b.mode == Mode::absolute)
        {
            b.lastValue = value;   // the counter is now here: the next turn starts from it
            output->sendMessageNow(juce::MidiMessage::controllerEvent(b.channel, b.number, value));
        }
        else if (b.mode == Mode::latching)
        {
            // LED (the sketch lights CC 20 / 21 from what it receives).
            output->sendMessageNow(juce::MidiMessage::controllerEvent(b.channel, b.number, normalizedValue >= 0.5f ? 127 : 0));
        }
    }
}

// ============================================================ storage

juce::String HardwareController::describe(const Binding& b)
{
    return (b.note ? "NOTE " : "CC ") + juce::String(b.number) + " ch" + juce::String(b.channel)
         + " (" + modeName(b.mode) + ") -> " + b.id;
}

juce::String HardwareController::bindingsToString() const
{
    juce::Array<juce::var> list;

    for (const auto& b : bindings)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("note", b.note);
        o->setProperty("channel", b.channel);
        o->setProperty("number", b.number);
        o->setProperty("id", b.id);
        o->setProperty("mode", juce::String(modeName(b.mode)));
        list.add(juce::var(o));
    }

    return juce::JSON::toString(juce::var(list), true);
}

void HardwareController::bindingsFromString(const juce::String& text)
{
    bindings.clear();
    const auto parsed = juce::JSON::parse(text);

    if (const auto* list = parsed.getArray())
    {
        for (const auto& v : *list)
        {
            Binding b;
            b.note = (bool)v["note"];
            b.channel = juce::jlimit(1, 16, (int)v.getProperty("channel", 1));
            b.number = juce::jlimit(0, 127, (int)v["number"]);
            b.id = v["id"].toString();
            b.mode = modeFromName(v["mode"].toString());

            if (b.id.isNotEmpty())
                bindings.push_back(b);
        }
    }
}
