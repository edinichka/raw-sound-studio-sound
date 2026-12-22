#pragma once

#include <JuceHeader.h>
#include <array>
#include <functional>
#include <map>
#include <vector>

// The hub as a Mackie Control (MCU) device for Studio One.
//
// Studio One sees it like any MCU surface (Preferences -> External Devices ->
// Add -> Mackie Control), through two virtual MIDI ports (e.g. loopMIDI):
//   hub output  -> "Receive From" of the Mackie device in Studio One
//   hub input   <- "Send To"      of the Mackie device in Studio One
//
// Studio One -> hub: LCD text (track names), select LEDs, fader positions,
// channel meters, the time display and transport LEDs.
// hub -> Studio One: buttons (transport, F-keys, select...).
//
// All state is read and changed on the message thread.
class MackieControl : private juce::MidiInputCallback,
                      private juce::AsyncUpdater
{
public:
    // MCU note numbers used here (velocity 127 = press / LED on, 0 = release / off).
    enum Note
    {
        selectFirst = 0x18,          // 0x18..0x1F: Select, channels 1-8 of the bank
        faderTouchFirst = 0x68,      // 0x68..0x6F: fader touch, channels 1-8
        bankLeft = 0x2E,             // previous 8 channels
        bankRight = 0x2F,            // next 8 channels
        f7ShowChannelEditor = 0x3C,  // Studio One default: "Show Channel Editor" (inserts)
        rewind = 0x5B,
        fastForward = 0x5C,
        stop = 0x5D,
        play = 0x5E,
        record = 0x5F
    };

    struct BankStrip
    {
        juce::String name;           // from the LCD's upper row (7 characters)
        bool selected = false;
        float fader = 0.0f;          // 0..1 (14-bit pitch bend from Studio One)
        float meterDb = -60.0f;      // post-fader channel meter, decays like an MCU's LEDs
        juce::uint32 meterTime = 0;  // when Studio One last sent a meter level
    };

    MackieControl();
    ~MackieControl() override;

    // Opens the ports by device name. Returns false if either cannot be opened.
    bool open(const juce::String& inputName, const juce::String& outputName);
    void close();

    bool isInputOpen() const noexcept  { return input != nullptr; }
    bool isOutputOpen() const noexcept { return output != nullptr; }

    static juce::StringArray getInputNames();
    static juce::StringArray getOutputNames();

    // ---- State from Studio One ----
    const std::array<BankStrip, 8>& getBank() const noexcept { return bank; }
    juce::String getSelectedName() const;     // "" if none in this bank
    juce::String getTimeDisplay() const;      // 10 characters, as on the MCU display
    juce::String getLcdRow(int row) const;    // 0 = upper (names), 1 = lower; 56 characters
    bool isLedOn(int note) const;
    int getLedVelocity(int note) const;       // raw value last sent by Studio One (-1 = never)
    int getMessageCount(int note) const;      // how many times Studio One sent this LED
    int getMeterMessageCount() const noexcept { return meterMessages; }

    // Lets the channel meters fall between Studio One's updates (call ~30 Hz).
    // Returns true if any meter moved.
    bool decayMeters();

    // Called on the message thread whenever anything above changed.
    std::function<void()> onStateChanged;

    // ---- Commands to Studio One ----
    void pressButton(int note);               // press + release

    // Fader moves from the hub: touch first, then positions, then release,
    // exactly as a motor fader does, so Studio One does not fight back.
    void setFaderTouch(int channel, bool touched);
    void setFader(int channel, float value);  // 0..1

private:
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void handleAsyncUpdate() override;
    void process(const juce::MidiMessage& message);
    void decodeLcd(const juce::uint8* data, int size);

    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;

    // MIDI thread -> message thread
    juce::CriticalSection queueLock;
    std::vector<juce::MidiMessage> queue;

    std::array<BankStrip, 8> bank;
    juce::String lcd;                         // 2 rows x 56 characters
    std::array<char, 10> timeDigits;          // index 0 = rightmost digit (CC 0x40)
    std::map<int, bool> leds;
    std::map<int, int> ledVelocities;
    std::map<int, int> ledCounts;
    int meterMessages = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MackieControl)
};
