#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

// The hardware controller (Arduino Pro Micro, USB-MIDI, Control Surface library).
//
// Its sketch (found again) sends:
//   - 18 encoders: CC 1..18 on channel 1, an absolute counter 0..127 (one step per
//     quadrature edge), and it takes CC back to set those counters;
//   - 5 latching buttons on channel 2: CC 20, 21 (DYN, with LEDs driven by CC 20 / 21
//     sent back) and CC 22, 23, 24 (EQ); every press flips 127 / 0.
// The default map follows the sketch's wiring order (section 1: dynamics + filters,
// section 2: EQ); LEARN corrects it control by control. Nothing else is assumed:
// other ways an encoder can report turns (relative 1/127, 65/63, 1/65) and other
// buttons (notes, momentary 127/0) are recognised from the values while learning.
//
// The controller works on one strip (Studio One's selection, or a click on a name in
// the hub). The hub sends the strip's values back, so the counters in the controller
// always match (no dead ends at 0 / 127) and the DYN LEDs show F.A / G.
class HardwareController : private juce::MidiInputCallback
{
public:
    enum class Mode
    {
        absolute,          // counter 0..127: the change is used (and the counter set back)
        twosComplement,    // relative: 1 = +1, 127 = -1
        offset64,          // relative: 65 = +1, 63 = -1
        signBit,           // relative: 1 = +1, 65 = -1
        latching,          // CC that flips 127 / 0 on every press: every message is a press
        momentary          // note on / off: on = press
    };

    struct Binding
    {
        bool note = false;          // note on/off, else CC
        int channel = 1;            // 1..16
        int number = 0;             // note or CC number
        juce::String id;            // logical parameter (comp.ratio, eq.hf_bell, ...)
        Mode mode = Mode::absolute;
        int lastValue = -1;         // absolute: previous value

        bool isButton() const noexcept { return mode == Mode::latching || mode == Mode::momentary; }
    };

    struct Event
    {
        juce::String id;
        bool press = false;         // button: toggle
        float delta = 0.0f;         // encoder: change of the normalized value
    };

    HardwareController() = default;
    ~HardwareController() override;

    static juce::StringArray getInputNames();
    bool open(const juce::String& inputName);   // also opens the output of the same name
    void close();
    bool isOpen() const noexcept { return input != nullptr; }

    // Message thread, ~30 Hz: what came in since the last call.
    std::vector<Event> poll();

    // Send a strip's value back (counter of an absolute encoder, LED of a button).
    void sendValue(const juce::String& id, float normalizedValue);

    // ---- learning ----
    // Step through these controls: each new hardware control moved is bound to the
    // current one; buttons move on at once, encoders when they rest (0.7 s).
    void startLearning(const juce::StringArray& sequence);
    // Jump to this control (a control moved in the hub while learning).
    void setLearnTarget(const juce::String& id);
    void skip();
    void stopLearning();
    bool isLearning() const noexcept { return learning; }
    const juce::String& getLearnTarget() const noexcept { return learnTarget; }

    std::function<void(const juce::String& id)> onLearnTargetChanged;   // "" = finished
    std::function<void(const Binding&)> onLearned;

    // A button learned for a knob goes to this id instead (HF kHz -> HF bell/shelf).
    std::map<juce::String, juce::String> buttonTargets;

    const juce::String& getLastMessageText() const noexcept { return lastMessageText; }

    const std::vector<Binding>& getBindings() const noexcept { return bindings; }
    void setDefaultBindings();     // the sketch's map
    juce::String bindingsToString() const;
    void bindingsFromString(const juce::String& text);

    static juce::String describe(const Binding& b);

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override;

    void learn(bool note, int channel, int number, int value, juce::uint32 now);
    void moveToStep(int index);
    static Mode detectMode(bool note, const juce::Array<int>& seen, const juce::Array<int>& history);
    static float deltaFrom(Binding& b, int value);

    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;
    juce::CriticalSection lock;
    std::vector<juce::MidiMessage> pending;     // from the MIDI thread

    std::vector<Binding> bindings;

    bool learning = false;
    juce::StringArray learnSequence;
    int learnIndex = -1;
    juce::String learnTarget;
    juce::Array<int> learnSeen;                 // values from the control being learned (set)
    juce::Array<int> learnHistory;              // ... in order
    int learnKeyNote = -1, learnKeyChannel = -1, learnKeyNumber = -1;
    bool learnedCurrent = false;
    bool learnedCurrentIsButton = false;
    juce::uint32 lastLearnTime = 0;
    juce::StringArray learnedKeys;              // hardware controls bound in this round

    juce::String lastMessageText;
};
