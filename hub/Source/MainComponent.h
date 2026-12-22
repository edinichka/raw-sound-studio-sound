#pragma once

#include <JuceHeader.h>
#include "Hub.h"
#include "MackieControl.h"
#include "HubWidgets.h"
#include "TrackOrder.h"
#include "AutoMatcher.h"
#include "HardwareController.h"
#include "ChannelStripPanel.h"
#include "OwnStripLookAndFeel.h"

// Hub window, in the console look of RSR Strip / Bus:
//   [ transport: time, << >> stop play rec, BANK < >, ORDER | Mackie ports          ]
//   [ channels in Studio One's order, each bus compressor after its channels, scrolling ]
//   [ status line                                                                  ]
//
// Where track names, numbers and post-fader levels come from:
//   1. Studio One itself, through each RSR Strip / Bus (PreSonus Plug-In Extensions,
//      DawTrackContext): full name, channel number, colour, fader, mute, selection.
//   2. Without those (another host, older plug-in builds): Mackie Control. A plug-in
//      gets its LCD name automatically by comparing its own level with the Mackie
//      channel meters (AutoMatcher), or by LINK; the order is learned from the Mackie
//      banks (TrackOrder, ORDER) and the post-fader level is the Mackie channel meter.
// Mackie Control also gives the transport and the time display.
class MainComponent : public juce::Component,
                      private Hub::Listener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // ---- One channel, a vertical strip ----
    //   VU (post-fader from Mackie; the plug-in's level when the track is out of view)
    //   COMP / GATE gain reduction LEDs (RSR Strip)
    //   COMP / GATE / FILTER, EQ
    //   LINK, BUS (which bus compressor the channel is shown with)
    //   LCD: track number and name
    // StereoLink (ST) buttons sit between neighbouring strips, on the line between
    // COMP/GATE/FILTER and EQ.
    class ChannelStrip : public juce::Component
    {
    public:
        ChannelStrip(Hub& hub, const LinkState& link);

        void updateFrom(const LinkState& link, int trackNumber);
        void updateParameters(const LinkState& link, const juce::StringArray& ids);
        void updateLevels(const LinkState& link);
        void tickMeters();                                     // ~30 Hz

        void setSelected(bool shouldBeSelected);
        void setLinkInProgress(bool inProgress);
        std::function<void()> onLinkClicked;

        void setBusName(const juce::String& busName);   // "" = none
        void setHighlight(const juce::String& logicalId) { panel.setHighlight(logicalId); }
        std::function<void()> onBusClicked;

        // A control moved in this strip (LEARN uses it), a click on the name plate
        // (the hardware controller then works on this strip).
        std::function<void(const juce::String& logicalId)> onControlTouched;
        std::function<void()> onFocusClicked;
        void mouseDown(const juce::MouseEvent& e) override;

        // y of the COMP/GATE - EQ line (strip coordinates): where ST buttons go.
        int getDividerY() const;

        // Mackie channel showing this track (-1 = not in view), its post-fader meter.
        void setMackieChannel(int channel, float meterDb);
        int getMackieChannel() const noexcept { return mackieChannel; }
        const juce::String& getName() const noexcept { return name; }

        static int widthForScale(float layoutScale);

        // What is shown: COMP / GATE / FILTER, EQ (both when there is room, else one of
        // them: a click on COMP / on the bar switches) and the fader section (full, or
        // folded to two value tiles - the VIEW button).
        void setSections(bool showDynamics, bool showEq, bool switchable, bool faderShown, float layoutScale);
        std::function<void()> onDynamicsClicked;

        void paint(juce::Graphics& g) override;
        void paintOverChildren(juce::Graphics& g) override;
        void resized() override;

        const juce::String linkId;

    private:
        juce::String name, plugin;     // name: from Mackie (LINK / automatic)
        LinkState::Daw daw;            // from Studio One itself, when it reports
        int number = 0;
        bool selected = false;
        int mackieChannel = -1;
        float mackieMeterDb = -60.0f;
        float rms[2] { 0.0f, 0.0f };
        float peak = 0.0f;
        float gr[2] { 0.0f, 0.0f };
        bool hasGr = false;
        float scale = 1.0f;

        our360::ChannelStripPanel panel;
        juce::Component panelClip;     // shows the parts of the panel that are not folded
        bool dynamicsShown = true, eqShown = true, switchable = false, faderShown = true;
        juce::Rectangle<int> foldedBarArea;   // "COMP / GATE / FILTER" bar when folded
        hubwidgets::FaderSection fader;
        hubwidgets::ImageVuMeter vu;
        juce::ToggleButton linkButton { "LINK" }, busButton { "BUS" };
        juce::Rectangle<int> grArea, nameArea;
    };

    // ---- Bus: RSR Bus, in the row after the channels bound to it ----
    class BusPanel : public juce::Component
    {
    public:
        explicit BusPanel(Hub& hub);

        void setLink(const LinkState* link);
        void updateParameters(const LinkState& link, const juce::StringArray& ids);
        void updateLevels(const LinkState& link);
        void setMackieChannel(int channel, float meterDb);
        void tick();                                          // ~30 Hz

        // Name shown (Studio One's, else Mackie's): channels are bound to it.
        juce::String displayName() const;
        static int widthForHeight(int height);
        void setFaderShown(bool shouldShow);

        void paint(juce::Graphics& g) override;
        void resized() override;

        juce::String linkId;
        juce::String name;

    private:
        struct Knob
        {
            const char* id;
            const char* title;
            our360::PushSlider slider;
            juce::Label title_, value;
        };

        void setValue(const juce::String& id, float v, const juce::String& text);

        Hub& hub;
        bool updating = false;
        bool hasGr = false;
        float grDb = 0.0f, rms = 0.0f;
        int mackieChannel = -1;
        float mackieMeterDb = -60.0f;
        LinkState::Daw daw;
        float scale = 1.0f;
        juce::Rectangle<int> lcdArea;

        hubwidgets::ImageVuMeter grMeter, outMeter;
        hubwidgets::FaderSection fader;
        bool faderShown = true;
        std::array<Knob, 8> knobs {{
            { "bus.threshold", "THRESH", {}, {}, {} }, { "bus.ratio", "RATIO", {}, {}, {} },
            { "bus.attack", "ATTACK", {}, {}, {} },    { "bus.release", "RELEASE", {}, {}, {} },
            { "bus.makeup", "MAKEUP", {}, {}, {} },    { "bus.sc_hpf", "S/C HPF", {}, {}, {} },
            { "bus.mix", "MIX", {}, {}, {} },          { "sat.drive", "TUBE", {}, {}, {} } }};
        juce::ToggleButton compIn { "COMP IN" }, tube { "TUBE" };
    };

    void linksChanged() override;
    void parametersChanged(const juce::String& linkId, const juce::StringArray& logicalIds) override;
    void levelsChanged(const juce::String& linkId) override;
    void timerCallback() override;

    void rebuildStrips();
    void mackieStateChanged();
    void openMackiePorts();
    void refreshPortLists();
    void updateSelection();
    void updateMackieChannels();
    juce::String describeMackieBank() const;

    // Order and number of a link: Studio One's channel index when it reports it,
    // else the order learned over Mackie Control (-1 = not known).
    int orderOf(const LinkState& link) const;
    void updateStatus();
    void showMessage(const juce::String& text);

    // ---- names: automatic (AutoMatcher) and manual (LINK) ----
    void autoMatchTick();
    bool needsName(const LinkState& link) const;
    int findMackieChannelFor(const juce::String& trackName) const;

    void requestLink(const juce::String& linkId);
    void finishLink(const juce::String& trackName);
    void stepBankSearch();
    void endBankSearch(const juce::String& failureMessage);

    enum class BankSearch { idle, rewinding, stepping };
    juce::String pendingLinkId;
    BankSearch bankSearch = BankSearch::idle;
    int bankSearchWaitTicks = 0;
    int bankSearchSteps = 0;
    juce::String lastBankSignature;

    // ---- order ----
    juce::StringArray visibleNames() const;
    juce::String bankSignature() const;
    void bankMaybeChanged();
    void saveTrackOrder();

    // ORDER: pages through every bank once to learn Studio One's full order,
    // then returns to the bank that was shown.
    void startOrderScan();
    void stepOrderScan();
    enum class OrderScan { idle, rewinding, stepping, returning };
    OrderScan orderScan = OrderScan::idle;
    int orderScanWait = 0, orderScanPosition = 0, orderScanHome = -1, orderScanSteps = 0;
    juce::String orderScanStart, orderScanLast;
    int autoScanCountdown = -1;   // ticks until the scan after the Mackie ports opened

    TrackOrder trackOrder;
    AutoMatcher matcher;
    juce::String shownSignature;

    // ---- hardware controller (USB-MIDI): works on the selected strip ----
    void openController();
    void controllerTick();
    void setControllerTarget(const juce::String& linkId);
    void learnClicked();
    juce::String learnStripId() const;    // strip that shows the control being learned
    void sendControllerValues();          // the target strip's values to the controller
    HardwareController controller;
    juce::String controllerTarget;        // strip the controller works on
    juce::String lastStudioOneSelection;  // follow Studio One's selection when it changes
    struct SentValue { float value; juce::uint32 time; };
    std::map<juce::String, SentValue> controllerValues;   // "link|id": fast turns do not wait for the plug-in

    // ---- StereoLink: one ST button between each two neighbouring strips ----
    void pairClicked(size_t leftIndex);
    void refreshStereoButtons();
    std::vector<std::unique_ptr<hubwidgets::ChainButton>> pairButtons;

    // ---- buses: each bus follows the channels bound to it (BUS on the strip) ----
    std::vector<const LinkState*> orderedBuses() const;
    static juce::String displayNameOf(const LinkState& link);
    void busClicked(const juce::String& channelLinkId);
    BusPanel* findBus(const juce::String& linkId);
    std::vector<std::unique_ptr<BusPanel>> busPanels;

    // The row as shown: strips and bus panels, left to right.
    std::vector<juce::Component*> row;

    void layoutStrips();
    ChannelStrip* findStrip(const juce::String& linkId);

    // Declared first: outlives every component that uses it.
    ownstrip::LookAndFeel lookAndFeel;

    Hub hub;

    juce::Viewport viewport;
    juce::Component stripsContainer;
    std::vector<std::unique_ptr<ChannelStrip>> strips;

    juce::String statusText, messageText;
    int messageTicks = 0;

    // ---- Mackie Control ----
    MackieControl mackie;
    std::array<std::unique_ptr<MackieControl>, 3> extenders;

    std::vector<const MackieControl*> mackieUnits() const;
    const MackieControl::BankStrip* mackieChannel(int index) const;
    juce::String mackieSelectedName() const;
    int openExtenderCount() const;
    juce::ApplicationProperties settings;

    hubwidgets::TimeDisplay timeDisplay;
    using TB = hubwidgets::TransportButton;
    TB rewindButton { TB::Symbol::rewind }, forwardButton { TB::Symbol::forward }, stopButton { TB::Symbol::stop },
       playButton { TB::Symbol::play }, recordButton { TB::Symbol::record };
    juce::ToggleButton bankLeftButton { "<" }, bankRightButton { ">" }, orderButton { "ORDER" };
    juce::Label inputLabel { {}, "MCU IN" }, outputLabel { {}, "MCU OUT" };
    juce::ComboBox inputBox, outputBox;
    juce::Label controllerLabel { {}, "CONTROLLER" };
    juce::ComboBox controllerBox;
    juce::ToggleButton learnButton { "LEARN" }, clearButton { "RESET" };
    juce::ToggleButton viewButton { "VIEW" };
    bool faderShown = true;          // fader section, else value tiles (VIEW), remembered
    bool dynamicsSelected = true;    // one half at a time: COMP / GATE / FILTER, else EQ, remembered

    juce::Image background, leftWood, rightWood;
    juce::Rectangle<int> transportArea, statusArea, leftCheek, rightCheek;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
