#include "Views.h"
#include "../PluginProcessor.h"

using namespace style;

//==============================================================================
ScaledView::ScaledView (GloriaMeterProcessor& p, float baseW, float baseH, juce::Colour letterbox)
    : proc (p), bw (baseW), bh (baseH), box (letterbox),
      vblank (this, [this]
      {
          if (! isShowing()) return;
          frame();
          repaint();
      })
{
    setOpaque (true);
}

juce::Rectangle<float> ScaledView::contentArea() const
{
    const auto b = getLocalBounds().toFloat();
    if (! fixedAspect()) return b;
    const float s = juce::jmin (b.getWidth() / bw, b.getHeight() / bh);
    return juce::Rectangle<float> (bw * s, bh * s).withCentre (b.getCentre());
}

juce::AffineTransform ScaledView::baseToComponent() const
{
    if (! fixedAspect()) return {};
    const auto a = contentArea();
    return juce::AffineTransform::scale (a.getWidth() / bw).translated (a.getX(), a.getY());
}

float ScaledView::pixelScale() const
{
    const float s = contentArea().getWidth() / bw;
    return s * juce::jmax (1.0f, (float) juce::Component::getApproximateScaleFactorForComponent (this));
}

void ScaledView::paint (juce::Graphics& g)
{
    g.fillAll (box);
    if (staleCaches && (! isTimerRunning() || ! builtOnce))
    {
        builtOnce = true;
        rebuildCaches();
        staleCaches = false;
    }
    g.addTransform (baseToComponent());
    paintContent (g);
}

void ScaledView::resized()
{
    staleCaches = true;
    startTimer (140);   // rebuild once the resizing has paused
}

void ScaledView::timerCallback()
{
    stopTimer();
    rebuildCaches();
    staleCaches = false;
    repaint();
}

void ScaledView::mouseDown (const juce::MouseEvent& e)
{
    clicked (e.position.transformedBy (baseToComponent().inverted()), e);
}

void ScaledView::mouseMove (const juce::MouseEvent& e)
{
    hovered (e.position.transformedBy (baseToComponent().inverted()));
}

void ScaledView::mouseExit (const juce::MouseEvent&)
{
    hovered ({ -1.0f, -1.0f });
}

//==============================================================================
// Dials: two copies of the wallpaper's VU face (its SVG coordinates are used
// as they are: 1920 x 1080, needle pivot at 960, 1400).
namespace dial
{
constexpr float cardW = 480, cardH = 281, pad = 12, gap = 16, bezel = 10, baseW = 1024, baseH = 305;
constexpr float pivotX = 960, pivotY = 1400;

static juce::Rectangle<float> card (int i) { return { pad + (float) i * (cardW + gap), pad, cardW, cardH }; }
static juce::Rectangle<float> face (int i) { return card (i).reduced (bezel); }

// SVG viewBox "80 60 1760 1000", preserveAspectRatio slice, into the face.
static juce::AffineTransform svgToBase (juce::Rectangle<float> f)
{
    const float sc = juce::jmax (f.getWidth() / 1760.0f, f.getHeight() / 1000.0f);
    const float tx = f.getX() - 80.0f * sc + (f.getWidth() - 1760.0f * sc) * 0.5f;
    const float ty = f.getY() - 60.0f * sc + (f.getHeight() - 1000.0f * sc) * 0.5f;
    return juce::AffineTransform::scale (sc).translated (tx, ty);
}

// VU value -> needle angle from vertical (degrees), from the face's scale.
const float pts[][2] = { { -20, -40 }, { -10, -27.5f }, { -7, -20 }, { -5, -12.5f }, { -3, -4.2f }, { -2, 1.7f },
                         { -1, 7.5f }, { 0, 15 }, { 1, 22.5f }, { 2, 30 }, { 3, 39.2f } };
static float angleFor (float vu)
{
    if (vu <= -20.0f) return juce::jmax (-44.0f, -40.0f - (-20.0f - vu) * 0.4f);   // rests on the left pin
    if (vu >= 3.0f)   return juce::jmin (44.0f, 39.2f + (vu - 3.0f) * 7.0f);        // and on the right one
    for (int k = 1; k < 11; ++k)
        if (vu <= pts[k][0])
            return juce::jmap (vu, pts[k - 1][0], pts[k][0], pts[k - 1][1], pts[k][1]);
    return 15.0f;
}

struct Tick { float x1, y1, x2, y2; };
const Tick majorTicks[] = { { 220.8f, 519.0f, 188.7f, 480.7f }, { 429.0f, 379.9f, 405.9f, 335.6f }, { 566.7f, 319.4f, 549.6f, 272.4f },
                       { 711.1f, 277.3f, 700.3f, 228.4f }, { 876.4f, 253.0f, 872.8f, 203.2f }, { 993.4f, 250.5f, 994.9f, 200.5f },
                       { 1110.1f, 259.8f, 1116.6f, 210.3f }, { 1257.6f, 289.2f, 1270.6f, 240.9f } };
const Tick majorRedTicks[] = { { 1400.1f, 337.5f, 1419.2f, 291.3f }, { 1535.0f, 404.1f, 1560.0f, 360.8f }, { 1686.3f, 508.4f, 1717.9f, 469.6f } };
const Tick minorTicks[] = { { 328.1f, 439.2f, 313.8f, 417.5f }, { 504.5f, 344.1f, 494.2f, 320.2f }, { 638.2f, 295.9f, 630.9f, 271.0f },
                       { 793.3f, 262.1f, 789.6f, 236.4f }, { 934.9f, 250.3f, 934.3f, 224.3f }, { 1051.9f, 253.7f, 1054.0f, 227.8f },
                       { 1184.4f, 272.1f, 1189.4f, 246.6f } };
const Tick minorRedTicks[] = { { 1329.7f, 311.0f, 1338.0f, 286.4f }, { 1468.6f, 368.6f, 1480.1f, 345.3f }, { 1612.7f, 453.2f, 1627.5f, 431.8f } };
const Tick pctTicks[] = { { 252.9f, 557.4f, 264.5f, 571.1f }, { 477.8f, 411.3f, 485.7f, 427.5f }, { 693.9f, 332.7f, 698.2f, 350.1f },
                          { 864.1f, 304.2f, 865.7f, 322.1f }, { 1046.3f, 303.4f, 1044.9f, 321.3f }, { 1244.7f, 337.5f, 1240.0f, 354.9f } };

struct Label { const char* text; float x, y, rot, cy; bool red; };   // rotate (rot cx=x cy)
const Label labels[] = {
    { "\xe2\x88\x92" "20", 156.5f, 455.4f, -40.0f, 442.4f, false }, { "\xe2\x88\x92" "10", 382.8f, 304.2f, -27.5f, 291.2f, false },
    { "\xe2\x88\x92" "7", 532.5f, 238.4f, -20.0f, 225.4f, false },  { "\xe2\x88\x92" "5", 689.5f, 192.6f, -12.5f, 179.6f, false },
    { "\xe2\x88\x92" "3", 869.2f, 166.3f, -4.2f, 153.3f, false },   { "\xe2\x88\x92" "2", 996.4f, 163.5f, 1.7f, 150.5f, false },
    { "\xe2\x88\x92" "1", 1123.2f, 173.7f, 7.5f, 160.7f, false },   { "0", 1283.5f, 205.6f, 15.0f, 192.6f, false },
    { "+1", 1438.4f, 258.2f, 22.5f, 245.2f, true }, { "+2", 1585.0f, 330.5f, 30.0f, 317.5f, true }, { "+3", 1749.5f, 443.9f, 39.2f, 430.9f, true } };
const Label pctLabels[] = {
    { "0", 283.8f, 602.1f, -40.0f, 594.1f, false }, { "20", 498.8f, 462.5f, -26.0f, 454.5f, false },
    { "40", 705.5f, 387.2f, -14.0f, 379.2f, false }, { "60", 868.3f, 360.0f, -5.0f, 352.0f, false },
    { "80", 1042.5f, 359.2f, 4.5f, 351.2f, false }, { "100", 1232.3f, 391.8f, 15.0f, 383.8f, false },
    { "%", 1354.1f, 432.6f, 22.0f, 424.6f, false } };

// Smooth value noise (the face's large soft blotches).
inline float hash (int x, int y, int seed)
{
    juce::uint32 h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u + (juce::uint32) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / (float) 0xffffff;
}
inline float valueNoise (float x, float y, int seed)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    float fx = x - (float) xi, fy = y - (float) yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    const float a = hash (xi, yi, seed), b = hash (xi + 1, yi, seed), c = hash (xi, yi + 1, seed), d = hash (xi + 1, yi + 1, seed);
    return juce::jmap (fy, juce::jmap (fx, a, b), juce::jmap (fx, c, d));
}
inline float fbm (float x, float y, int seed)
{
    float s = 0, amp = 0.5f, norm = 0;
    for (int o = 0; o < 3; ++o) { s += amp * valueNoise (x, y, seed + o * 17); norm += amp; x *= 2; y *= 2; amp *= 0.5f; }
    return s / norm;
}

static void fillEllipticalGradient (juce::Graphics& g, float cx, float cy, float rx, float ry,
                             std::initializer_list<std::pair<float, juce::Colour>> stops)
{
    juce::Graphics::ScopedSaveState s (g);
    g.addTransform (juce::AffineTransform::scale (1.0f, ry / rx, cx, cy));
    auto first = *stops.begin(), last = *(stops.end() - 1);
    juce::ColourGradient grad (first.second, cx, cy, last.second, cx + rx, cy, true);
    for (auto& st : stops)
        if (st.first > 0.0f && st.first < 1.0f) grad.addColour (st.first, st.second);
    g.setGradientFill (grad);
    g.fillRect (cx - rx * 3, cy - rx * 3, rx * 6, rx * 6);
}
} // namespace dial

DialsView::DialsView (GloriaMeterProcessor& p)
    : ScaledView (p, dial::baseW, dial::baseH, juce::Colour (0xff0C0804))
{
}

void DialsView::rebuildCaches()
{
    const float pix = pixelScale();
    const int W = juce::jmax (1, juce::roundToInt (dial::baseW * pix)), H = juce::jmax (1, juce::roundToInt (dial::baseH * pix));
    back  = juce::Image (juce::Image::ARGB, W, H, true);
    front = juce::Image (juce::Image::ARGB, W, H, true);
    renderBack (pix);
    {
        juce::Graphics g (front);
        g.addTransform (juce::AffineTransform::scale (pix));
        renderFront (g);
    }
}

void DialsView::renderBack (float pix)
{
    using namespace dial;
    // 1) case, bezels and the faces' amber gradient
    {
        juce::Graphics g (back);
        g.addTransform (juce::AffineTransform::scale (pix));
        {
            juce::ColourGradient bg (juce::Colour (0xff2A1C0E), 0.4f * baseW, 0.0f, juce::Colour (0xff0E0905), 0.4f * baseW, baseH * 1.4f, true);
            bg.addColour (0.55, juce::Colour (0xff17100A));
            g.setGradientFill (bg);
            g.fillRect (0.0f, 0.0f, baseW, baseH);
        }
        for (int i = 0; i < 2; ++i)
        {
            const auto c = card (i);
            juce::Path p; p.addRoundedRectangle (c, 10.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 24, { 0, 8 }).drawForPath (g, p);
            g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff241709), c.getY(), juce::Colour (0xff0A0603), c.getBottom()));
            g.fillPath (p);
            g.setColour (juce::Colour (0x14FFDCAA));
            g.drawRoundedRectangle (c.reduced (0.5f), 10.0f, 1.0f);

            juce::Graphics::ScopedSaveState s (g);
            juce::Path fp; fp.addRoundedRectangle (face (i), 4.0f);
            g.reduceClipRegion (fp);
            g.addTransform (svgToBase (face (i)));
            fillEllipticalGradient (g, 960.0f, 1134.0f, 2016.0f, 1134.0f,
                { { 0.0f, juce::Colour (0xffC4934D) }, { 0.4f, juce::Colour (0xff8E6631) },
                  { 0.75f, juce::Colour (0xff4F3615) }, { 1.0f, juce::Colour (0xff1F1407) } });
        }
    }

    // 2) grain and soft blotches, pixel by pixel (like the SVG's turbulence)
    {
        juce::Image::BitmapData bd (back, juce::Image::BitmapData::readWrite);
        juce::Random rnd (0x474d6574);
        // The SVG filters work in linear RGB: their colours (0.25, 0.17, 0.07) and
        // (0.42, 0.29, 0.12) are these lighter, softer ones in sRGB.
        const juce::Colour grainC (0xff89734A), blotchC (0xffAC9361);
        for (int i = 0; i < 2; ++i)
        {
            const auto f = face (i);
            const auto inv = svgToBase (f).scaled (pix).inverted();
            const auto pr = (f * pix).getSmallestIntegerContainer().getIntersection ({ 0, 0, back.getWidth(), back.getHeight() });
            const int seed = i == 0 ? 3 : 11;
            for (int y = pr.getY(); y < pr.getBottom(); ++y)
                for (int x = pr.getX(); x < pr.getRight(); ++x)
                {
                    float sx = (float) x + 0.5f, sy = (float) y + 0.5f;
                    inv.transformPoint (sx, sy);
                    auto* px = (juce::PixelARGB*) bd.getPixelPointer (x, y);
                    if (px->getAlpha() == 0) continue;
                    px->unpremultiply();
                    float r = px->getRed(), gg = px->getGreen(), b = px->getBlue();
                    const float ag = 0.25f + 0.12f * (rnd.nextFloat() + rnd.nextFloat() - 1.0f);   // fine, even grain
                    r += ((float) grainC.getRed() - r) * ag; gg += ((float) grainC.getGreen() - gg) * ag; b += ((float) grainC.getBlue() - b) * ag;
                    const float ab = juce::jlimit (0.0f, 1.0f, 1.4f * fbm (sx * 0.004f, sy * 0.004f, seed) - 0.75f) * 0.55f;
                    r += ((float) blotchC.getRed() - r) * ab; gg += ((float) blotchC.getGreen() - gg) * ab; b += ((float) blotchC.getBlue() - b) * ab;
                    px->setARGB (px->getAlpha(), (juce::uint8) juce::jlimit (0.0f, 255.0f, r),
                                 (juce::uint8) juce::jlimit (0.0f, 255.0f, gg), (juce::uint8) juce::jlimit (0.0f, 255.0f, b));
                    px->premultiply();
                }
        }
    }

    // 3) scale, numbers and logo
    {
        juce::Graphics g (back);
        g.addTransform (juce::AffineTransform::scale (pix));
        const auto big = fonts.mediumF (44.0f), small = fonts.mediumF (25.0f);
        for (int i = 0; i < 2; ++i)
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path fp; fp.addRoundedRectangle (face (i), 4.0f);
            g.reduceClipRegion (fp);
            g.addTransform (svgToBase (face (i)));

            // Backlight behind the scale: the print reads clearly (much more
            // contrast than the wallpaper, asked for by Loïs on 04/12).
            fillEllipticalGradient (g, 960.0f, 330.0f, 1050.0f, 420.0f,
                { { 0.0f, juce::Colour (0x66F2CF8A) }, { 0.6f, juce::Colour (0x26F2CF8A) }, { 1.0f, juce::Colour (0x00F2CF8A) } });
            const auto ink = juce::Colour (0xff140C04), red = juce::Colour (0xffA8240F);
            auto arc = [&g] (float r, float a0, float a1, juce::Colour c, float w)
            {
                juce::Path p;
                p.addCentredArc (pivotX, pivotY, r, r, 0.0f, juce::degreesToRadians (a0), juce::degreesToRadians (a1), true);
                g.setColour (c);
                g.strokePath (p, juce::PathStrokeType (w));
            };
            arc (1150.0f, -40.0f, 15.0f, ink, 7.0f);
            arc (1163.0f, 15.0f, 39.16f, red, 20.0f);
            arc (1100.0f, -40.0f, 15.0f, ink, 3.5f);
            auto ticks = [&g] (const dial::Tick* t, int n, juce::Colour c, float w)
            {
                g.setColour (c);
                for (int k = 0; k < n; ++k) g.drawLine (t[k].x1, t[k].y1, t[k].x2, t[k].y2, w);
            };
            ticks (majorTicks, 8, ink, 8.0f);
            ticks (majorRedTicks, 3, red, 8.0f);
            ticks (minorTicks, 7, ink, 5.0f);
            ticks (minorRedTicks, 3, red, 5.0f);
            ticks (pctTicks, 6, ink, 4.0f);
            auto text = [&g] (const dial::Label& l, const juce::Font& f, juce::Colour c)
            {
                juce::Graphics::ScopedSaveState t (g);
                g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (l.rot), l.x, l.cy));
                g.setColour (c);
                drawCentredBaseline (g, f, juce::String (juce::CharPointer_UTF8 (l.text)), l.x, l.y);
            };
            for (auto& l : labels)    text (l, big, l.red ? red : ink);
            for (auto& l : pctLabels) text (l, small, ink);

            g.beginTransparencyLayer (0.9f);
            {
                juce::Graphics::ScopedSaveState t (g);
                g.addTransform (juce::AffineTransform::scale (0.9091f).translated (900.0f, 560.0f));
                drawPlanet (g, colour::ink, colour::red, 2.4f, true);
            }
            g.setColour (colour::logoInk);
            drawSpaced (g, fonts.regularF (46.0f), "PLANET GLORIA", 969.7f, 750.0f, 19.3f);
            g.setColour (colour::ink.withAlpha (0.6f));
            g.fillRect (936.0f, 779.0f, 48.0f, 2.0f);
            g.setColour (colour::logoInk);
            drawSpaced (g, fonts.regularF (14.0f), "STUDIO", 963.5f, 809.0f, 7.0f);
            g.endTransparencyLayer();
        }
    }
}

void DialsView::renderFront (juce::Graphics& g)
{
    using namespace dial;
    for (int i = 0; i < 2; ++i)
    {
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path fp; fp.addRoundedRectangle (face (i), 4.0f);
            g.reduceClipRegion (fp);
            g.addTransform (svgToBase (face (i)));
            fillEllipticalGradient (g, 960.0f, 669.6f, 1497.6f, 842.4f,
                { { 0.0f, juce::Colour (0x001E1206) }, { 0.5f, juce::Colour (0x001E1206) }, { 1.0f, juce::Colour (0xb30E0803) } });   // vignette a bit lighter than the wallpaper's (0.9)

            juce::Path glass;
            glass.startNewSubPath (0, 0); glass.lineTo (1920, 0); glass.lineTo (1920, 260);
            glass.quadraticTo (960, 160, 0, 520); glass.closeSubPath();
            juce::ColourGradient gg (juce::Colours::white.withAlpha (0.12f), 0, 0, juce::Colours::white.withAlpha (0.0f), 768, 520, false);
            gg.addColour (0.45, juce::Colours::white.withAlpha (0.04f));
            g.setGradientFill (gg);
            g.fillPath (glass);

            g.setColour (juce::Colours::white.withAlpha (0.18f));
            const float sc[][5] = { { 260, 640, 520, 520, 1.2f }, { 1320, 170, 1540, 110, 1.0f },
                                    { 1500, 720, 1560, 850, 1.0f }, { 760, 120, 840, 168, 0.8f } };
            for (auto& l : sc)
            {
                juce::Path p; p.startNewSubPath (l[0], l[1]); p.lineTo (l[2], l[3]);
                g.strokePath (p, juce::PathStrokeType (l[4], juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
            }
        }
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (face (i).reduced (0.5f), 4.0f, 1.0f);
    }
}

float DialsView::needleAngle (int ch) const
{
    const float pos = proc.engine.out[(size_t) ch].needle.load (std::memory_order_relaxed);
    const float ref = 0.63662f * juce::Decibels::decibelsToGain (proc.calibration());   // rectified average of the reference sine
    const float vu = juce::Decibels::gainToDecibels (pos / ref, -100.0f);
    return dial::angleFor (vu);
}

void DialsView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0C0804));
    if (back.isNull())
        rebuildCaches();
    const auto area = contentArea();
    g.drawImage (back, area, juce::RectanglePlacement::stretchToFit);

    {
    juce::Graphics::ScopedSaveState outer (g);
    g.addTransform (baseToComponent());
    juce::Path needle;
    needle.addQuadrilateral (952, 1400, 968, 1400, 963.5f, 215, 956.5f, 215);
    for (int i = 0; i < 2; ++i)
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path fp; fp.addRoundedRectangle (dial::face (i), 4.0f);
        g.reduceClipRegion (fp);
        g.addTransform (dial::svgToBase (dial::face (i)));
        const auto rot = juce::AffineTransform::rotation (juce::degreesToRadians (needleAngle (i)), dial::pivotX, dial::pivotY);
        g.setColour (juce::Colour (0xff3B2A10).withAlpha (0.28f));
        g.fillPath (needle, rot.translated (14.0f, 12.0f));
        g.setColour (colour::needle);
        g.fillPath (needle, rot);
    }
    }
    g.drawImage (front, area, juce::RectanglePlacement::stretchToFit);
}

//==============================================================================
// Plasma
namespace plasma
{
struct ModeScale
{
    float min, max, knee, kf, red;
    std::vector<float> labels;
    const char* unit;
};

static const ModeScale& scaleFor (int mode)
{
    static const ModeScale peak { -60, 0, -20, 0.4f, -3, { 0, -3, -6, -10, -20, -30, -40, -60 }, "dBFS" };
    static const ModeScale rms  { -60, 0, -20, 0.4f, -6, { 0, -3, -6, -10, -20, -30, -40, -60 }, "dBFS" };
    static const ModeScale vu   { -20, 3, -10, 0.25f, 0, { 3, 2, 1, 0, -1, -2, -3, -5, -7, -10, -20 }, "VU" };
    static const ModeScale lufs { -60, 0, -30, 0.25f, -6, { 0, -6, -9, -14, -18, -23, -30, -60 }, "LUFS" };
    switch (mode) { case params::peak: return peak; case params::rms: return rms; case params::lufs: return lufs; default: return vu; }
}

static float frac (const ModeScale& m, float v)
{
    v = juce::jlimit (m.min, m.max, v);
    return v >= m.knee ? m.kf + (1 - m.kf) * (v - m.knee) / (m.max - m.knee)
                       : m.kf * (v - m.min) / (m.knee - m.min);
}
} // namespace plasma

// The plasma is not scaled as a picture: its window can be any shape (tall and
// thin on the side of a screen). Text and widths follow the width; the
// columns take all the height, with more segments the taller they are.
PlasmaView::PlasmaView (GloriaMeterProcessor& p)
    : ScaledView (p, 200.0f, 480.0f, juce::Colour (0xff070402))
{
}

PlasmaView::Layout PlasmaView::layout() const
{
    Layout L;
    const float W = (float) getWidth(), H = (float) getHeight();
    const float s = juce::jlimit (0.6f, 8.0f, juce::jmin (W / 170.0f, H / 300.0f));   // text stays readable when thin
    L.s = s;
    const float m = 10.0f * s, gap = 8.0f * s, scaleW = 44.0f * s;
    L.colW = juce::jmax (8.0f, (W - 2 * m - 2 * gap - scaleW) * 0.5f);
    L.colX[0] = m;
    L.scaleX = m + L.colW + gap;
    L.scaleW = scaleW;
    L.colX[1] = L.scaleX + scaleW + gap;

    // mode pills: all four if they fit, else one pill that opens a menu
    const auto f = fonts.regularF (12.0f * s);
    const auto names = params::modeNames();
    float total = -6.0f * s;
    for (auto& n : names) total += pillWidth (n, f, 10.0f * s) + 6.0f * s;
    L.allPills = total <= W - 2 * m;
    if (L.allPills)
    {
        float x = (W - total) * 0.5f;
        for (int i = 0; i < 4; ++i)
        {
            const float w = pillWidth (names[i], f, 10.0f * s);
            L.pills[(size_t) i] = { x, 10.0f * s, w, 26.0f * s };
            x += w + 6.0f * s;
        }
    }
    else
    {
        const float w = juce::jmin (W - 2 * m, pillWidth ("LUFS  v", f, 12.0f * s));
        L.pills[0] = { (W - w) * 0.5f, 10.0f * s, w, 26.0f * s };
    }

    L.ledY = 46.0f * s;
    L.ledH = 9.0f * s;
    L.colTop = 64.0f * s;
    const bool lufs = proc.mode() == params::lufs;
    L.readY = 0;
    const float bottom = (lufs ? 30.0f + 12.0f + 34.0f : 30.0f) * s + 8.0f * s;
    L.colH = juce::jmax (40.0f, H - L.colTop - bottom - 6.0f * s);
    L.readY = L.colTop + L.colH + 6.0f * s;
    L.intY = L.readY + 42.0f * s;
    L.reset = { W - m - 46.0f * s, L.intY + 4.0f * s, 46.0f * s, 22.0f * s };
    return L;
}

juce::Rectangle<float> PlasmaView::ledRect (int ch) const
{
    const auto L = layout();
    return { L.colX[ch], L.ledY, L.colW, L.ledH };
}

void PlasmaView::clicked (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto L = layout();
    if (L.allPills)
    {
        for (int i = 0; i < 4; ++i)
            if (L.pills[(size_t) i].contains (p))
            {
                params::setParam (proc.apvts.getParameter (params::id::mode), (float) i);
                return;
            }
    }
    else if (L.pills[0].contains (p))
    {
        juce::PopupMenu menu;
        const auto names = params::modeNames();
        for (int i = 0; i < 4; ++i) menu.addItem (i + 1, names[i], true, proc.mode() == i);
        juce::Component::SafePointer<PlasmaView> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                .withTargetScreenArea (localAreaToGlobal (L.pills[0].toNearestInt())),
                            [safe] (int r)
                            {
                                if (safe != nullptr && r > 0)
                                    params::setParam (safe->proc.apvts.getParameter (params::id::mode), (float) (r - 1));
                            });
        return;
    }
    for (int c = 0; c < 2; ++c)
        if (ledRect (c).expanded (4.0f).contains (p))
        {
            proc.engine.out[(size_t) c].clip.store (false);
            return;
        }
    if (proc.mode() == params::lufs && L.reset.contains (p))
        proc.engine.requestLoudnessReset();
}

void PlasmaView::hovered (juce::Point<float> p)
{
    const auto L = layout();
    int h = -1;
    for (int i = 0; i < (L.allPills ? 4 : 1); ++i) if (L.pills[(size_t) i].contains (p)) h = i;
    if (proc.mode() == params::lufs && L.reset.contains (p)) h = 10;
    const bool hand = h >= 0 || ledRect (0).expanded (4).contains (p) || ledRect (1).expanded (4).contains (p);
    setMouseCursor (hand ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    hover = h;
}

void PlasmaView::frame()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = lastFrame > 0 ? (float) juce::jlimit (0.0, 0.2, now - lastFrame) : 0.016f;
    lastFrame = now;
    const int mode = proc.mode();
    auto& e = proc.engine;
    if (mode != shownMode)
    {
        shownMode = mode;
        for (auto& c : cols) c = Col();
        e.takePeak (0); e.takePeak (1);   // forget peaks from before this view looked
    }

    for (int c = 0; c < 2; ++c)
    {
        auto& col = cols[(size_t) c];
        float v = -200.0f;
        switch (mode)
        {
            case params::peak:
                v = juce::jmax (juce::Decibels::gainToDecibels (e.takePeak (c), -200.0f), col.value - 20.0f * dt);   // falls 20 dB/s
                break;
            case params::rms:
                v = (float) (10.0 * std::log10 (juce::jmax (1.0e-20f, e.out[(size_t) c].rms.load())));
                break;
            case params::lufs:
                v = c == 0 ? e.momentary.load() : e.shortTerm.load();
                break;
            default:
            {
                const float ref = 0.63662f * juce::Decibels::decibelsToGain (proc.calibration());
                v = juce::Decibels::gainToDecibels (e.out[(size_t) c].needle.load() / ref, -200.0f);
                break;
            }
        }
        col.value = v;
        if (v >= col.hold) { col.hold = v; col.holdTime = 2.0f; }           // the held segment stays 2 s
        else if (col.holdTime > 0) col.holdTime -= dt;
        else col.hold -= 15.0f * dt;                                          // then falls 15 dB/s
    }

    if (now - lastReadout > 0.15)   // readable numbers: refreshed ~7 times a second
    {
        lastReadout = now;
        for (auto& col : cols) col.shown = mode == params::peak ? col.hold : col.value;
        integratedShown = e.integrated.load();
    }
}

void PlasmaView::paintContent (juce::Graphics& g)
{
    using namespace plasma;
    const int mode = proc.mode();
    const auto& m = scaleFor (mode);
    const auto L = layout();
    const float s = L.s, W = (float) getWidth(), H = (float) getHeight();

    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff120B05), 0, juce::Colour (0xff070402), H));
    g.fillRect (0.0f, 0.0f, W, H);

    // mode
    const auto names = params::modeNames();
    if (L.allPills)
        for (int i = 0; i < 4; ++i)
            drawPill (g, L.pills[(size_t) i], names[i], i == mode, hover == i, fonts.regularF (12.0f * s));
    else
    {
        drawPill (g, L.pills[0], names[mode], true, hover == 0, fonts.regularF (12.0f * s));
        const auto r = L.pills[0];
        juce::Path tri;
        const float tx = r.getRight() - 11.0f * s, ty = r.getCentreY();
        tri.addTriangle (tx - 3.5f * s, ty - 2.0f * s, tx + 3.5f * s, ty - 2.0f * s, tx, ty + 2.5f * s);
        g.setColour (colour::orangeHi);
        g.fillPath (tri);
    }

    // clip LEDs
    for (int c = 0; c < 2; ++c)
    {
        const bool on = proc.engine.out[(size_t) c].clip.load();
        const juce::Rectangle<float> r (L.colX[c], L.ledY, L.colW, L.ledH);
        if (on)
        {
            g.setColour (colour::clipOn.withAlpha (0.25f));
            g.fillRoundedRectangle (r.expanded (4.0f * s), 6.0f * s);
        }
        g.setColour (on ? colour::clipOn : colour::clipOff);
        g.fillRoundedRectangle (r, 3.0f * s);
    }
    g.setColour (colour::muted);
    g.setFont (fonts.regularF (9.5f * s));
    g.drawText ("CLIP", juce::Rectangle<float> (L.scaleX, L.ledY - 3.0f * s, L.scaleW, L.ledH + 6.0f * s), juce::Justification::centred, false);

    // columns: as many segments as the height allows (about one per 4.5 px)
    const int segments = juce::jlimit (24, 160, juce::roundToInt (L.colH / 4.5f));
    const float segGap = juce::jmax (1.0f, 0.8f * s);
    const float segH = (L.colH - (segments - 1) * segGap) / (float) segments;
    const float fRed = frac (m, m.red);
    for (int c = 0; c < 2; ++c)
    {
        const auto& col = cols[(size_t) c];
        const float f = col.value > -199.0f ? frac (m, col.value) : 0.0f;
        const int hi = col.hold > m.min ? juce::jmin (segments - 1, (int) (frac (m, col.hold) * segments)) : -1;
        for (int k = 0; k < segments; ++k)
        {
            const float sf = (k + 0.5f) / segments;
            const bool red = sf >= fRed, lit = (col.value > m.min && f >= sf) || k == hi;
            const juce::Rectangle<float> r (L.colX[c], L.colTop + L.colH - (k + 1) * (segH + segGap) + segGap, L.colW, segH);
            if (lit)
            {
                const auto glowC = red ? colour::hot : colour::orange;
                g.setColour (glowC.withAlpha (0.16f));
                g.fillRoundedRectangle (r.expanded (3.0f * s, 2.5f * s), 3.0f * s);
                g.setColour (glowC);
            }
            else
                g.setColour (red ? colour::offHot : colour::offOrange);
            g.fillRoundedRectangle (r, juce::jmin (1.0f * s, segH * 0.4f));
        }
    }

    // scale (a label is skipped when it would touch the previous one)
    g.setColour (colour::scale);
    const float fs = juce::jmax (9.5f, 10.5f * s);   // never smaller than 9.5 px
    g.setFont (fonts.regularF (fs));
    float lastY = -1000.0f;
    for (auto v : m.labels)
    {
        const float y = L.colTop + L.colH - frac (m, v) * L.colH;
        if (std::abs (y - lastY) < fs * 1.05f) continue;
        lastY = y;
        g.drawText (signedText (v, 0), juce::Rectangle<float> (L.scaleX - 4.0f * s, y - fs * 0.7f, L.scaleW + 8.0f * s, fs * 1.4f),
                    juce::Justification::centred, false);
    }

    // readouts
    auto readout = [&] (float v, juce::Rectangle<float> r)
    {
        const bool none = v < m.min - 0.05f;
        const auto text = none ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) : minusText (v, 1);
        g.setFont (fonts.mediumF (juce::jmin (juce::jmax (14.0f, 21.0f * s), r.getWidth() * 0.36f)));
        g.setColour (colour::orange.withAlpha (0.25f));
        g.drawText (text, r.translated (0, 0.5f * s), juce::Justification::centred, false);
        g.setColour (colour::orangeHi);
        g.drawText (text, r, juce::Justification::centred, false);
    };
    readout (cols[0].shown, { L.colX[0] - 6.0f * s, L.readY, L.colW + 12.0f * s, 30.0f * s });
    readout (cols[1].shown, { L.colX[1] - 6.0f * s, L.readY, L.colW + 12.0f * s, 30.0f * s });
    g.setColour (colour::muted);
    g.setFont (fonts.regularF (9.5f * s));
    g.drawText (m.unit, juce::Rectangle<float> (L.scaleX - 4.0f * s, L.readY, L.scaleW + 8.0f * s, 30.0f * s), juce::Justification::centred, false);

    if (mode == params::lufs)
    {
        g.setFont (fonts.regularF (8.5f * s));
        g.drawText ("MOMENT.",    juce::Rectangle<float> (L.colX[0] - 8.0f * s, L.readY + 30.0f * s, L.colW + 16.0f * s, 12.0f * s), juce::Justification::centred, false);
        g.drawText ("SHORT-TERM", juce::Rectangle<float> (L.colX[1] - 8.0f * s, L.readY + 30.0f * s, L.colW + 16.0f * s, 12.0f * s), juce::Justification::centred, false);

        const float y = L.intY, h = 30.0f * s, x0 = L.colX[0];
        g.setFont (fonts.regularF (9.0f * s));
        g.drawText ("INT", juce::Rectangle<float> (x0, y, 26.0f * s, h), juce::Justification::centredLeft, false);
        const bool none = integratedShown < -69.0f;
        g.setFont (fonts.mediumF (18.0f * s));
        g.setColour (colour::orangeHi);
        g.drawText (none ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) : minusText (integratedShown, 1),
                    juce::Rectangle<float> (x0 + 24.0f * s, y, L.reset.getX() - x0 - 30.0f * s, h), juce::Justification::centred, false);
        drawPill (g, L.reset, "reset", false, hover == 10, fonts.regularF (10.0f * s));
    }
}

//==============================================================================
// Phase: goniometer (with phosphor-like persistence) and correlation.
namespace phase
{
constexpr float baseW = 320, baseH = 400;
const juce::Rectangle<float> scope { 16.0f, 16.0f, 288.0f, 288.0f };
constexpr float radius = 123.4f;
constexpr int maxPoints = 4096;
}

PhaseView::PhaseView (GloriaMeterProcessor& p)
    : ScaledView (p, phase::baseW, phase::baseH, juce::Colour (0xff070402))
{
    bufL.resize (phase::maxPoints);
    bufR.resize (phase::maxPoints);
}

void PhaseView::rebuildCaches()
{
    const int s = juce::jmax (8, juce::roundToInt (phase::scope.getWidth() * pixelScale()));
    if (trail.isNull() || trail.getWidth() != s)
        trail = juce::Image (juce::Image::ARGB, s, s, true);
}

void PhaseView::frame()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (now - lastReadout > 0.15) { lastReadout = now; corrText = corrShown; }
    corrShown = proc.engine.correlation.load();

    const auto fresh = proc.engine.readScope (bufL.data(), bufR.data(), phase::maxPoints);
    if (trail.isNull()) rebuildCaches();

    trail.multiplyAllAlphas (0.72f);   // the phosphor fades
    const int n = (int) juce::jmin<juce::uint32> (fresh, (juce::uint32) phase::maxPoints);
    if (n <= 0) return;

    // automatic gain: the cloud keeps a readable size whatever the level
    double sum = 0;
    for (int i = phase::maxPoints - n; i < phase::maxPoints; ++i)
        sum += (double) bufL[(size_t) i] * bufL[(size_t) i] + (double) bufR[(size_t) i] * bufR[(size_t) i];
    const float rms = (float) std::sqrt (sum / (2.0 * n));
    const float want = juce::jlimit (0.5f, 60.0f, 0.3f / juce::jmax (rms, 1.0e-5f));
    gain *= std::pow (want / gain, 0.05f);

    const float px = (float) trail.getWidth() / phase::scope.getWidth();
    const float c = (float) trail.getWidth() * 0.5f, R = phase::radius * px;
    juce::Graphics g (trail);
    g.setColour (colour::orangeHi.withAlpha (0.55f));
    const float dot = juce::jmax (1.0f, 1.5f * px);
    const float k = gain * R * juce::MathConstants<float>::sqrt2 * 0.5f;
    for (int i = phase::maxPoints - n; i < phase::maxPoints; ++i)
    {
        const float l = bufL[(size_t) i], r = bufR[(size_t) i];
        const float x = juce::jlimit (0.0f, c * 2, c + (r - l) * k);
        const float y = juce::jlimit (0.0f, c * 2, c - (l + r) * k);
        g.fillRect (x - dot * 0.5f, y - dot * 0.5f, dot, dot);
    }
}

void PhaseView::paintContent (juce::Graphics& g)
{
    using namespace phase;
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff120B05), 0, juce::Colour (0xff070402), baseH));
    g.fillRect (0.0f, 0.0f, baseW, baseH);

    // scope background and guides
    const auto c = scope.getCentre();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1A0F06), c.x, c.y, juce::Colour (0xff080402), c.x + scope.getWidth() * 0.7f, c.y, true));
    g.fillRoundedRectangle (scope, 6.0f);
    const auto guide = juce::Colour (0xff5A3A1A).withAlpha (0.7f);
    g.setColour (guide);
    g.drawEllipse (juce::Rectangle<float> (2 * radius, 2 * radius).withCentre (c), 1.0f);
    {
        juce::Path half, dashed;
        half.addEllipse (juce::Rectangle<float> (radius, radius).withCentre (c));
        const float dashes[] = { 2.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, half, dashes, 2);
        g.fillPath (dashed);
    }
    g.drawLine (c.x, c.y - radius - 4, c.x, c.y + radius + 4, 1.0f);
    {
        const float dashes[] = { 2.0f, 4.0f };
        g.drawDashedLine ({ c.x - radius - 4, c.y, c.x + radius + 4, c.y }, dashes, 2, 1.0f);
    }
    const float d = radius * 0.7071f + 6.0f;
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);
    g.drawLine (c.x + d, c.y - d, c.x - d, c.y + d, 1.0f);
    g.setColour (colour::muted);
    g.setFont (fonts.regularF (12.0f));
    g.drawText ("M", juce::Rectangle<float> (c.x - 10, scope.getY() + 2, 20, 14), juce::Justification::centred, false);
    g.drawText ("L", juce::Rectangle<float> (c.x - d - 14, c.y - d - 14, 14, 14), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (c.x + d, c.y - d - 14, 14, 14), juce::Justification::centred, false);
    g.drawText ("S", juce::Rectangle<float> (scope.getRight() - 16, c.y - 16, 14, 14), juce::Justification::centred, false);

    if (trail.isValid())
        g.drawImage (trail, scope, juce::RectanglePlacement::stretchToFit);

    // correlation
    g.setColour (colour::scale);
    g.setFont (fonts.regularF (11.0f));
    const juce::Rectangle<float> bar (16.0f, 332.0f, 288.0f, 18.0f);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92" "1")), juce::Rectangle<float> (bar.getX(), 314, 30, 14), juce::Justification::centredLeft, false);
    g.drawText ("0",  juce::Rectangle<float> (bar.getCentreX() - 15, 314, 30, 14), juce::Justification::centred, false);
    g.drawText ("+1", juce::Rectangle<float> (bar.getRight() - 30, 314, 30, 14), juce::Justification::centredRight, false);

    constexpr int N = 32;
    const float segW = (bar.getWidth() - (N - 1)) / (float) N;
    const float cr = corrShown;
    for (int k = 0; k < N; ++k)
    {
        const float v = -1.0f + (k + 0.5f) * 2.0f / N;
        const bool neg = v < 0;
        const bool lit = cr >= 0 ? (v >= 0 && v <= cr) : (v < 0 && v >= cr);
        const juce::Rectangle<float> r (bar.getX() + k * (segW + 1.0f), bar.getY(), segW, bar.getHeight());
        if (lit)
        {
            const auto glowC = neg ? colour::hot : colour::orange;
            g.setColour (glowC.withAlpha (0.16f));
            g.fillRoundedRectangle (r.expanded (2.5f, 3.0f), 3.0f);
            g.setColour (glowC);
        }
        else
            g.setColour (neg ? colour::offHot : colour::offOrange);
        g.fillRoundedRectangle (r, 1.0f);
    }

    g.setColour (colour::muted);
    g.setFont (fonts.regularF (10.0f));
    g.drawText ("CORRELATION", juce::Rectangle<float> (60.0f, 358.0f, 110.0f, 26.0f), juce::Justification::centredRight, false);
    g.setFont (fonts.mediumF (21.0f));
    g.setColour (corrText < 0 ? colour::hot : colour::orangeHi);
    g.drawText (signedText (corrText, 2), juce::Rectangle<float> (180.0f, 358.0f, 90.0f, 26.0f), juce::Justification::centredLeft, false);
}
