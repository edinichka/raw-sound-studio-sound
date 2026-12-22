#include "HubWidgets.h"
#include "OwnStripLookAndFeel.h"
#include "BinaryData.h"
#include <array>

namespace hubwidgets
{

// ============================================================
// VU METER
// ============================================================

void drawVuMeter(juce::Graphics& g, juce::Rectangle<float> area,
                 const juce::String& caption, float vuDb)
{
    g.setColour(juce::Colour(0xfff3e9c6));                    // meter face
    g.fillRoundedRectangle(area, 5.0f);
    g.setColour(juce::Colour(60, 60, 60));
    g.drawRoundedRectangle(area, 5.0f, 1.5f);

    const auto pivot = juce::Point<float>(area.getCentreX(), area.getBottom() - 8.0f);
    const float radius = juce::jmax(10.0f, juce::jmin(area.getWidth() * 0.42f, area.getHeight() - 22.0f));
    const float minAngle = -0.8f;   // radians from vertical
    const float maxAngle = 0.8f;

    const auto angleFor = [&](float db)
    {
        const float position = juce::jmap(juce::jlimit(-20.0f, 3.0f, db), -20.0f, 3.0f, 0.0f, 1.0f);
        return juce::jmap(std::pow(position, 0.6f), minAngle, maxAngle);
    };

    // Scale: black up to 0 VU, red above
    const float fontSize = juce::jlimit(7.0f, 10.0f, area.getHeight() * 0.1f);

    for (const float mark : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float angle = angleFor(mark);
        const auto outer = pivot.getPointOnCircumference(radius, angle);
        const auto inner = pivot.getPointOnCircumference(radius - radius * 0.12f, angle);

        g.setColour(mark > 0.0f ? juce::Colour(0xffc62828) : juce::Colour(30, 30, 30));
        g.drawLine({ inner, outer }, 1.3f);

        if (mark == -20.0f || mark == -10.0f || mark == -5.0f || mark == 0.0f || mark == 3.0f)
        {
            const auto textPoint = pivot.getPointOnCircumference(radius + fontSize, angle);
            g.setFont(fontSize);
            g.drawText(juce::String((int)mark),
                       juce::Rectangle<float>(fontSize * 3.0f, fontSize + 2.0f).withCentre(textPoint),
                       juce::Justification::centred);
        }
    }

    g.setColour(juce::Colour(30, 30, 30));
    g.setFont(juce::Font(fontSize + 1.0f, juce::Font::bold));
    g.drawText("VU " + caption,
               juce::Rectangle<float>(area.getX(), pivot.y - radius * 0.55f, area.getWidth(), fontSize + 4.0f),
               juce::Justification::centred);

    // Needle
    const auto tip = pivot.getPointOnCircumference(radius - 2.0f, angleFor(vuDb));
    g.setColour(juce::Colour(20, 20, 20));
    g.drawLine({ pivot, tip }, 1.4f);
    g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(pivot));
}

void moveNeedle(float& needleDb, float rms)
{
    const float vu = juce::Decibels::gainToDecibels(rms, -60.0f) + 18.0f;
    needleDb += (juce::jlimit(-20.0f, 3.0f, vu) - needleDb) * 0.2f;
}

// ============================================================
// TIME DISPLAY (7 segments + dot, vintage amber)
// ============================================================

namespace
{
    //  segment bits:  a=0 (top) b=1 (top right) c=2 (bottom right) d=3 (bottom)
    //                 e=4 (bottom left) f=5 (top left) g=6 (middle)
    int segmentsFor(juce::juce_wchar c)
    {
        switch (juce::CharacterFunctions::toUpperCase(c))
        {
            case '0': return 0b0111111;
            case '1': return 0b0000110;
            case '2': return 0b1011011;
            case '3': return 0b1001111;
            case '4': return 0b1100110;
            case '5': return 0b1101101;
            case '6': return 0b1111101;
            case '7': return 0b0000111;
            case '8': return 0b1111111;
            case '9': return 0b1101111;
            case '-': return 0b1000000;
            case 'A': return 0b1110111;
            case 'B': return 0b1111100;
            case 'C': return 0b0111001;
            case 'D': return 0b1011110;
            case 'E': return 0b1111001;
            case 'F': return 0b1110001;
            case 'H': return 0b1110110;
            case 'L': return 0b0111000;
            case 'P': return 0b1110011;
            case 'R': return 0b1010000;
            case 'S': return 0b1101101;
            case 'T': return 0b1111000;
            case 'U': return 0b0111110;
            default:  return 0;
        }
    }

    const juce::Colour litColour { 0xffffa726 };
    const juce::Colour unlitColour = juce::Colour(0xffffa726).withAlpha(0.07f);

    // Group sizes: HHH MM SS FFF (10 Mackie characters)
    constexpr int groups[] = { 3, 2, 2, 3 };
    const char* const groupNames[] = { "HOURS", "MINUTES", "SECONDS", "FRAMES" };
}

void TimeDisplay::setText(const juce::String& tenCharacters)
{
    const auto padded = tenCharacters.paddedLeft(' ', 10).substring(0, 10);

    if (padded != text)
    {
        text = padded;
        repaint();
    }
}

void TimeDisplay::drawCharacter(juce::Graphics& g, juce::Rectangle<float> cell, juce::juce_wchar c) const
{
    const int bits = segmentsFor(c);

    const float w = cell.getWidth();
    const float h = cell.getHeight();
    const float t = juce::jmax(2.0f, w * 0.16f);      // segment thickness
    const float skew = w * 0.12f;                      // vintage slant
    const float x0 = cell.getX();
    const float y0 = cell.getY();

    // Horizontal / vertical bar with pointed ends, slanted by 'skew'.
    const auto slantX = [&](float x, float y) { return x + skew * (1.0f - (y - y0) / h); };

    const auto horizontal = [&](float y)
    {
        juce::Path p;
        const float left = x0 + t * 0.6f, right = x0 + w - t * 0.6f;
        p.startNewSubPath(slantX(left, y), y);
        p.lineTo(slantX(left + t * 0.5f, y - t * 0.5f), y - t * 0.5f);
        p.lineTo(slantX(right - t * 0.5f, y - t * 0.5f), y - t * 0.5f);
        p.lineTo(slantX(right, y), y);
        p.lineTo(slantX(right - t * 0.5f, y + t * 0.5f), y + t * 0.5f);
        p.lineTo(slantX(left + t * 0.5f, y + t * 0.5f), y + t * 0.5f);
        p.closeSubPath();
        return p;
    };

    const auto vertical = [&](float x, float top, float bottom)
    {
        juce::Path p;
        top += t * 0.6f;
        bottom -= t * 0.6f;
        p.startNewSubPath(slantX(x, top), top);
        p.lineTo(slantX(x + t * 0.5f, top + t * 0.5f), top + t * 0.5f);
        p.lineTo(slantX(x + t * 0.5f, bottom - t * 0.5f), bottom - t * 0.5f);
        p.lineTo(slantX(x, bottom), bottom);
        p.lineTo(slantX(x - t * 0.5f, bottom - t * 0.5f), bottom - t * 0.5f);
        p.lineTo(slantX(x - t * 0.5f, top + t * 0.5f), top + t * 0.5f);
        p.closeSubPath();
        return p;
    };

    const float top = y0 + t * 0.5f;
    const float middle = y0 + h * 0.5f;
    const float bottom = y0 + h - t * 0.5f;
    const float left = x0 + t * 0.5f;
    const float right = x0 + w - t * 0.5f;

    const juce::Path segments[7] =
    {
        horizontal(top),                 // a
        vertical(right, top, middle),    // b
        vertical(right, middle, bottom), // c
        horizontal(bottom),              // d
        vertical(left, middle, bottom),  // e
        vertical(left, top, middle),     // f
        horizontal(middle)               // g
    };

    for (int i = 0; i < 7; ++i)
    {
        const bool lit = (bits >> i) & 1;

        if (lit)
        {
            // soft glow, then the segment itself
            g.setColour(litColour.withAlpha(0.25f));
            g.strokePath(segments[i], juce::PathStrokeType(t * 0.6f));
        }

        g.setColour(lit ? litColour : unlitColour);
        g.fillPath(segments[i]);
    }
}

void TimeDisplay::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    g.setColour(juce::Colour(8, 6, 2));
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(juce::Colour(60, 60, 60));
    g.drawRoundedRectangle(area, 4.0f, 1.0f);

    area.reduce(8.0f, 4.0f);
    auto labels = area.removeFromBottom(juce::jmax(9.0f, area.getHeight() * 0.22f));

    // 10 digits + 3 colon gaps
    const float colonWidth = area.getHeight() * 0.28f;
    const float digitWidth = (area.getWidth() - colonWidth * 3.0f) / 10.0f;
    const float digitHeight = area.getHeight();
    const float cellWidth = juce::jmin(digitWidth, digitHeight * 0.62f);

    const float totalWidth = cellWidth * 10.0f + colonWidth * 3.0f;
    float x = area.getX() + (area.getWidth() - totalWidth) * 0.5f;

    int index = 0;

    for (int group = 0; group < 4; ++group)
    {
        const float groupStart = x;

        for (int i = 0; i < groups[group]; ++i, ++index)
        {
            drawCharacter(g, juce::Rectangle<float>(x, area.getY(), cellWidth, digitHeight)
                                 .reduced(cellWidth * 0.08f, 0.0f),
                          text[index]);
            x += cellWidth;
        }

        g.setColour(juce::Colour(0xff8a7a5a));
        g.setFont(juce::Font(juce::jmax(8.0f, labels.getHeight() * 0.85f), juce::Font::bold));
        g.drawText(groupNames[group],
                   juce::Rectangle<float>(groupStart - 6.0f, labels.getY(), x - groupStart + 12.0f, labels.getHeight()),
                   juce::Justification::centred);

        if (group < 3)
        {
            // colon
            const float dot = juce::jmax(2.0f, colonWidth * 0.28f);
            const float cx = x + colonWidth * 0.5f;
            g.setColour(litColour);
            g.fillEllipse(cx - dot * 0.5f, area.getY() + digitHeight * 0.3f - dot * 0.5f, dot, dot);
            g.fillEllipse(cx - dot * 0.5f, area.getY() + digitHeight * 0.7f - dot * 0.5f, dot, dot);
            x += colonWidth;
        }
    }
}

// ============================================================
// CONSOLE LOOK
// ============================================================

namespace
{
    namespace col = ownstrip::colours;

    // VU scale of the meter image: printed mark (dB) -> needle angle (degrees from
    // vertical), measured on vu_unlit.png (same table as RSR Bus).
    constexpr float vuMarks[][2] = {
        { -20.0f, -62.0f }, { -10.0f, -48.5f }, { -7.0f, -36.5f }, { -5.0f, -23.5f },
        { -3.0f, -9.2f }, { -2.0f, 3.8f }, { -1.0f, 17.8f }, { 0.0f, 31.0f },
        { 1.0f, 42.0f }, { 2.0f, 53.5f }, { 3.0f, 64.0f } };

    float vuAngle(float db)
    {
        constexpr int n = (int)(sizeof(vuMarks) / sizeof(vuMarks[0]));

        if (db <= vuMarks[0][0])
            return vuMarks[0][1] - 4.0f * juce::jmin(1.0f, (vuMarks[0][0] - db) / 10.0f);

        for (int i = 1; i < n; ++i)
        {
            if (db <= vuMarks[i][0])
            {
                const float f = (db - vuMarks[i - 1][0]) / (vuMarks[i][0] - vuMarks[i - 1][0]);
                return vuMarks[i - 1][1] + f * (vuMarks[i][1] - vuMarks[i - 1][1]);
            }
        }

        return vuMarks[n - 1][1];
    }
}

juce::Image makePlate(int width, int height, float scale)
{
    juce::Image image(juce::Image::RGB, juce::jmax(1, width), juce::jmax(1, height), false);
    juce::Graphics g(image);

    g.setGradientFill(juce::ColourGradient(col::plateTop, 0.0f, 0.0f, col::plateBottom, 0.0f, (float)height, false));
    g.fillAll();

    juce::Random random(360);

    // Long, thin horizontal grain + a little per-pixel grain (as the plug-ins).
    {
        const int nw = juce::jmax(8, width / 40);
        juce::Image streaks(juce::Image::ARGB, nw, juce::jmax(1, height), true);

        for (int y = 0; y < streaks.getHeight(); ++y)
            for (int x = 0; x < nw; ++x)
                streaks.setPixelAt(x, y, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                             .withAlpha(random.nextFloat() * 0.05f));

        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(streaks, juce::Rectangle<float>(0.0f, 0.0f, (float)width, (float)height),
                    juce::RectanglePlacement::stretchToFit);

        juce::Image tile(juce::Image::ARGB, 128, 128, true);

        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
                tile.setPixelAt(x, y, (random.nextBool() ? juce::Colours::white : juce::Colours::black)
                                          .withAlpha(random.nextFloat() * 0.025f));

        g.setTiledImageFill(tile, 0, 0, 1.0f);
        g.fillAll();
    }

    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.05f), (float)width * 0.5f, 0.0f,
                                           juce::Colours::transparentWhite, (float)width * 0.5f, (float)height * 0.6f, true));
    g.fillAll();
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, (float)width * 0.5f, (float)height * 0.45f,
                                           juce::Colours::black.withAlpha(0.18f), 0.0f, 0.0f, true));
    g.fillAll();

    // Screws in the corners.
    const float r = juce::jmax(4.0f, 6.0f * scale);
    const float m = r + 3.0f * scale;

    for (auto p : { juce::Point<float>(m, m), juce::Point<float>((float)width - m, m),
                    juce::Point<float>(m, (float)height - m), juce::Point<float>((float)width - m, (float)height - m) })
    {
        const auto head = juce::Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(p);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(head.translated(0.0f, 1.2f).expanded(0.8f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffa9adb3), head.getX(), head.getY(),
                                               juce::Colour(0xff3d4045), head.getRight(), head.getBottom(), false));
        g.fillEllipse(head);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawEllipse(head, 0.8f);

        const float angle = random.nextFloat() * juce::MathConstants<float>::pi;
        const auto d = juce::Point<float>(std::cos(angle), std::sin(angle)) * (r * 0.75f);
        g.setColour(juce::Colour(0xff1b1c1e));
        g.drawLine({ p - d, p + d }, juce::jmax(1.2f, r * 0.28f));
    }

    return image;
}

namespace
{
    // Smooth 1D value noise (0..1) from a seeded table.
    struct Noise1D
    {
        explicit Noise1D(int seed)
        {
            juce::Random random(seed);

            for (auto& v : table)
                v = random.nextFloat();
        }

        float at(float x) const
        {
            const float f = std::floor(x);
            const int i = (int)f;
            const float t = x - f;
            const float s = t * t * (3.0f - 2.0f * t);
            const float a = table[(size_t)(i & 255)], b = table[(size_t)((i + 1) & 255)];
            return a + (b - a) * s;
        }

        std::array<float, 256> table {};
    };
}

juce::Image makeWood(int width, int height, int seed)
{
    width = juce::jmax(1, width);
    height = juce::jmax(1, height);
    juce::Image image(juce::Image::RGB, width, height, false);

    const Noise1D slow(seed), wobble(seed + 7), fibres(seed + 13);
    juce::Random random(seed + 21);

    const juce::Colour light(0xff8c4c24), dark(0xff3f1d0b), deep(0xff1e0c04);

    {
        juce::Image::BitmapData data(image, juce::Image::BitmapData::writeOnly);

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                // Grain lines run along the cheek (vertical), bent a little.
                const float bend = 9.0f * slow.at((float)y * 0.006f + (float)x * 0.01f)
                                 + 2.5f * wobble.at((float)y * 0.03f);
                const float u = ((float)x + bend) * 0.55f;
                const float ring = 0.5f + 0.5f * std::sin(u + 2.5f * slow.at(u * 0.3f));
                const float line = std::pow(ring, 6.0f);                       // dark late wood
                const float fibre = fibres.at((float)x * 2.3f + (float)y * 0.002f) * 0.25f;

                auto c = light.interpolatedWith(dark, juce::jlimit(0.0f, 1.0f, 0.25f + 0.55f * line + fibre));
                c = c.withMultipliedBrightness(0.92f + 0.12f * random.nextFloat());
                data.setPixelColour(x, y, c);
            }
        }
    }

    juce::Graphics g(image);

    // Lacquer: rounded edge (dark sides, highlight strip), lit from above.
    const float w = (float)width;
    juce::ColourGradient across(deep.withAlpha(0.6f), 0.0f, 0.0f, deep.withAlpha(0.6f), w, 0.0f, false);
    across.addColour(0.18, juce::Colours::transparentBlack);
    across.addColour(0.40, juce::Colours::white.withAlpha(0.10f));
    across.addColour(0.50, juce::Colours::white.withAlpha(0.16f));
    across.addColour(0.62, juce::Colours::white.withAlpha(0.06f));
    across.addColour(0.85, juce::Colours::transparentBlack);
    g.setGradientFill(across);
    g.fillAll();

    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.08f), 0.0f, 0.0f,
                                           juce::Colours::black.withAlpha(0.25f), 0.0f, (float)height, false));
    g.fillAll();

    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawVerticalLine(0, 0.0f, (float)height);
    g.drawVerticalLine(width - 1, 0.0f, (float)height);
    return image;
}

juce::Image makePowderCoat(int width, int height, juce::Colour top, juce::Colour bottom)
{
    width = juce::jmax(1, width);
    height = juce::jmax(1, height);
    juce::Image image(juce::Image::RGB, width, height, false);
    juce::Graphics g(image);

    // Even dark grey, a touch lighter at the top (room light), no metal sheen.
    g.setGradientFill(juce::ColourGradient(top, 0.0f, 0.0f, bottom, 0.0f, (float)height, false));
    g.fillAll();

    // Powder grain: fine light / dark specks, two sizes, tiled (fixed seed).
    juce::Random random(360);
    juce::Image tile(juce::Image::ARGB, 192, 192, true);

    for (int y = 0; y < 192; ++y)
    {
        for (int x = 0; x < 192; ++x)
        {
            const float r = random.nextFloat();
            const auto c = r < 0.5f ? juce::Colours::black : juce::Colours::white;
            tile.setPixelAt(x, y, c.withAlpha(0.018f + 0.045f * random.nextFloat() * random.nextFloat()));
        }
    }

    {
        juce::Graphics t(tile);

        for (int i = 0; i < 900; ++i)   // slightly bigger orange-peel dots
        {
            const float x = random.nextFloat() * 192.0f, y = random.nextFloat() * 192.0f;
            const float d = 1.2f + random.nextFloat() * 1.8f;
            t.setColour((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(0.025f));
            t.fillEllipse(x, y, d, d);
        }
    }

    g.setTiledImageFill(tile, 0, 0, 1.0f);
    g.fillAll();

    // Soft vignette.
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, (float)width * 0.5f, (float)height * 0.45f,
                                           juce::Colours::black.withAlpha(0.14f), 0.0f, 0.0f, true));
    g.fillAll();
    return image;
}

float FaderView::positionForDb(float db)
{
    // Piecewise like a console scale: fine near 0 dB, compressed at the bottom.
    struct Point { float db, pos; };
    constexpr Point taper[] = { { -100.0f, 0.0f }, { -60.0f, 0.06f }, { -40.0f, 0.18f }, { -30.0f, 0.30f },
                                { -20.0f, 0.44f }, { -10.0f, 0.60f }, { -5.0f, 0.69f }, { 0.0f, 0.78f },
                                { 5.0f, 0.89f }, { 10.0f, 1.0f } };

    if (db <= taper[0].db)
        return 0.0f;

    for (size_t i = 1; i < std::size(taper); ++i)
        if (db <= taper[i].db)
            return taper[i - 1].pos + (db - taper[i - 1].db) / (taper[i].db - taper[i - 1].db)
                                        * (taper[i].pos - taper[i - 1].pos);

    return 1.0f;
}

void FaderView::setGain(double g, bool mute)
{
    if (std::abs(g - gain) > 1.0e-6 || mute != muted)
    {
        gain = g;
        muted = mute;
        repaint();
    }
}

void FaderView::paint(juce::Graphics& g)
{
    // Laid out for 110 x 300 (u = 1): scale | ticks | slot with the cap | ticks.
    auto area = getLocalBounds().toFloat();
    const float u = juce::jmin(area.getWidth() / 110.0f, area.getHeight() / 300.0f);
    const float x0 = area.getCentreX() - 55.0f * u;
    const bool known = gain >= 0.0;
    const float db = known ? juce::Decibels::gainToDecibels((float)gain, -100.0f) : 0.0f;

    // dB readout on top (big enough to read at a glance), unless the section draws it.
    if (showsReadout)
    {
        auto readout = area.removeFromTop(30.0f * u).withSizeKeepingCentre(juce::jmin(area.getWidth(), 92.0f * u), 28.0f * u);
        drawLcd(g, readout, !known ? juce::String("--") : db <= -99.0f ? juce::String("-inf")
                                     : (db > 0.05f ? "+" : "") + juce::String(db, 1),
                muted ? ownstrip::colours::ledRed : juce::Colour(0xff7dff8a), juce::Justification::centred);
        area.removeFromTop(8.0f * u);
    }
    else
    {
        area.removeFromTop(4.0f * u);
    }

    // The cap image (cream, ribbed; its line at 48 % of its height) sets the travel ends.
    static const juce::Image capImage = juce::ImageCache::getFromMemory(BinaryData::fader_cap_png, BinaryData::fader_cap_pngSize);
    const float capW = 38.0f * u;
    const float capH = capImage.isValid() ? capW * (float)capImage.getHeight() / (float)capImage.getWidth() : 34.0f * u;
    constexpr float capLine = 0.48f;
    auto travel = area.withTrimmedTop(capH * capLine + 2.0f * u).withTrimmedBottom(capH * (1.0f - capLine) + 2.0f * u);
    const float slotX = x0 + 68.0f * u;
    const auto yFor = [&](float d) { return travel.getBottom() - positionForDb(d) * travel.getHeight(); };

    // Printed scale.
    g.setFont(juce::FontOptions(juce::jmax(8.0f, 10.0f * u), juce::Font::bold));

    for (float mark : { 10.0f, 5.0f, 0.0f, -5.0f, -10.0f, -20.0f, -30.0f, -40.0f, -60.0f, -100.0f })
    {
        const float y = yFor(mark);
        const bool zero = mark == 0.0f;
        g.setColour(zero ? print : print.withAlpha(0.8f));
        g.drawLine(x0 + 34.0f * u, y, x0 + (zero ? 50.0f : 46.0f) * u, y, zero ? 1.8f : 1.0f);
        g.drawLine(slotX + 24.0f * u, y, slotX + 32.0f * u, y, 1.0f);
        const auto text = mark <= -100.0f ? juce::String("-inf") : (mark > 0.0f ? "+" : "") + juce::String((int)mark);
        g.drawText(text, juce::Rectangle<float>(x0, y - 7.0f * u, 32.0f * u, 14.0f * u), juce::Justification::centredRight);
    }

    // Slot.
    const auto slot = juce::Rectangle<float>(slotX - 3.5f * u, travel.getY() - 4.0f * u, 7.0f * u, travel.getHeight() + 8.0f * u);
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    g.drawRoundedRectangle(slot.translated(0.0f, 1.0f), 3.5f * u, 1.0f);
    g.setColour(juce::Colour(0xff0c0c0d));
    g.fillRoundedRectangle(slot, 3.5f * u);

    if (!known)
        return;

    // Cap, with a soft shadow on the plate.
    const float capY = yFor(db);
    const auto cap = juce::Rectangle<float>(capW, capH).withX(slotX - capW * 0.5f).withY(capY - capH * capLine);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(cap.translated(2.5f * u, 6.0f * u).reduced(1.0f * u), 5.0f * u);
    g.setOpacity(1.0f);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(capImage, cap);
}

// ---- fader section (silver) ----

FaderSection::FaderSection()
{
    addAndMakeVisible(fader);

    // Pan: shows Studio One's pan (setting it from the hub comes with working faders).
    panKnob.setComponentID("mix.pan");
    panKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    panKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    panKnob.setRange(0.0, 1.0);
    panKnob.setValue(0.5, juce::dontSendNotification);
    panKnob.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(panKnob);
}

void FaderSection::setCompact(bool shouldBeCompact)
{
    if (compact == shouldBeCompact)
        return;

    compact = shouldBeCompact;
    fader.setVisible(!compact);
    panKnob.setVisible(!compact);
    resized();
    repaint();
}

void FaderSection::setValues(double gain, double pan, bool mute)
{
    fader.setGain(gain, mute);

    if (std::abs(gain - gainValue) > 1.0e-6 || mute != muted)
        compact ? repaint() : repaint(gainValueArea);

    gainValue = gain;
    muted = mute;

    if (std::abs(pan - panValue) > 1.0e-6)
    {
        panValue = pan;
        panKnob.setValue(pan >= 0.0 ? pan : 0.5, juce::dontSendNotification);
        repaint(panValueArea);
    }
}

void FaderSection::resized()
{
    plate = {};

    if (compact)
        return;   // the tiles are placed in paint()

    auto area = getLocalBounds();
    const float u = juce::jmin((float)getWidth() / 200.0f, (float)getHeight() / 310.0f);
    const auto px = [u](float v) { return juce::roundToInt(v * u); };

    area.removeFromTop(px(10.0f));                       // engraved line
    auto right = area.removeFromRight(getWidth() / 2);   // two equal columns

    // Value tiles on top of both columns, the same size.
    const int tileH = px(28.0f);
    const auto tile = [&](juce::Rectangle<int>& column)
    {
        return column.removeFromTop(tileH + px(10.0f)).withSizeKeepingCentre(juce::jmin(column.getWidth() - px(12.0f), px(86.0f)), tileH);
    };
    gainValueArea = tile(area);
    panValueArea = tile(right);

    fader.setShowsReadout(false);
    fader.setBounds(area.reduced(px(4.0f), px(2.0f)));

    right.reduce(px(6.0f), px(4.0f));
    panLabelArea = right.removeFromTop(px(18.0f));
    const int knob = juce::jmin(right.getWidth(), px(70.0f));
    panKnob.setBounds(right.removeFromTop(knob).withSizeKeepingCentre(knob, knob));
}

void FaderSection::paint(juce::Graphics& g)
{
    // Silver powder coat (same grain as the hub's panel).
    if (plate.isNull() || plate.getWidth() != getWidth() || plate.getHeight() != getHeight())
        plate = makePowderCoat(getWidth(), getHeight(), juce::Colour(0xffc3c6ca), juce::Colour(0xffa9acb1));

    const auto r = getLocalBounds().toFloat();
    const float u = compact ? r.getWidth() / 200.0f : juce::jmin(r.getWidth() / 200.0f, r.getHeight() / 310.0f);
    const auto body = r.withTrimmedTop(6.0f * u);

    g.setOpacity(1.0f);
    g.drawImage(plate, body, juce::RectanglePlacement::stretchToFit);

    // Engraved line on top (as between COMP/GATE and EQ), then the plate's edges.
    g.setColour(ownstrip::colours::engraveDark);
    g.drawLine(r.getX() + 4.0f * u, r.getY() + 2.0f * u, r.getRight() - 4.0f * u, r.getY() + 2.0f * u, 1.4f);
    g.setColour(ownstrip::colours::engraveLight);
    g.drawLine(r.getX() + 4.0f * u, r.getY() + 3.4f * u, r.getRight() - 4.0f * u, r.getY() + 3.4f * u, 1.0f);

    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.drawLine(body.getX(), body.getY() + 0.5f, body.getRight(), body.getY() + 0.5f, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.drawLine(body.getX(), body.getBottom() - 0.5f, body.getRight(), body.getBottom() - 0.5f, 1.0f);

    if (compact)
    {
        // Two black tiles: volume | pan.
        auto tiles = body.reduced(6.0f * u, 5.0f * u);
        const float tileW = (tiles.getWidth() - 6.0f * u) * 0.5f;
        auto left = tiles.removeFromLeft(tileW);
        auto right = tiles.removeFromRight(tileW);
        const float db = gainValue >= 0.0 ? juce::Decibels::gainToDecibels((float)gainValue, -100.0f) : 0.0f;
        const auto volume = gainValue < 0.0 ? juce::String("--") : db <= -99.0f ? juce::String("-inf")
                          : (db > 0.05f ? "+" : "") + juce::String(db, 1);
        juce::String panText = "--";

        if (panValue >= 0.0)
        {
            const int amount = juce::roundToInt(std::abs(panValue - 0.5) * 200.0);
            panText = amount == 0 ? juce::String("C") : (panValue < 0.5 ? "L" : "R") + juce::String(amount);
        }

        drawLcd(g, left, volume, muted ? ownstrip::colours::ledRed : juce::Colour(0xff7dff8a), juce::Justification::centred);
        drawLcd(g, right, panText, juce::Colour(0xff7dff8a), juce::Justification::centred);
        return;
    }

    // Column split: fader | pan.
    const float splitX = (float)getWidth() * 0.5f;
    g.setColour(juce::Colours::black.withAlpha(0.22f));
    g.drawLine(splitX, body.getY() + 8.0f * u, splitX, body.getBottom() - 8.0f * u, 1.2f);
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    g.drawLine(splitX + 1.2f, body.getY() + 8.0f * u, splitX + 1.2f, body.getBottom() - 8.0f * u, 1.0f);

    // PAN caption and value.
    g.setColour(juce::Colour(0xff26272a));
    g.setFont(juce::FontOptions(juce::jmax(9.0f, 12.0f * u), juce::Font::bold));
    g.drawText("PAN", panLabelArea, juce::Justification::centred);

    juce::String text = "--";

    if (panValue >= 0.0)
    {
        const int amount = juce::roundToInt(std::abs(panValue - 0.5) * 200.0);
        text = amount == 0 ? juce::String("C") : (panValue < 0.5 ? "L" : "R") + juce::String(amount);
    }

    drawLcd(g, panValueArea.toFloat(), text, juce::Colour(0xff7dff8a), juce::Justification::centred);

    const float db = gainValue >= 0.0 ? juce::Decibels::gainToDecibels((float)gainValue, -100.0f) : 0.0f;
    drawLcd(g, gainValueArea.toFloat(),
            gainValue < 0.0 ? juce::String("--") : db <= -99.0f ? juce::String("-inf") : (db > 0.05f ? "+" : "") + juce::String(db, 1),
            muted ? ownstrip::colours::ledRed : juce::Colour(0xff7dff8a), juce::Justification::centred);
}

void TransportButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    getLookAndFeel().drawToggleButton(g, *this, highlighted, down);

    auto r = getLocalBounds().toFloat();

    if (down)
        r = r.translated(0.0f, 1.0f);

    const float h = r.getHeight() * 0.34f;              // symbol height
    const auto c = r.getCentre().translated(0.0f, -r.getHeight() * 0.02f);
    const juce::Colour cream(0xfff6ecdc);
    juce::Path p;

    const auto triangle = [&p](float x, float y, float w, float height, bool right)
    {
        if (right)
            p.addTriangle(x, y - height * 0.5f, x, y + height * 0.5f, x + w, y);
        else
            p.addTriangle(x + w, y - height * 0.5f, x + w, y + height * 0.5f, x, y);
    };

    switch (symbol)
    {
        case Symbol::rewind:
            triangle(c.x - h * 0.75f, c.y, h * 0.72f, h, false);
            triangle(c.x - h * 0.03f, c.y, h * 0.72f, h, false);
            break;
        case Symbol::forward:
            triangle(c.x - h * 0.69f, c.y, h * 0.72f, h, true);
            triangle(c.x + h * 0.03f, c.y, h * 0.72f, h, true);
            break;
        case Symbol::stop:   // two bars, as the supplied symbol set
            p.addRoundedRectangle(c.x - h * 0.42f, c.y - h * 0.5f, h * 0.3f, h, h * 0.06f);
            p.addRoundedRectangle(c.x + h * 0.12f, c.y - h * 0.5f, h * 0.3f, h, h * 0.06f);
            break;
        case Symbol::play:
            triangle(c.x - h * 0.4f, c.y, h * 0.9f, h * 1.05f, true);
            break;
        case Symbol::record:
            break;
    }

    if (symbol == Symbol::record)
    {
        g.setColour(cream);
        g.setFont(juce::FontOptions(h * 1.05f, juce::Font::bold));
        g.drawText("REC", r, juce::Justification::centred);
        return;
    }

    g.setColour(cream);
    g.fillPath(p);
}

void ChainButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    getLookAndFeel().drawToggleButton(g, *this, highlighted, down);

    // Two chain links, tilted, in the middle of the cap.
    auto area = getLocalBounds().toFloat();

    if (down)
        area = area.translated(0.0f, 1.0f);

    const float s = juce::jmin(area.getWidth(), area.getHeight()) * 0.16f;   // link half-width
    const auto centre = area.getCentre().translated(0.0f, -area.getHeight() * 0.03f);
    const float stroke = juce::jmax(1.3f, s * 0.42f);

    juce::Path links;
    links.addRoundedRectangle(-s * 2.1f, -s, s * 2.6f, s * 2.0f, s);
    links.addRoundedRectangle(-s * 0.5f, -s, s * 2.6f, s * 2.0f, s);

    const auto transform = juce::AffineTransform::rotation(-juce::MathConstants<float>::pi * 0.25f)
                               .translated(centre.x, centre.y);
    const bool on = getToggleState();

    g.setColour(on ? juce::Colour(0xff1c1408) : ownstrip::colours::print.withAlpha(isEnabled() ? 0.9f : 0.4f));
    g.strokePath(links, juce::PathStrokeType(stroke), transform);
}

void drawJoint(juce::Graphics& g, juce::Rectangle<int> module)
{
    const auto r = module.toFloat();
    g.setColour(juce::Colour(0xff0b0c0d));
    g.fillRect(r.withLeft(r.getRight() - 2.0f));
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    g.fillRect(r.withWidth(1.0f));
}

void drawInset(juce::Graphics& g, juce::Rectangle<float> area, float scale)
{
    const float corner = 5.0f * scale;
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    g.fillRoundedRectangle(area, corner);
    g.setColour(col::engraveLight);
    g.drawRoundedRectangle(area.translated(0.0f, 1.2f), corner, 1.2f);
    g.setColour(col::engraveDark);
    g.drawRoundedRectangle(area, corner, 1.2f);
}

void drawLedRow(juce::Graphics& g, juce::Rectangle<float> area, const float* steps, int count,
                float value, bool reduction, int colour)
{
    // Recessed window.
    g.setColour(col::engraveLight);
    g.drawRoundedRectangle(area.translated(0.0f, 1.0f), 2.5f, 1.0f);
    g.setColour(col::window);
    g.fillRoundedRectangle(area, 2.5f);

    const auto inner = area.reduced(3.0f, 2.5f);
    const float pitch = inner.getWidth() / (float)count;

    for (int k = 0; k < count; ++k)
    {
        const auto seg = juce::Rectangle<float>(inner.getX() + (float)k * pitch, inner.getY(), pitch, inner.getHeight());
        const bool lit = reduction ? value <= steps[k] : value >= steps[k];
        const auto c = colour == 0 ? col::ledRed : colour == 1 ? col::ledYellow : col::ledGreen;

        if (lit)
        {
            g.setColour(c.withAlpha(0.28f));
            g.fillRoundedRectangle(seg.reduced(0.6f, 0.0f).expanded(0.0f, 1.0f), 1.5f);
            g.setGradientFill(juce::ColourGradient(c.brighter(0.6f), seg.getCentreX(), seg.getCentreY(),
                                                   c, seg.getX(), seg.getY(), true));
        }
        else
        {
            g.setColour(c.withMultipliedBrightness(0.16f).withMultipliedSaturation(0.7f));
        }

        g.fillRoundedRectangle(seg.reduced(juce::jmax(0.8f, pitch * 0.14f), 0.0f), 1.0f);
    }
}

void drawLcd(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text,
             juce::Colour glow, juce::Justification justification)
{
    const float corner = juce::jmin(4.0f, area.getHeight() * 0.15f);

    g.setColour(col::engraveLight);
    g.drawRoundedRectangle(area.translated(0.0f, 1.0f), corner, 1.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d0f0e), area.getX(), area.getY(),
                                           juce::Colour(0xff030404), area.getX(), area.getBottom(), false));
    g.fillRoundedRectangle(area, corner);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(area, corner, 1.2f);

    const auto textArea = area.reduced(area.getHeight() * 0.22f, 0.0f).toNearestInt();
    g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                juce::jmax(9.0f, area.getHeight() * 0.56f), juce::Font::bold));

    // Glow, then the characters.
    g.setColour(glow.withAlpha(0.22f));
    g.drawFittedText(text, textArea.translated(0, 1), justification, 1, 0.7f);
    g.drawFittedText(text, textArea.translated(1, 0), justification, 1, 0.7f);
    g.setColour(glow);
    g.drawFittedText(text, textArea, justification, 1, 0.7f);

    // Glass reflection.
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.07f), area.getX(), area.getY(),
                                           juce::Colours::white.withAlpha(0.0f), area.getX(), area.getCentreY(), false));
    g.fillRoundedRectangle(area.reduced(1.0f).withHeight(area.getHeight() * 0.45f), corner);
}

void ImageVuMeter::setCaption(const juce::String& text)
{
    if (caption != text)
    {
        caption = text;
        repaint();
    }
}

void ImageVuMeter::setLevel(float dbfs, bool reduction, bool lit)
{
    if (unlitImage.isNull())
    {
        litImage = juce::ImageCache::getFromMemory(BinaryData::vu_lit_png, BinaryData::vu_lit_pngSize);
        unlitImage = juce::ImageCache::getFromMemory(BinaryData::vu_unlit_png, BinaryData::vu_unlit_pngSize);
    }

    isLit = lit;

    const float frameSeconds = 1.0f / 30.0f;
    float target;
    float omega;

    if (reduction)
    {
        // Gain reduction: VU ballistics, critically damped, ~300 ms (as RSR Bus).
        target = juce::jlimit(-24.0f, 0.0f, dbfs);
        omega = 2.0f * juce::MathConstants<float>::pi * 2.1f;
    }
    else
    {
        // Level: like Studio One's peak meters - the needle jumps up to every peak
        // (a kick hit is ~10 ms: a real VU would show it 10+ dB lower) and falls
        // back at ~20 dB/s; a light needle on top of that.
        const float peak = juce::jlimit(-24.0f, 4.0f, dbfs - vuReferenceDb);
        held = peak >= held ? peak : juce::jmax(peak, held - fallDbPerSecond * frameSeconds);
        target = held;
        omega = 2.0f * juce::MathConstants<float>::pi * 9.0f;
    }
    const int steps = 8;
    const float dt = frameSeconds / (float)steps;

    for (int i = 0; i < steps; ++i)
    {
        const float acc = omega * omega * (target - needle) - 2.0f * omega * velocity;
        velocity += acc * dt;
        needle += velocity * dt;
    }

    repaint();
}

void ImageVuMeter::paint(juce::Graphics& g)
{
    const auto& image = isLit ? litImage : unlitImage;
    auto area = getLocalBounds().toFloat();

    if (!image.isValid())
        return;

    const float captionHeight = caption.isNotEmpty() ? juce::jlimit(10.0f, 16.0f, area.getHeight() * 0.11f) : 0.0f;
    const float iw = (float)image.getWidth(), ih = (float)image.getHeight();
    const float sc = juce::jmin(area.getWidth() / iw, (area.getHeight() - captionHeight) / ih);
    const auto box = juce::Rectangle<float>(iw * sc, ih * sc)
                         .withCentre({ area.getCentreX(), area.getY() + ih * sc * 0.5f });

    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRoundedRectangle(box.translated(0.0f, 4.0f * sc).reduced(6.0f * sc), 10.0f * sc);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(1.0f);   // drawImage uses the current colour's alpha: the shadow's 0.45 dimmed the meter
    g.drawImage(image, box);

    const float pivotX = box.getX() + box.getWidth() * (isLit ? 0.4970f : 0.4946f);
    const float pivotY = box.getY() + box.getHeight() * (isLit ? 0.8179f : 0.8167f);
    const float length = box.getHeight() * 0.57f;
    const float angle = juce::degreesToRadians(vuAngle(needle));

    juce::Path p;
    const float w = juce::jmax(1.0f, length * 0.012f);
    p.startNewSubPath(-w, 0.0f);
    p.lineTo(-w * 0.35f, -length);
    p.lineTo(w * 0.35f, -length);
    p.lineTo(w, 0.0f);
    p.closeSubPath();

    const auto turn = juce::AffineTransform::rotation(angle).translated(pivotX, pivotY);
    g.setColour(juce::Colours::black.withAlpha(0.25f));
    g.fillPath(p, turn.translated(2.0f * sc, 3.0f * sc));
    g.setColour(juce::Colour(0xff1b1b1b));
    g.fillPath(p, turn);

    const float capR = box.getHeight() * 0.035f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6a6d72), pivotX - capR, pivotY - capR,
                                           juce::Colour(0xff141416), pivotX + capR, pivotY + capR, false));
    g.fillEllipse(pivotX - capR, pivotY - capR, capR * 2.0f, capR * 2.0f);

    if (captionHeight > 0.0f)
    {
        g.setColour(col::printDim);
        g.setFont(juce::FontOptions(captionHeight * 0.85f, juce::Font::bold));
        g.drawFittedText(caption, juce::Rectangle<float>(area.getX(), box.getBottom() + 1.0f, area.getWidth(), captionHeight).toNearestInt(),
                         juce::Justification::centred, 1, 0.6f);
    }
}

} // namespace hubwidgets
