#pragma once

#include <JuceHeader.h>

namespace hubwidgets
{
    // ---- Console look (same as RSR Strip / Bus) ----

    // Brushed dark aluminium plate with corner screws (fixed seed: never shimmers).
    juce::Image makePlate(int width, int height, float scale);

    // Powder-coated steel: matte, fine grain, no brushing. Default: the hub's dark grey.
    juce::Image makePowderCoat(int width, int height,
                               juce::Colour top = juce::Colour(0xff2f3033),
                               juce::Colour bottom = juce::Colour(0xff26272a));

    // Wooden end cheek of a vintage console (lacquered hardwood, vertical grain).
    juce::Image makeWood(int width, int height, int seed);

    // The joint between two modules side by side (strips, bus panels): a dark groove
    // on the right edge, a faint highlight on the left one.
    void drawJoint(juce::Graphics& g, juce::Rectangle<int> module);

    // Engraved frame / slightly darker inset plate for a section.
    void drawInset(juce::Graphics& g, juce::Rectangle<float> area, float scale);

    // One row of meter LEDs from left to right (images of the plug-ins' meters).
    //   steps: thresholds in dB; lit when value <= step (reduction) or >= step (level).
    void drawLedRow(juce::Graphics& g, juce::Rectangle<float> area, const float* steps, int count,
                    float value, bool reduction, int colour /* 0 red, 1 yellow, 2 green */);

    // LCD window: black glass, glowing text (track names from the Mackie display).
    void drawLcd(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text,
                 juce::Colour glow, juce::Justification justification);

    // The plug-ins' VU meter (vu_lit / vu_unlit images) with a needle on the printed
    // VU scale (-20..+3). Level mode (peak meter ballistics, as Studio One's mixer):
    // the "0" mark = vuReferenceDb dBFS. Reduction mode: GR in dB
    // (0 at the "0" mark, 1 dB at "-1" ... 20 dB at "-20"), like RSR Bus.
    // StereoLink button between two strips: square push button with a chain symbol.
    class ChainButton : public juce::ToggleButton
    {
    public:
        ChainButton() : juce::ToggleButton("") {}
        void paintButton(juce::Graphics& g, bool highlighted, bool down) override;
    };

    // Channel fader (Studio One's volume): long-throw slot, printed dB scale, cap.
    class FaderView : public juce::Component
    {
    public:
        // gain factor as Studio One reports it (1 = 0 dB); < 0 = unknown.
        void setGain(double gain, bool mute);
        void setPrintColour(juce::Colour c) { print = c; repaint(); }
        void setShowsReadout(bool shows) { showsReadout = shows; repaint(); }   // dB tile on top
        void paint(juce::Graphics& g) override;

        // Studio One-like taper: +10 dB at the top, 0 dB at ~3/4, -inf at the bottom.
        static float positionForDb(float db);

    private:
        double gain = -1.0;
        bool muted = false;
        juce::Colour print { 0xff26272a };
        bool showsReadout = true;
    };

    // Fader + pan on a silver powder-coated plate, two columns (fader | pan), with an
    // engraved line on top as between the sections of a strip.
    class FaderSection : public juce::Component
    {
    public:
        FaderSection();

        void setValues(double gain, double pan, bool mute);   // < 0: unknown

        // Folded: no fader and knob, just the values in two black tiles.
        void setCompact(bool shouldBeCompact);
        void paint(juce::Graphics& g) override;
        void resized() override;

    private:
        FaderView fader;
        juce::Slider panKnob;
        double panValue = -1.0;
        double gainValue = -1.0;
        bool muted = false;
        bool compact = false;
        juce::Rectangle<int> panLabelArea, panValueArea, gainValueArea;   // value tiles on top, same height
        juce::Image plate;
    };

    // Transport button: dark cap with a printed symbol (rewind, forward, stop, play, record).
    class TransportButton : public juce::ToggleButton
    {
    public:
        enum class Symbol { rewind, forward, stop, play, record };
        explicit TransportButton(Symbol s) : juce::ToggleButton(""), symbol(s) {}
        void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

    private:
        Symbol symbol;
    };

    class ImageVuMeter : public juce::Component
    {
    public:
        static constexpr float vuReferenceDb = 0.0f;     // dBFS at the "0" mark (as the DAW's meters)

        void setLevel(float dbfs, bool reduction, bool lit);   // call ~30 Hz
        void setCaption(const juce::String& text);

        void paint(juce::Graphics& g) override;

    private:
        float needle = -20.0f, velocity = 0.0f;
        float held = -24.0f;                               // level mode: peak with fall
        static constexpr float fallDbPerSecond = 20.0f;
        bool isLit = true;
        juce::String caption;
        juce::Image litImage, unlitImage;
    };

    // Analogue VU meter face with a needle. vuDb: -20..+3 VU.
    void drawVuMeter(juce::Graphics& g, juce::Rectangle<float> area,
                     const juce::String& caption, float vuDb);

    // VU ballistics (~300 ms): moves the needle towards an RMS level.
    // 0 VU = -18 dBFS RMS. Call ~30 times a second.
    void moveNeedle(float& needleDb, float rms);

    // Vintage segment display for the Studio One time (Mackie time display):
    //   HHH : MM : SS : FFF   with HOURS / MINUTES / SECONDS / FRAMES under it.
    // Lit segments glow amber, unlit ones are faintly visible.
    class TimeDisplay : public juce::Component
    {
    public:
        // 10 characters as the Mackie display sends them (left to right).
        void setText(const juce::String& tenCharacters);

        void paint(juce::Graphics& g) override;

    private:
        void drawCharacter(juce::Graphics& g, juce::Rectangle<float> cell, juce::juce_wchar c) const;

        juce::String text { "          " };
    };
}
