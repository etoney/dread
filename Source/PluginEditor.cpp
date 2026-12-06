#include "PluginEditor.h"

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"
#endif

//==============================================================================
namespace pal
{
const juce::Colour ironDark  { 0xff1d1815 };
const juce::Colour iron      { 0xff3a322c };
const juce::Colour rustDeep  { 0xff4a1d0c };
const juce::Colour rust      { 0xff9a4518 };
const juce::Colour rustLight { 0xffc0702a };
const juce::Colour paint     { 0xffd6c7a6 };   // dirty cream stencil paint
const juce::Colour paintDim  { 0xffa8997c };
const juce::Colour signal    { 0xffd2452a };   // rusty red for active things
const juce::Colour signalHot { 0xffff6a3d };
}

namespace tex
{
inline float hash (int x, int y, int seed)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffffu) / 16777215.0f;
}
inline float smooth (float t) { return t * t * (3.0f - 2.0f * t); }
inline float smoothstep (float a, float b, float x) { return smooth (juce::jlimit (0.0f, 1.0f, (x - a) / (b - a))); }
inline float vnoise (float x, float y, int seed)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = x - (float) xi, fy = y - (float) yi;
    const float a = hash (xi, yi, seed), b = hash (xi + 1, yi, seed), c = hash (xi, yi + 1, seed), d = hash (xi + 1, yi + 1, seed);
    const float u = smooth (fx), v = smooth (fy);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
inline float fbm (float x, float y, int seed, int octaves)
{
    float s = 0, amp = 0.5f, f = 1, norm = 0;
    for (int i = 0; i < octaves; ++i) { s += amp * vnoise (x * f, y * f, seed + i * 31); norm += amp; f *= 2.03f; amp *= 0.5f; }
    return s / norm;
}
struct RGB { float r, g, b; };
inline RGB rgb (juce::Colour c) { return { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }; }
inline RGB mix (RGB a, RGB b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
inline RGB mul (RGB a, float k) { return { a.r * k, a.g * k, a.b * k }; }

// Rusty iron colour at logical position (x, y)
inline RGB rustAt (float x, float y, float rustBias, int seed)
{
    const float n      = fbm (x / 170.0f, y / 170.0f, seed, 4);
    const float detail = fbm (x / 36.0f, y / 36.0f, seed + 7, 3);
    const float fine   = vnoise (x / 7.0f, y / 7.0f, seed + 13);
    const float mask   = smoothstep (0.45f, 0.62f, n + (detail - 0.5f) * 0.35f + rustBias);
    RGB base = mix (rgb (pal::ironDark), rgb (pal::iron), detail);
    RGB r    = mix (rgb (pal::rustDeep), rgb (pal::rust), fbm (x / 20.0f, y / 20.0f, seed + 3, 2));
    if (fine > 0.72f) r = mix (r, rgb (pal::rustLight), (fine - 0.72f) * 2.5f);
    return mix (base, r, mask);
}

// Paint-chip a rendered image: knock out chunks of alpha with noise, plus grain.
inline void distress (juce::Image& img, float scale, float wear, int seed)
{
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < bd.height; ++y)
        for (int x = 0; x < bd.width; ++x)
        {
            auto c = bd.getPixelColour (x, y);
            if (c.getAlpha() == 0) continue;
            const float n = fbm ((float) x / (7.0f * scale), (float) y / (7.0f * scale), seed, 3);
            const float chip = n < wear ? 0.08f : 1.0f;
            const float grain = 0.7f + 0.3f * hash (x, y, seed + 99);
            bd.setPixelColour (x, y, c.withMultipliedAlpha (chip * grain));
        }
}

inline juce::Font stencil (float size) { return juce::Font (juce::FontOptions ("Impact", size, juce::Font::plain)); }
inline juce::Font plainBold (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }

inline juce::Image distressedText (const juce::String& text, int w, int h, juce::Font font, juce::Colour col,
                                   juce::Justification just, float scale, float wear, int seed, float kerning = 0.0f)
{
    juce::Image img (juce::Image::ARGB, juce::roundToInt ((float) w * scale), juce::roundToInt ((float) h * scale), true);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setColour (col);
        g.setFont (font.withExtraKerningFactor (kerning));
        g.drawText (text, 0, 0, w, h, just, false);
    }
    distress (img, scale, wear, seed);
    return img;
}
} // namespace tex

//==============================================================================
// The Castle Danger crest: a castle silhouette under a blood moon, on a riveted iron medallion.
static void drawCastleCrest (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    const float R = std::min (r.getWidth(), r.getHeight()) * 0.5f;

    // iron ring
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (r.translated (1.5f, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a5a4c), c.x - R * 0.6f, c.y - R * 0.8f, juce::Colour (0xff1a1410), c.x + R, c.y + R, true));
    g.fillEllipse (r);
    g.setColour (pal::rust.withAlpha (0.55f)); g.drawEllipse (r.reduced (1.0f), 1.6f);
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi + 0.39f;
        const float rx = c.x + std::cos (a) * R * 0.88f, ry = c.y + std::sin (a) * R * 0.88f;
        g.setColour (juce::Colour (0xff8a7a68)); g.fillEllipse (rx - 1.8f, ry - 1.8f, 3.6f, 3.6f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (rx - 1.8f, ry - 1.8f, 3.6f, 3.6f, 0.6f);
    }

    // night sky + blood moon
    const auto inner = r.reduced (R * 0.2f);
    const float ir = inner.getWidth() * 0.5f;
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip; clip.addEllipse (inner);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a0c08), c.x, inner.getY(), juce::Colour (0xff080505), c.x, inner.getBottom(), false));
    g.fillEllipse (inner);
    const juce::Rectangle<float> moon (c.x - ir * 0.55f, inner.getY() + ir * 0.12f, ir * 1.1f, ir * 1.1f);
    juce::DropShadow (pal::signalHot.withAlpha (0.55f), (int) (ir * 0.45f), {}).drawForPath (g, [&] { juce::Path p; p.addEllipse (moon); return p; }());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff7a4a), moon.getX() + moon.getWidth() * 0.35f, moon.getY() + moon.getHeight() * 0.3f,
                                             juce::Colour (0xff8a1408), moon.getRight(), moon.getBottom(), true));
    g.fillEllipse (moon);
    g.setColour (juce::Colour (0x40400000));
    g.fillEllipse (moon.getX() + moon.getWidth() * 0.55f, moon.getY() + moon.getHeight() * 0.25f, moon.getWidth() * 0.16f, moon.getWidth() * 0.16f);
    g.fillEllipse (moon.getX() + moon.getWidth() * 0.25f, moon.getY() + moon.getHeight() * 0.55f, moon.getWidth() * 0.12f, moon.getWidth() * 0.12f);

    // castle silhouette
    const float x0 = inner.getX(), y0 = inner.getY(), w = inner.getWidth(), h = inner.getHeight();
    auto X = [&] (float f) { return x0 + f * w; };
    auto Y = [&] (float f) { return y0 + f * h; };
    juce::Path castle;
    auto tower = [&] (float l, float rgt, float top, int merlons)
    {
        castle.addRectangle (X (l), Y (top), X (rgt) - X (l), Y (1.05f) - Y (top));
        const float mw = (rgt - l) / (float) (merlons * 2 - 1);
        for (int i = 0; i < merlons; ++i)
            castle.addRectangle (X (l + (float) i * 2.0f * mw), Y (top - 0.06f), X (l + mw) - X (l), Y (0.06f) - Y (0.0f) + 0.5f);
    };
    tower (0.08f, 0.30f, 0.50f, 3);           // left tower
    tower (0.70f, 0.92f, 0.50f, 3);           // right tower
    tower (0.38f, 0.62f, 0.36f, 3);           // keep
    tower (0.30f, 0.70f, 0.64f, 5);           // curtain wall
    castle.addTriangle (X (0.08f), Y (0.44f), X (0.19f), Y (0.27f), X (0.30f), Y (0.44f));   // spires
    castle.addTriangle (X (0.70f), Y (0.44f), X (0.81f), Y (0.27f), X (0.92f), Y (0.44f));
    castle.setUsingNonZeroWinding (true);
    g.setColour (juce::Colour (0xff070505)); g.fillPath (castle);
    // gate + lit windows
    juce::Path gate;
    gate.addRectangle (X (0.44f), Y (0.84f), X (0.56f) - X (0.44f), Y (0.2f) - Y (0.0f));
    gate.addEllipse (X (0.44f), Y (0.79f), X (0.56f) - X (0.44f), Y (0.1f) - Y (0.0f));
    g.setColour (juce::Colour (0xff2a0c06)); g.fillPath (gate);
    g.setColour (pal::signalHot.withAlpha (0.9f));
    for (auto p : { juce::Point<float> (0.19f, 0.62f), { 0.81f, 0.62f }, { 0.5f, 0.5f } })
        g.fillRect (X (p.x) - w * 0.018f, Y (p.y), w * 0.036f, h * 0.07f);
}


// TORMENT's emblem: three bloody claw marks gouged into a riveted iron medallion.
static void drawDreadEmblem (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    const float R = std::min (r.getWidth(), r.getHeight()) * 0.5f;
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (r.translated (1.5f, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a5a4c), c.x - R * 0.6f, c.y - R * 0.8f, juce::Colour (0xff1a1410), c.x + R, c.y + R, true));
    g.fillEllipse (r);
    g.setColour (pal::rust.withAlpha (0.55f)); g.drawEllipse (r.reduced (1.0f), 1.6f);
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi + 0.39f;
        const float rx = c.x + std::cos (a) * R * 0.88f, ry = c.y + std::sin (a) * R * 0.88f;
        g.setColour (juce::Colour (0xff8a7a68)); g.fillEllipse (rx - 1.8f, ry - 1.8f, 3.6f, 3.6f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (rx - 1.8f, ry - 1.8f, 3.6f, 3.6f, 0.6f);
    }
    const auto inner = r.reduced (R * 0.2f);
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip; clip.addEllipse (inner);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a0e08), c.x, inner.getY(), juce::Colour (0xff0a0605), c.x, inner.getBottom(), false));
    g.fillEllipse (inner);
    // three claw slashes: tapered gouges swiped top-right to bottom-left, glowing blood edges
    const float w = inner.getWidth(), h = inner.getHeight(), x0 = inner.getX(), y0 = inner.getY();
    for (int k = 0; k < 3; ++k)
    {
        const float off = ((float) k - 1.0f) * 0.2f;
        const juce::Point<float> a (x0 + w * (0.70f + off), y0 + h * (0.12f + 0.03f * (float) k));
        const juce::Point<float> b (x0 + w * (0.30f + off), y0 + h * (0.88f - 0.03f * (float) k));
        const juce::Point<float> mid ((a.x + b.x) * 0.5f + w * 0.05f, (a.y + b.y) * 0.5f);
        const float half = w * 0.045f;                                    // widest in the middle, sharp at both ends
        const auto n = juce::Point<float> (b.y - a.y, a.x - b.x) / a.getDistanceFrom (b);
        juce::Path slash;
        slash.startNewSubPath (a);
        slash.quadraticTo (mid + n * half * 2.0f, b);
        slash.quadraticTo (mid - n * half * 2.0f, a);
        slash.closeSubPath();
        juce::DropShadow (pal::signalHot.withAlpha (0.55f), (int) (w * 0.07f), {}).drawForPath (g, slash);
        g.setColour (pal::signal); g.fillPath (slash);
        juce::Path core;
        core.startNewSubPath (a);
        core.quadraticTo (mid + n * half * 0.8f, b);
        core.quadraticTo (mid - n * half * 0.8f, a);
        core.closeSubPath();
        g.setColour (juce::Colour (0xff1a0402)); g.fillPath (core);
    }
}

//==============================================================================
DreadLookAndFeel::DreadLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, pal::paintDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, pal::paintDim);
    setColour (juce::ComboBox::textColourId, pal::paint);
    setColour (juce::ComboBox::arrowColourId, pal::signal);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1411));
    setColour (juce::PopupMenu::textColourId, pal::paint);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pal::rust);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, pal::paint);
    setColour (juce::TextButton::textColourOffId, pal::paint);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1a1411));
    setColour (juce::AlertWindow::textColourId, pal::paint);
    setColour (juce::AlertWindow::outlineColourId, pal::rust);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f0b09));
    setColour (juce::TextEditor::textColourId, pal::paint);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff5a3420));
    setColour (juce::TextEditor::focusedOutlineColourId, pal::rustLight);
    setColour (juce::TextEditor::highlightColourId, pal::rust.withAlpha (0.6f));
    setColour (juce::CaretComponent::caretColourId, pal::signalHot);

    // small rust texture used on every knob face
    rustDisc = juce::Image (juce::Image::ARGB, 128, 128, true);
    juce::Image::BitmapData bd (rustDisc, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
        {
            const float n = tex::fbm ((float) x / 22.0f, (float) y / 22.0f, 501, 4);
            const float a = tex::smoothstep (0.5f, 0.7f, n);
            const auto c = tex::rustAt ((float) x * 2.0f, (float) y * 2.0f, 0.3f, 777);
            bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (c.r, c.g, c.b, a * 0.85f));
        }
}

juce::Font DreadLookAndFeel::getComboBoxFont (juce::ComboBox&) { return tex::plainBold (13.0f); }
juce::Font DreadLookAndFeel::getLabelFont (juce::Label& l) { return l.getFont(); }
juce::Font DreadLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return tex::stencil (juce::jmin (17.0f, (float) h * 0.62f)).withExtraKerningFactor (0.08f); }

void DreadLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getName() == "raiseHell")   // the big red button
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r.translated (1.0f, 2.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (down ? pal::rustDeep : (hi ? pal::signalHot : pal::signal), r.getCentreX(), r.getY(),
                                                 down ? juce::Colour (0xff3a0e06) : pal::rustDeep, r.getCentreX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (hi ? juce::Colour (0xffffb08a) : juce::Colour (0xff2a0a05)); g.drawRoundedRectangle (r, 3.0f, 1.4f);
        return;
    }
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (1.0f, 1.5f), 3.0f);
    g.setGradientFill (juce::ColourGradient (down ? pal::rustDeep : juce::Colour (0xff3a2a20), 0, r.getY(),
                                             down ? juce::Colour (0xff2a120a) : juce::Colour (0xff17110e), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (hi ? pal::rustLight : juce::Colour (0xff6a3a20)); g.drawRoundedRectangle (r, 3.0f, 1.2f);
}

void DreadLookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& w, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    auto r = w.getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff1a1411)); g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (pal::rustDeep.withAlpha (0.5f), 0, 0, juce::Colours::transparentBlack, 0, r.getHeight() * 0.6f, false));
    g.fillRect (r);
    g.setColour (pal::rust); g.drawRect (r, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (r.reduced (2.0f), 1.0f);
    for (auto p : { juce::Point<float> (8, 8), { r.getRight() - 8, 8 }, { 8, r.getBottom() - 8 }, { r.getRight() - 8, r.getBottom() - 8 } })
    {
        g.setColour (juce::Colour (0xff6a5a4c)); g.fillEllipse (p.x - 3, p.y - 3, 6, 6);
        g.setColour (pal::rust.withAlpha (0.6f)); g.drawEllipse (p.x - 3, p.y - 3, 6, 6, 1.0f);
    }
    g.setColour (pal::paint);
    layout.draw (g, textArea.toFloat());
}

void DreadLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float thick = juce::jmax (2.5f, r * 0.13f);

    // grimy track + rusty value arc
    juce::Path track; track.addCentredArc (c.x, c.y, r - thick, r - thick, 0, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff120e0c)); g.strokePath (track, juce::PathStrokeType (thick + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff3a2418)); g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (c.x, c.y, r - thick, r - thick, 0, startAngle, angle, true);
    const auto arcCol = s.isMouseOverOrDragging() ? pal::signalHot : pal::signal;
    g.setColour (arcCol.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (thick + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (arcCol);
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // worn iron knob body
    const float br = r - thick * 2.1f;
    if (br < 4.0f) return;
    const juce::Rectangle<float> body (c.x - br, c.y - br, br * 2, br * 2);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillEllipse (body.translated (1.5f, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a5a4c), c.x - br * 0.5f, c.y - br * 0.7f,
                                             juce::Colour (0xff17120f), c.x + br * 0.6f, c.y + br, true));
    g.fillEllipse (body);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addEllipse (body);
        g.reduceClipRegion (clip);
        // offset the rust texture per knob so they don't all match
        const float off = (float) (((juce::uint64) (juce::pointer_sized_int) &s >> 4) % 64);
        g.setOpacity (0.9f);
        g.drawImage (rustDisc, body.expanded (br * 0.4f).translated (-off * 0.3f, off * 0.2f), juce::RectanglePlacement::stretchToFit);
    }
    // knurled rim
    g.setColour (juce::Colour (0xff0f0b09).withAlpha (0.8f));
    for (int i = 0; i < 28; ++i)
    {
        const float a = (float) i / 28.0f * juce::MathConstants<float>::twoPi;
        g.drawLine (c.x + std::cos (a) * br * 0.86f, c.y + std::sin (a) * br * 0.86f,
                    c.x + std::cos (a) * br, c.y + std::sin (a) * br, 1.0f);
    }
    g.setColour (juce::Colour (0xff0b0807)); g.drawEllipse (body, 1.2f);

    // chipped paint pointer
    juce::Path p; p.addRoundedRectangle (-1.6f, -br * 0.92f, 3.2f, br * 0.6f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x + 0.8f, c.y + 1.0f));
    g.setColour (pal::paint);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));
}

void DreadLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    if (b.getButtonText().isEmpty()) // gate step: a rusty indicator lamp
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r.translated (1.0f, 1.5f), 2.5f);
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (pal::signalHot, r.getCentreX(), r.getCentreY(), pal::rustDeep, r.getX(), r.getY(), true));
            g.fillRoundedRectangle (r, 2.5f);
            g.setColour (pal::signalHot.withAlpha (0.18f)); g.drawRoundedRectangle (r.expanded (1.5f), 3.0f, 2.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a221d), r.getX(), r.getY(), juce::Colour (0xff15110f), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 2.5f);
        }
        g.setColour (hi ? pal::rustLight : juce::Colour (0xff4a2c1c)); g.drawRoundedRectangle (r, 2.5f, 1.0f);
        return;
    }
    auto box = r.removeFromLeft (r.getHeight()).reduced (3.0f);
    g.setColour (on ? pal::signal : juce::Colour (0xff1a1411)); g.fillRoundedRectangle (box, 2.0f);
    g.setColour (juce::Colour (0xff5a3420)); g.drawRoundedRectangle (box, 2.0f, 1.0f);
    if (on) { g.setColour (pal::paint); g.drawLine (box.getX() + 3, box.getCentreY(), box.getCentreX() - 1, box.getBottom() - 3, 2.0f);
              g.drawLine (box.getCentreX() - 1, box.getBottom() - 3, box.getRight() - 3, box.getY() + 3, 2.0f); }
    g.setColour (pal::paint); g.setFont (tex::plainBold (12.0f));
    g.drawText (b.getButtonText().toUpperCase(), r.withTrimmedLeft (6.0f), juce::Justification::centredLeft);
}

void DreadLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff221b17), 0, 0, juce::Colour (0xff120e0c), 0, (float) height, false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.isMouseOver() ? pal::rustLight : juce::Colour (0xff5a3420));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) width - 14.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (pal::signal); g.fillPath (arrow);
}

//==============================================================================
TormentEditor::TormentEditor (TormentProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    setOpaque (true);

    auto sec = [&] (const juce::String& title, std::vector<Knob*> ks) { sections.push_back ({ title, std::move (ks), {} }); };
    sec ("DRONE",  { makeKnob ("droneLevel", "Level"), makeKnob ("droneDetune", "Twist"), makeKnob ("droneFold", "Fold"), makeKnob ("droneSub", "Sub") });
    sec ("METAL",  { makeKnob ("metalLevel", "Level"), makeKnob ("metalResonance", "Bow"), makeKnob ("metalTone", "Tone") });
    sec ("AIR",    { makeKnob ("airLevel", "Level"), makeKnob ("airMotion", "Motion") });
    sec ("MACROS", { makeKnob ("dread", "TORMENT", true), makeKnob ("torment", "CRUSH", true) });
    sec ("FILTER / AMP", { makeKnob ("cutoff", "Cutoff"), makeKnob ("resonance", "Reso"), makeKnob ("envAmount", "Env"),
                           makeKnob ("attack", "Attack"), makeKnob ("decay", "Decay"), makeKnob ("sustain", "Sustain"), makeKnob ("release", "Release") });
    sec ("FX", { makeKnob ("ringMix", "Ring"), makeKnob ("ringFreq", "Ring Hz"), makeKnob ("wobble", "Wobble"),
                 makeKnob ("delayMix", "Delay"), makeKnob ("delayFeedback", "Feedback"), makeKnob ("reverbMix", "Reverb"), makeKnob ("reverbSize", "Size") });
    sec ("STEP SEQUENCER", { makeKnob ("gateDepth", "Depth"), makeKnob ("seqSteps", "Steps"), makeKnob ("seqSwing", "Swing") });
    sec ("STING",  { makeKnob ("stingLevel", "Level"), makeKnob ("outputDb", "Output") });
    sec ("BROKEN PIANO",   { makeKnob ("pianoLevel", "Level"), makeKnob ("pianoBreak", "Break") });
    sec ("DEMON WHISPERS", { makeKnob ("whisperLevel", "Level"), makeKnob ("whisperDemon", "Demon") });
    sec ("HELL'S BELLS",   { makeKnob ("bellLevel", "Level"), makeKnob ("bellSinister", "Sinister") });
    sec ("DISTORTION",     { makeKnob ("distDrive", "Drive"), makeKnob ("distTone", "Tone"), makeKnob ("distMix", "Mix") });
    sec ("RUSTY CHAINS",   { makeKnob ("chainLevel", "Level"), makeKnob ("chainRattle", "Rattle"), makeKnob ("chainRust", "Rust") });
    sec ("TWISTED STRINGS", { makeKnob ("symphonyLevel", "Level"), makeKnob ("symphonyTwist", "Sinister") });
    sec ("DEMENTED PIPE ORGAN", { makeKnob ("organLevel", "Level"), makeKnob ("organDement", "Dement"), makeKnob ("organStops", "Stops") });
    sec ("GHOST PIANO", { makeKnob ("ghostLevel", "Level"), makeKnob ("ghostBreak", "Break") });
    sec ("HEARTBEAT", { makeKnob ("heartLevel", "Level"), makeKnob ("heartRate", "Rate"), makeKnob ("heartPanic", "Panic") });

    proc.refreshUserPresets();
    rebuildPresetMenu();
    presetBox.onChange = [this] { presetMenuChanged(); };
    addAndMakeVisible (presetBox);
    saveButton.setTooltip ("Save the current settings as a new preset");
    saveButton.onClick = [this] { showSaveDialog(); };
    addAndMakeVisible (saveButton);
    hellButton.setName ("raiseHell");
    hellButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    hellButton.setTooltip ("Randomly (but musically) re-roll every effect for a new texture");
    hellButton.onClick = [this]
    {
        const auto character = proc.raiseHell();
        hellText = "HELL RAISED: " + character;
        hellFade = 1.0f; flicker = 1.0f;
        repaint();
    };
    addAndMakeVisible (hellButton);

    gateRateBox.addItemList ({ "1/8", "1/16", "1/32", "1/16T" }, 1);
    delayTimeBox.addItemList ({ "1/4", "1/8.", "1/8", "1/16" }, 1);
    distTypeBox.addItemList ({ "Tube", "Tape", "Fuzz", "Wavefold", "Bitcrush", "Blown Speaker" }, 1);
    stingTypeBox.addItemList ({ "Slam", "Shriek Stabs", "Sub Boom", "Metal Crash" }, 1);
    // DRONE TYPE selector, grouped by character (item order = parameter order, so the headings don't shift indices)
    {
        struct G { const char* heading; int first, last; };
        static constexpr G groups[] = { { "THE ORIGINAL", 0, 0 }, { "DEEP & HEAVY", 1, 3 }, { "METAL & MACHINE", 4, 6 },
                                        { "VOICES & SPIRITS", 7, 11 }, { "DISSONANCE", 12, 14 }, { "SWARMS & STATIC", 15, 16 } };
        for (const auto& gr : groups)
        {
            droneTypeBox.addSectionHeading (gr.heading);
            for (int t = gr.first; t <= gr.last; ++t) droneTypeBox.addItem (dread::droneTypeName (t), t + 1);
        }
    }
    droneTypeBox.setTooltip ("DRONE TYPE: the engine behind the drone. Classic Saws is the original Torment drone");
    addAndMakeVisible (droneTypeBox);
    droneTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "droneType", droneTypeBox);
    for (auto* b : { &dronePrev, &droneNext }) { b->setName ("droneStep"); addAndMakeVisible (*b); }
    dronePrev.onClick = [this] { stepDroneType (-1); };
    droneNext.onClick = [this] { stepDroneType (+1); };
    dronePrev.setTooltip ("Previous drone type"); droneNext.setTooltip ("Next drone type");

    addAndMakeVisible (gateRateBox); addAndMakeVisible (delayTimeBox); addAndMakeVisible (distTypeBox); addAndMakeVisible (stingTypeBox);
    stingTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "stingType", stingTypeBox);
    gateRateAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "gateRate", gateRateBox);
    delayTimeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "delayTime", delayTimeBox);
    distTypeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "distType", distTypeBox);

    laneEditor.setComponentID ("lanes");
    addAndMakeVisible (laneEditor);
    addAndMakeVisible (seqOnButton);
    seqOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "seqOn", seqOnButton);
    seqOnButton.setTooltip ("Switch the step sequencer on. Off, Torment plays exactly as it did before");
    gateRateBox.setTooltip ("How long each step is, locked to your song's tempo");
    sections[6].knobs[0]->slider.setTooltip ("GATE lane: how far the dark (unlit) steps drop the volume");
    sections[6].knobs[1]->slider.setTooltip ("Pattern length for every lane (steps past it are dimmed)");
    sections[6].knobs[2]->slider.setTooltip ("Delays every second step for a shuffle: 0 = straight, about 67% = triplet swing");
    addAndMakeVisible (stingZone);
    stingZoneAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "stingZone", stingZone);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (24);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffc9bc9f));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff171210));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff4a3a2c));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::signal.withAlpha (0.8f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::rust.withAlpha (0.35f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, juce::Colour (0xff221b17));
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, pal::paint);
    addAndMakeVisible (keyboard);

    addChildComponent (updateBadge);
    updateBadge.setFont (tex::stencil (13.0f));
    setSize (1120, 932);
    startTimerHz (20);
}

TormentEditor::~TormentEditor() { dialog.reset(); setLookAndFeel (nullptr); }

//==============================================================================
void TormentEditor::rebuildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    const int f = proc.getNumFactoryPresets();
    presetBox.addSectionHeading ("FACTORY PRESETS");
    for (int i = 0; i < f; ++i)
    {
        if (proc.getProgramName (i) == "Grave Pressure") { presetBox.addSeparator(); presetBox.addSectionHeading ("DRONE TYPES"); }
        if (proc.getProgramName (i) == "Shifting Spirits") { presetBox.addSeparator(); presetBox.addSectionHeading ("STEP SEQUENCER"); }
        presetBox.addItem (proc.getProgramName (i), i + 1);
    }
    const auto user = proc.getUserPresetNames();
    presetBox.addSeparator();
    presetBox.addSectionHeading ("USER PRESETS");
    if (user.isEmpty()) presetBox.addItem ("(none yet: click SAVE)", 8999), presetBox.setItemEnabled (8999, false);
    for (int i = 0; i < user.size(); ++i) presetBox.addItem (user[i], f + i + 1);
    presetBox.addSeparator();
    presetBox.addItem ("Delete current user preset...", kDeleteId);
    presetBox.setItemEnabled (kDeleteId, proc.isUserPreset (proc.getCurrentProgram()));
    presetBox.addItem ("Refresh preset list", kRefreshId);
    presetBox.addItem ("Show presets folder", kShowFolderId);
    lastPresetId = proc.getCurrentProgram() + 1;
    presetBox.setSelectedId (lastPresetId, juce::dontSendNotification);
}

void TormentEditor::stepDroneType (int delta)
{
    if (auto* p = proc.apvts.getParameter ("droneType"))
    {
        const int cur = (int) proc.apvts.getRawParameterValue ("droneType")->load();
        const int next = (cur + delta + dread::kNumDroneTypes) % dread::kNumDroneTypes;
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
        p->endChangeGesture();
    }
}

void TormentEditor::presetMenuChanged()
{
    const int id = presetBox.getSelectedId();
    if (id <= 0) return;
    if (id == kShowFolderId || id == kDeleteId || id == kRefreshId)
    {
        presetBox.setSelectedId (lastPresetId, juce::dontSendNotification);   // keep showing the real preset
        if (id == kShowFolderId)
        {
            auto folder = TormentProcessor::getUserPresetFolder();
            folder.createDirectory();
            folder.startAsProcess();
        }
        else if (id == kRefreshId)
        {
            proc.refreshUserPresets(); rebuildPresetMenu();
        }
        else
        {
            const int prog = proc.getCurrentProgram();
            const auto name = proc.getProgramName (prog);
            showConfirm ("Delete Preset", "Delete the user preset \"" + name + "\"?\nThis can't be undone.", "Delete",
                         [this, prog] { proc.deleteUserPreset (prog); rebuildPresetMenu(); });
        }
        return;
    }
    lastPresetId = id;
    proc.setCurrentProgram (id - 1);
    presetBox.setItemEnabled (kDeleteId, proc.isUserPreset (id - 1));
}

void TormentEditor::closeDialog()
{
    // defer deletion: we're usually inside the dialog's own button callback
    juce::Component::SafePointer<TormentEditor> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->dialog.reset(); });
}

void TormentEditor::showSaveDialog()
{
    if (dialog != nullptr) return;
    const auto cur = proc.getProgramName (proc.getCurrentProgram());
    dialog = std::make_unique<juce::AlertWindow> ("SAVE PRESET", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&lnf);
    dialog->addTextEditor ("name", proc.isUserPreset (proc.getCurrentProgram()) ? cur : juce::String(), "Preset name");
    if (auto* te = dialog->getTextEditor ("name")) { te->setFont (tex::plainBold (15.0f)); te->setInputRestrictions (60); }
    dialog->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (getLocalBounds().getCentre());
    juce::Component::SafePointer<TormentEditor> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr) return;
        const auto name = safe->dialog->getTextEditorContents ("name").trim();
        safe->closeDialog();
        if (result != 1 || name.isEmpty()) return;

        auto doSave = [safe, name]
        {
            if (safe == nullptr) return;
            if (! safe->proc.saveUserPreset (name))
                safe->showConfirm ("SAVE FAILED", "Couldn't write the preset file to:\n" + TormentProcessor::getUserPresetFolder().getFullPathName(), "OK", {});
            safe->rebuildPresetMenu();
        };
        if (safe->proc.userPresetExists (name))
            juce::MessageManager::callAsync ([safe, name, doSave] { if (safe != nullptr)
                safe->showConfirm ("PRESET EXISTS", "A preset named \"" + name + "\" already exists.\nReplace it?", "Replace", doSave); });
        else
            juce::MessageManager::callAsync (doSave);
    }), false);
    if (auto* te = dialog->getTextEditor ("name")) { te->grabKeyboardFocus(); te->selectAll(); }
}

void TormentEditor::showConfirm (const juce::String& title, const juce::String& message, const juce::String& okText, std::function<void()> onOk)
{
    if (dialog != nullptr) return;
    dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&lnf);
    dialog->addButton (okText.toUpperCase(), 1, juce::KeyPress (juce::KeyPress::returnKey));
    if (onOk) dialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (getLocalBounds().getCentre());
    juce::Component::SafePointer<TormentEditor> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe, onOk] (int result)
    {
        if (safe == nullptr) return;
        safe->closeDialog();
        if (result == 1 && onOk) juce::MessageManager::callAsync (onOk);   // runs after the dialog is gone
    }), false);
}

TormentEditor::Knob* TormentEditor::makeKnob (const juce::String& id, const juce::String& text, bool big)
{
    auto k = std::make_unique<Knob>();
    k->big = big;
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 15);
    k->slider.setColour (juce::Slider::textBoxTextColourId, pal::paintDim);
    k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k->slider.setColour (juce::Slider::textBoxHighlightColourId, pal::rust.withAlpha (0.5f));
    k->label.setText (text.toUpperCase(), juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (big ? tex::stencil (19.0f).withExtraKerningFactor (0.08f) : tex::plainBold (11.0f).withExtraKerningFactor (0.06f));
    k->label.setColour (juce::Label::textColourId, big ? pal::paint : pal::paintDim);
    addAndMakeVisible (k->slider); addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    knobs.push_back (std::move (k));
    return knobs.back().get();
}

void TormentEditor::layoutSection (Section& s, juce::Rectangle<int> area)
{
    s.bounds = area;
    auto inner = area.reduced (10).withTrimmedTop (18);
    if (s.knobs.empty()) return;
    const int w = inner.getWidth() / (int) s.knobs.size();
    for (auto* k : s.knobs)
    {
        auto cell = inner.removeFromLeft (w);
        k->label.setBounds (cell.removeFromTop (k->big ? 22 : 15));
        k->slider.setBounds (cell);
    }
}

void TormentEditor::resized()
{
    // header, laid out like Cutthroat / Dominatrix: [emblem + title] [Castle Danger plate] [preset block]
    const int W = getWidth();
    emblemArea = { 18, 12, 86, 86 };
    logoArea   = { 116, 10, 330, 66 };
    presetArea = { W - 18 - 262, 14, 262, 86 };
    presetBox.setBounds (presetArea.getX(), 36, presetArea.getWidth(), 26);
    hellButton.setBounds (presetArea.getX(), 70, 150, 26);
    saveButton.setBounds (presetArea.getX() + 156, 70, presetArea.getWidth() - 156, 26);
    {
        const int left = logoArea.getRight() + 16, right = presetArea.getX() - 18;
        const int bw = juce::jmin (300, right - left);
        badgeArea = { (left + right - bw) / 2, 14, bw, 86 };
        crestArea = { badgeArea.getX() + 8, 19, 76, 76 };
        updateBadge.setBounds (crestArea.getRight() + 6, badgeArea.getY() + 57, badgeArea.getRight() - crestArea.getRight() - 14, 18);   // over "WE MAKE MUSIC"
    }
    stripeArea = { 0, 110, W, 10 };
    auto r = getLocalBounds().reduced (14);
    r.removeFromTop (114);


    keyboard.setBounds (r.removeFromBottom (60));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 50.0f);
    r.removeFromBottom (10);

    const int gap = 9;
    const int gateH = 156;
    auto rowGate = r.removeFromBottom (gateH); r.removeFromBottom (gap);
    const int rowH = (r.getHeight() - gap * 3) / 4;
    auto rowSrcA = r.removeFromTop (rowH); r.removeFromTop (gap);
    auto rowSrcB = r.removeFromTop (rowH); r.removeFromTop (gap);
    auto rowShape = r.removeFromTop (rowH); r.removeFromTop (gap);
    auto rowFx = r;

    auto splitRow = [gap] (juce::Rectangle<int> row, std::vector<float> weights)
    {
        std::vector<juce::Rectangle<int>> out; float total = 0; for (auto w : weights) total += w;
        const int avail = row.getWidth() - gap * (int) (weights.size() - 1);
        for (size_t i = 0; i < weights.size(); ++i)
        {
            out.push_back (i + 1 == weights.size() ? row : row.removeFromLeft ((int) ((float) avail * weights[i] / total)));
            row.removeFromLeft (gap);
        }
        return out;
    };
    // section indices: 0 drone, 1 metal, 2 air, 3 macros, 4 filter, 5 fx, 6 gate, 7 sting,
    //                  8 piano, 9 whispers, 10 hell's bells, 11 distortion, 12 chains, 13 twisted strings, 14 organ, 15 ghost piano, 16 heartbeat

    // SOUND SOURCES
    // row A: drone, broken piano, twisted symphony, demented pipe organ
    auto a = splitRow (rowSrcA, { 4, 2.2f, 2.2f, 2.5f, 3.3f });
    layoutSection (sections[0], a[0]); layoutSection (sections[8], a[1]); layoutSection (sections[15], a[2]);
    layoutSection (sections[13], a[3]); layoutSection (sections[14], a[4]);
    // row B: metal, air, demon whispers, hell's bells, rusty chains, heartbeat
    auto b = splitRow (rowSrcB, { 2.9f, 2, 2.6f, 2, 2.9f, 2.9f });
    layoutSection (sections[1], b[0]); layoutSection (sections[2], b[1]); layoutSection (sections[9], b[2]);
    layoutSection (sections[10], b[3]); layoutSection (sections[12], b[4]); layoutSection (sections[16], b[5]);

    // SHAPING: filter/amp, distortion, macros
    auto c = splitRow (rowShape, { 7, 3.4f, 2.8f });
    layoutSection (sections[4], c[0]); layoutSection (sections[11], c[1]); layoutSection (sections[3], c[2]);

    // EFFECTS + sting/output
    auto d = splitRow (rowFx, { 7, 2.6f });
    layoutSection (sections[5], d[0]);
    auto st = d[1];
    sections[7].bounds = st;
    auto sInner = st.reduced (10).withTrimmedTop (18);
    stingZone.setBounds (sInner.removeFromBottom (20));
    const int kw = sInner.getWidth() / 2;
    for (auto* k : sections[7].knobs)
    {
        auto cell = sInner.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (15));
        k->slider.setBounds (cell);
    }

    // STEP SEQUENCER: full width. ON + RATE in the header, DEPTH / STEPS / SWING on the left, the lane editor right
    sections[6].bounds = rowGate;
    seqOnButton.setBounds (rowGate.getRight() - 70, rowGate.getY() + 5, 60, 22);
    gateRateBox.setBounds (seqOnButton.getX() - 88, rowGate.getY() + 6, 80, 20);
    {
        auto gInner = rowGate.reduced (10).withTrimmedTop (22);
        auto knobCol = gInner.removeFromLeft (222).withTrimmedTop (14).withTrimmedBottom (10);
        gInner.removeFromLeft (12);
        const int kw = knobCol.getWidth() / 3;
        for (auto* k : sections[6].knobs)
        {
            auto cell = knobCol.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromTop (15));
            k->slider.setBounds (cell);
        }
        laneEditor.setBounds (gInner);
    }

    // header-row menus
    auto fx = sections[5].bounds;
    delayTimeBox.setBounds (fx.getRight() - 86, fx.getY() + 6, 74, 20);
    auto ds = sections[11].bounds;
    distTypeBox.setBounds (ds.getRight() - 120, ds.getY() + 6, 108, 20);
    stingTypeBox.setBounds (st.getRight() - 122, st.getY() + 6, 110, 20);
    auto dn = sections[0].bounds;
    droneNext.setBounds (dn.getRight() - 32, dn.getY() + 6, 20, 20);
    dronePrev.setBounds (dn.getRight() - 54, dn.getY() + 6, 20, 20);
    droneTypeBox.setBounds (dn.getRight() - 58 - 156, dn.getY() + 6, 156, 20);

    buildBackdrop();
}

//==============================================================================
// Bakes the whole rusty backdrop (iron, rust, drips, riveted plates, stencils, badge) into one image.
void TormentEditor::buildBackdrop()
{
    const float scale = 2.0f;
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || H <= 0) return;
    const int PW = (int) ((float) W * scale), PH = (int) ((float) H * scale);
    juce::Image base (juce::Image::RGB, W, H, false);   // noise texture at 1x (it's grungy anyway)

    std::vector<juce::Rectangle<float>> plates;
    for (auto& s : sections) plates.push_back (s.bounds.toFloat());
    const auto badge = badgeArea.toFloat();
    const auto kb = keyboard.getBounds().toFloat().expanded (6.0f);

    {
        juce::Image::BitmapData bd (base, juce::Image::BitmapData::writeOnly);
        for (int py = 0; py < H; ++py)
        {
            const float y = (float) py;
            for (int px = 0; px < W; ++px)
            {
                const float x = (float) px;
                tex::RGB col;
                int inside = -1; float edge = 1e9f; bool shadow = false;
                for (int i = 0; i < (int) plates.size(); ++i)
                {
                    const auto& p = plates[(size_t) i];
                    if (p.contains (x, y))
                    {
                        inside = i;
                        edge = std::min ({ x - p.getX(), p.getRight() - x, y - p.getY(), p.getBottom() - y });
                        break;
                    }
                    if (p.translated (3.0f, 4.0f).contains (x, y)) shadow = true;
                }
                const bool inBadge = badge.contains (x, y);
                if (inBadge) edge = std::min ({ x - badge.getX(), badge.getRight() - x, y - badge.getY(), badge.getBottom() - y });

                if (inside >= 0 || inBadge)
                {
                    // dark steel plate, rust creeping in from the edges
                    const float d = tex::fbm (x / 30.0f, y / 30.0f, 211, 3);
                    tex::RGB steel = tex::mix (tex::rgb (juce::Colour (0xff1e1a17)), tex::rgb (juce::Colour (0xff332c27)), d);
                    const float edgeRust = (1.0f - juce::jlimit (0.0f, 1.0f, edge / 14.0f)) * tex::smoothstep (0.35f, 0.6f, tex::vnoise (x / 6.0f, y / 6.0f, 17));
                    const float bloom = tex::smoothstep (0.6f, 0.75f, tex::fbm (x / 55.0f, y / 55.0f, 404, 3)) * 0.7f;
                    col = tex::mix (steel, tex::rustAt (x, y, 0.15f, 1337), juce::jlimit (0.0f, 1.0f, edgeRust + bloom));
                    col = tex::mul (col, 0.9f);
                }
                else
                {
                    col = tex::rustAt (x, y, 0.08f, 42);
                    if (shadow) col = tex::mul (col, 0.45f);
                    if (kb.contains (x, y)) col = tex::mul (col, 0.35f);
                }

                // grime drips running down
                const float streak = tex::fbm (x / 9.0f, y / 240.0f, 909, 3);
                const float drip = tex::smoothstep (0.58f, 0.78f, streak) * (0.25f + 0.5f * y / (float) H);
                col = tex::mul (col, 1.0f - drip * 0.6f);
                // rust run-off below rivet lines / plate bottoms
                const float runoff = tex::smoothstep (0.66f, 0.82f, tex::fbm (x / 5.0f, y / 120.0f, 31337, 2));
                col = tex::mix (col, tex::rgb (pal::rustDeep), runoff * 0.35f);
                // pitting
                if (tex::hash (px, py, 5) > 0.988f) col = tex::mul (col, 0.45f);
                // overall grime + vignette
                const float grime = 0.72f + 0.28f * tex::fbm (x / 260.0f, y / 260.0f, 77, 2);
                const float dx = (x / (float) W - 0.5f) * 2.0f, dy = (y / (float) H - 0.5f) * 2.0f;
                const float vig = 1.0f - 0.45f * std::min (1.0f, (dx * dx + dy * dy) * 0.6f);
                col = tex::mul (col, grime * vig);
                bd.setPixelColour (px, py, juce::Colour::fromFloatRGBA (juce::jlimit (0.0f, 1.0f, col.r), juce::jlimit (0.0f, 1.0f, col.g),
                                                                        juce::jlimit (0.0f, 1.0f, col.b), 1.0f));
            }
        }
    }

    backdrop = juce::Image (juce::Image::RGB, PW, PH, false);
    juce::Graphics g (backdrop);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (base, 0, 0, PW, PH, 0, 0, W, H);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Random rnd (1991);

    auto rivet = [&] (float cx, float cy, float rad)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (cx - rad + 1, cy - rad + 1.5f, rad * 2, rad * 2);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a7a68), cx - rad * 0.4f, cy - rad * 0.5f, juce::Colour (0xff2a201a), cx + rad, cy + rad, true));
        g.fillEllipse (cx - rad, cy - rad, rad * 2, rad * 2);
        g.setColour (pal::rust.withAlpha (0.55f)); g.drawEllipse (cx - rad, cy - rad, rad * 2, rad * 2, 1.2f);
        g.setColour (pal::rustDeep.withAlpha (0.35f)); g.fillRect (cx - 0.8f, cy + rad, 1.6f, 3.0f + rnd.nextFloat() * 9.0f); // rust tear
    };

    auto plateFrame = [&] (juce::Rectangle<float> p, bool hot)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawLine (p.getX() + 2, p.getY() + 1, p.getRight() - 2, p.getY() + 1, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRect (p, 1.0f);
        if (hot) { g.setColour (pal::signal.withAlpha (0.5f)); g.drawRect (p.reduced (2.0f), 1.5f); }
        rivet (p.getX() + 6, p.getY() + 6, 3.0f); rivet (p.getRight() - 6, p.getY() + 6, 3.0f);
        rivet (p.getX() + 6, p.getBottom() - 6, 3.0f); rivet (p.getRight() - 6, p.getBottom() - 6, 3.0f);
    };

    // scratches over everything
    for (int i = 0; i < 260; ++i)
    {
        const float x = rnd.nextFloat() * (float) W, y = rnd.nextFloat() * (float) H;
        const float len = 6.0f + rnd.nextFloat() * 70.0f, ang = rnd.nextFloat() * juce::MathConstants<float>::pi;
        g.setColour ((rnd.nextBool() ? juce::Colour (0xffd0c0a8) : juce::Colours::black).withAlpha (0.04f + rnd.nextFloat() * 0.1f));
        g.drawLine (x, y, x + std::cos (ang) * len, y + std::sin (ang) * len, 0.5f + rnd.nextFloat() * 0.6f);
    }

    int seed = 10;
    for (auto& s : sections)
    {
        const auto p = s.bounds.toFloat();
        const bool hot = s.title == "MACROS";
        plateFrame (p, hot);
        auto title = tex::distressedText (s.title, s.bounds.getWidth() - 40, 18, tex::stencil (15.0f), hot ? pal::signalHot : pal::paint,
                                          juce::Justification::centredLeft, scale, 0.2f, seed++, 0.1f);
        g.drawImage (title, juce::Rectangle<float> (p.getX() + 14, p.getY() + 3, (float) s.bounds.getWidth() - 40, 18.0f));
    }

    // keyboard bay frame
    g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRect (kb, 2.0f);
    rivet (kb.getX() - 4, kb.getCentreY(), 3.5f); rivet (kb.getRight() + 4, kb.getCentreY(), 3.5f);

    // riveted strip under the header (same family look as Dominatrix)
    {
        const auto st = stripeArea.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2320), 0, st.getY(), juce::Colour (0xff0e0b09), 0, st.getBottom(), false));
        g.fillRect (st);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawLine (0, st.getY(), (float) W, st.getY(), 1.5f); g.drawLine (0, st.getBottom(), (float) W, st.getBottom(), 1.5f);
        for (float x = 14.0f; x < (float) W - 8.0f; x += 30.0f) rivet (x, st.getCentreY(), 3.0f);
    }

    // emblem: TORMENT's claw-marked medallion
    drawDreadEmblem (g, emblemArea.toFloat());

    // CASTLE DANGER MUSIC COMPANY plate with the castle crest (same as Cutthroat / Dominatrix)
    plateFrame (badge, false);
    g.setColour (pal::paint.withAlpha (0.22f)); g.drawRect (badge.reduced (5.0f), 1.0f);
    drawCastleCrest (g, crestArea.toFloat());
    {
        const float tx = (float) crestArea.getRight() + 8.0f, tw = badge.getRight() - tx - 10.0f;
        // the name always fits the plate: shrink the stencil if CASTLE DANGER would run past its edge
        auto fitTo = [] (juce::Font f, float kern, const juce::String& t, float w)
        {
            juce::GlyphArrangement ga; ga.addLineOfText (f.withExtraKerningFactor (kern), t, 0, 0);
            const float tw0 = ga.getBoundingBox (0, -1, true).getWidth();
            return tw0 > w ? f.withHeight (f.getHeight() * w / tw0) : f;
        };
        auto l1 = tex::distressedText ("CASTLE DANGER", (int) tw, 28, fitTo (tex::stencil (25.0f), 0.08f, "CASTLE DANGER", tw - 4.0f), juce::Colour (0xffeadfc4), juce::Justification::centredLeft, scale, 0.24f, 4242, 0.08f);
        auto l2 = tex::distressedText ("MUSIC COMPANY", (int) tw, 20, tex::stencil (17.0f), pal::rustLight, juce::Justification::centredLeft, scale, 0.24f, 4343, 0.2f);
        auto l3 = tex::distressedText ("WE MAKE MUSIC", (int) tw, 14, tex::plainBold (9.0f), pal::paintDim, juce::Justification::centredLeft, scale, 0.15f, 4444, 0.3f);
        g.setColour (juce::Colours::black);
        g.setOpacity (0.7f); g.drawImage (l1, juce::Rectangle<float> (tx + 1.5f, badge.getY() + 13.0f, tw, 28.0f));
        g.setOpacity (1.0f); g.drawImage (l1, juce::Rectangle<float> (tx, badge.getY() + 11.0f, tw, 28.0f));
        g.setOpacity (0.7f); g.drawImage (l2, juce::Rectangle<float> (tx + 1.5f, badge.getY() + 40.0f, tw, 20.0f));
        g.setOpacity (1.0f); g.drawImage (l2, juce::Rectangle<float> (tx, badge.getY() + 38.0f, tw, 20.0f));
        g.drawImage (l3, juce::Rectangle<float> (tx + 1.0f, badge.getY() + 60.0f, tw, 14.0f));
    }

    // stamped subtitle under the title
    auto sub = tex::distressedText ("HORROR TEXTURE DESIGNER  //  V" + juce::String (JucePlugin_VersionString),
                                    330, 14, tex::plainBold (10.5f), pal::paintDim, juce::Justification::centredLeft, scale, 0.15f, 99, 0.14f);
    g.drawImage (sub, juce::Rectangle<float> ((float) logoArea.getX() + 2, 80.0f, 330.0f, 14.0f));

    // PRESET label above the menu
    auto pl = tex::distressedText ("PRESET", 120, 16, tex::stencil (14.0f), pal::paint, juce::Justification::centredLeft, scale, 0.2f, 7, 0.15f);
    g.drawImage (pl, juce::Rectangle<float> ((float) presetArea.getX() + 2, (float) presetArea.getY() + 2, 120.0f, 16.0f));

    // title: big distressed TORMENT in blood red (drawn live so it can flicker)
    {
        const int lw = logoArea.getWidth(), lh = logoArea.getHeight();
        logoImage = juce::Image (juce::Image::ARGB, (int) ((float) lw * scale), (int) ((float) lh * scale), true);
        juce::Graphics lg (logoImage);
        lg.addTransform (juce::AffineTransform::scale (scale));
        auto f = tex::stencil (66.0f).withExtraKerningFactor (0.08f);
        {
            juce::GlyphArrangement all; all.addLineOfText (f, "TORMENT", 0, 0);
            const float wAll = all.getBoundingBox (0, -1, true).getWidth();
            if (wAll > (float) lw - 4.0f) f = f.withHeight (66.0f * ((float) lw - 4.0f) / wAll);
        }
        lg.setFont (f);
        lg.setColour (pal::signal);
        lg.drawText ("TORMENT", 0, 0, lw, lh, juce::Justification::centredLeft, false);
        tex::distress (logoImage, scale, 0.3f, 666);
    }
}

void TormentEditor::paint (juce::Graphics& g)
{
    if (backdrop.isValid()) g.drawImage (backdrop, getLocalBounds().toFloat());
    else g.fillAll (pal::ironDark);

    const float dreadAmt = proc.apvts.getRawParameterValue ("dread")->load();
    const float alpha = juce::jlimit (0.3f, 1.0f, 1.0f - flicker * dreadAmt * 0.7f);
    if (logoImage.isValid())
    {
        const auto la = logoArea.toFloat();
        g.setColour (juce::Colours::black);
        g.setOpacity (0.65f); g.drawImage (logoImage, la.translated (2.5f, 3.5f));
        g.setOpacity (alpha); g.drawImage (logoImage, la);
        g.setOpacity (1.0f);
    }

    // RAISE HELL: the character name burns across the badge, then fades back to the logo
    if (hellFade > 0.0f && hellText.isNotEmpty())
    {
        const float a = std::min (1.0f, hellFade * 1.8f);
        auto b = badgeArea.toFloat().reduced (6.0f, 6.0f);
        g.setColour (juce::Colour (0xff120a07).withAlpha (0.92f * a)); g.fillRect (b);
        g.setColour (pal::signal.withAlpha (0.6f * a)); g.drawRect (b, 1.0f);
        g.setColour (pal::signalHot.withAlpha (a));
        g.setFont (tex::stencil (19.0f).withExtraKerningFactor (0.06f));
        g.drawFittedText (hellText, b.reduced (8.0f, 2.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

void TormentEditor::timerCallback()
{
    if (hellFade > 0.0f)
    {
        hellFade = std::max (0.0f, hellFade - 0.012f);   // ~4 s at 20 Hz
        repaint (badgeArea.expanded (4));
    }
    const float d = proc.apvts.getRawParameterValue ("dread")->load();
    auto& rnd = juce::Random::getSystemRandom();
    const float before = flicker;
    flicker = (rnd.nextFloat() < 0.05f + d * 0.25f) ? rnd.nextFloat() : flicker * 0.5f;
    if (dialog == nullptr && ! presetBox.isPopupActive() && presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
    {
        if (presetBox.indexOfItemId (proc.getCurrentProgram() + 1) < 0) rebuildPresetMenu();
        lastPresetId = proc.getCurrentProgram() + 1;
        presetBox.setSelectedId (lastPresetId, juce::dontSendNotification);
        presetBox.setItemEnabled (kDeleteId, proc.isUserPreset (proc.getCurrentProgram()));
    }
    if (std::abs (flicker - before) > 0.01f) repaint (logoArea.expanded (6));
    laneEditor.update (proc.getCurrentStep(), (int) proc.apvts.getRawParameterValue ("seqSteps")->load(), seqOnButton.getToggleState());
}

//==============================================================================
// STEP SEQUENCER lane editor
namespace
{
const char* const kLaneNames[StepLaneEditor::NumLanes] = { "GATE", "PAN", "FILTER", "PITCH", "DRONE", "CHANCE", "RATCHET", "REVERSE" };
const char* const kLaneTips[StepLaneEditor::NumLanes] = {
    "GATE: lit steps play, dark steps drop the volume by DEPTH (the original Torment gate)",
    "PAN: drag up for the right speaker, down for the left. Bounce the drone from side to side",
    "FILTER: a resonant low-pass per step. Drag down to close it for a talking, wah-like sweep; top = open",
    "PITCH: re-pitch the drone, sub and metal up to 12 semitones up or down on each step, for a melody out of one note",
    "DRONE: hand a step to another drone type. Empty steps play the drone type set on the DRONE plate",
    "CHANCE: how likely each step is to fire. A step that doesn't fire plays as an empty step in every lane",
    "RATCHET: retrigger the step 2, 3 or 4 times (s-s-s-stutter)",
    "REVERSE: lit steps play the moment just before them backwards" };
const char* const kLaneHints[StepLaneEditor::NumLanes] = {
    "LIT STEPS PLAY  //  DARK STEPS DROP BY DEPTH", "UP = RIGHT  //  DOWN = LEFT", "DRAG DOWN TO CLOSE THE FILTER", "DRAG UP OR DOWN, +/-12 SEMITONES",
    "CLICK A STEP TO PICK ITS DRONE  //  DRAG TO COPY IT", "HOW OFTEN EACH STEP FIRES", "DRAG UP FOR MORE REPEATS", "LIT STEPS PLAY BACKWARDS" };
const char* const kLaneIdPrefix[StepLaneEditor::NumLanes] = { "gate", "seqPan", "seqCut", "seqPitch", "seqDrone", "seqChance", "seqRatchet", "seqRev" };
// short stencil tags for the DRONE lane's pads (index = drone type)
const char* const kDroneTags[dread::kNumDroneTypes] = { "SAWS", "GRAVE", "PULSE", "HULL", "RUST", "MACHINE", "RITUAL", "CHOIR", "THROAT",
                                                         "WRAITH", "VOID", "FLUTE", "ABYSS", "DESCENT", "GLASS", "SWARM", "RADIO" };
const juce::Colour kPlayhead { 0xffe8b84a };
}

StepLaneEditor::StepLaneEditor (juce::AudioProcessorValueTreeState& s) : state (s)
{
    for (int l = 0; l < NumLanes; ++l)
        for (int i = 0; i < 16; ++i)
            params[(size_t) l][(size_t) i] = state.getParameter (kLaneIdPrefix[l] + juce::String (i));
    setRepaintsOnMouseActivity (false);
}

float StepLaneEditor::plain (int ln, int step) const
{
    auto* p = param (ln, step);
    return p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f;
}

void StepLaneEditor::setPlain (int ln, int step, float v)
{
    auto* p = param (ln, step);
    if (p == nullptr) return;
    const float norm = p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (v));
    if (std::abs (p->getValue() - norm) < 1.0e-6f) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (norm);
    p->endChangeGesture();
    repaint();
}

bool StepLaneEditor::laneUsed (int ln) const
{
    for (int i = 0; i < 16; ++i)
        if (auto* p = param (ln, i))
        {
            if (ln == Gate) { if (p->getValue() < 0.5f) return true; continue; }   // a dark step
            if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) return true;
        }
    return false;
}

void StepLaneEditor::resized()
{
    auto r = getLocalBounds();
    tabArea = r.removeFromTop (22);
    r.removeFromTop (5);
    footer = r.removeFromBottom (14);
    r.removeFromBottom (3);
    labelCol = r.removeFromLeft (70);
    grid = r;
    auto t = tabArea;
    clearArea = t.removeFromRight (56);
    t.removeFromRight (6);
    const int tw = t.getWidth() / NumLanes;
    for (int l = 0; l < NumLanes; ++l)
        tabs[(size_t) l] = t.removeFromLeft (l == NumLanes - 1 ? t.getWidth() : tw).reduced (1, 0);
}

juce::Rectangle<float> StepLaneEditor::cellBounds (int step) const
{
    // 16 cells in four groups of four, with a wider gap between groups
    const float groupGap = 6.0f, gw = ((float) grid.getWidth() - 3.0f * groupGap) / 16.0f;
    const float x = (float) grid.getX() + (float) step * gw + (float) (step / 4) * groupGap;
    return { x + 1.0f, (float) grid.getY(), gw - 2.0f, (float) grid.getHeight() };
}

int StepLaneEditor::stepAtX (float x) const
{
    for (int i = 0; i < 16; ++i)
    {
        const auto c = cellBounds (i).expanded (3.5f, 0);
        if (x >= c.getX() && x < c.getRight()) return i;
    }
    if (x < (float) grid.getX()) return 0;
    if (x >= (float) grid.getRight()) return 15;
    return -1;
}

float StepLaneEditor::valueForY (float y) const
{
    return juce::jlimit (0.0f, 1.0f, 1.0f - (y - (float) grid.getY()) / (float) std::max (1, grid.getHeight()));
}

juce::String StepLaneEditor::valueText (int ln, int step) const
{
    const float v = plain (ln, step);
    switch (ln)
    {
        case Gate:    return v > 0.5f ? "PLAYS" : "DROPS";
        case Reverse: return v > 0.5f ? "BACKWARDS" : "FORWARDS";
        case Drone:
        {
            const int d = juce::roundToInt (v);
            if (d == 0)
            {
                const int asSet = juce::roundToInt (state.getRawParameterValue ("droneType")->load());
                return "AS SET (" + juce::String (dread::droneTypeName (asSet)).toUpperCase() + ")";
            }
            return juce::String (dread::droneTypeName (d - 1)).toUpperCase();
        }
        case Ratchet: return juce::String (juce::roundToInt (v)) + "X";
        default:      if (auto* p = param (ln, step)) return p->getText (p->getValue(), 16).toUpperCase(); return {};
    }
}

void StepLaneEditor::resetStep (int step)
{
    if (auto* p = param (lane, step)) setPlain (lane, step, p->convertFrom0to1 (p->getDefaultValue()));
    if (lane == Gate) setPlain (Gate, step, 1.0f); // reset = plays (the factory pattern is only a starting point)
}

void StepLaneEditor::showDroneMenu (int step)
{
    juce::PopupMenu m;
    const int current = juce::roundToInt (plain (Drone, step));
    m.addSectionHeader ("STEP " + juce::String (step + 1) + " DRONE");
    m.addItem (1, "As set (the DRONE plate's type)", true, current == 0);
    struct G { const char* heading; int first, last; };
    static constexpr G groups[] = { { "THE ORIGINAL", 0, 0 }, { "DEEP & HEAVY", 1, 3 }, { "METAL & MACHINE", 4, 6 },
                                    { "VOICES & SPIRITS", 7, 11 }, { "DISSONANCE", 12, 14 }, { "SWARMS & STATIC", 15, 16 } };
    for (const auto& gr : groups)
    {
        m.addSectionHeader (gr.heading);
        for (int t = gr.first; t <= gr.last; ++t) m.addItem (t + 2, dread::droneTypeName (t), true, current == t + 1);
    }
    juce::Component::SafePointer<StepLaneEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                         .withTargetScreenArea (localAreaToGlobal (cellBounds (step).toNearestInt())),
                     [safe, step] (int result)
                     {
                         if (safe != nullptr && result > 0) safe->setPlain (Drone, step, (float) (result - 1));
                     });
}

void StepLaneEditor::paintAt (juce::Point<float> pos, bool first)
{
    const int step = stepAtX (pos.x);
    if (step < 0) return;
    const float t = valueForY (pos.y);
    switch (lane)
    {
        case Gate: case Reverse:
            if (first) dragValue = plain (lane, step) > 0.5f ? 0.0f : 1.0f;
            setPlain (lane, step, dragValue);
            break;
        case Drone:
            // a click opens the menu (on mouse up); dragging off the step copies its drone across
            if (first) { downStep = step; movedOff = false; dragValue = plain (Drone, step); }
            else if (step != downStep || movedOff) { movedOff = true; setPlain (Drone, step, dragValue); }
            break;
        case Pan:     { float v = t * 2.0f - 1.0f; if (std::abs (v) < 0.07f) v = 0.0f; setPlain (Pan, step, v); break; }
        case Filter:  setPlain (Filter, step, t > 0.97f ? 1.0f : t); break;
        case Pitch:   setPlain (Pitch, step, (float) juce::roundToInt (t * 24.0f - 12.0f)); break;
        case Chance:  setPlain (Chance, step, (float) juce::roundToInt (t * 20.0f) / 20.0f); break;
        case Ratchet: setPlain (Ratchet, step, (float) juce::jlimit (1, 4, 1 + (int) (t * 4.0f))); break;
        default: break;
    }
    hover = step;
}

void StepLaneEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    lastMouse = pos;
    for (int l = 0; l < NumLanes; ++l)
        if (tabs[(size_t) l].toFloat().contains (pos)) { setLane (l); return; }
    if (clearArea.toFloat().contains (pos))
    {
        for (int i = 0; i < 16; ++i) resetStep (i);
        return;
    }
    if (! grid.toFloat().expanded (4.0f, 0).contains (pos)) return;
    if (e.mods.isPopupMenu()) { const int st = stepAtX (pos.x); if (st >= 0) resetStep (st); return; }
    dragging = true;
    paintAt (pos, true);
}

void StepLaneEditor::mouseDrag (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    if (dragging) paintAt (e.position, false);
}

void StepLaneEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragging && lane == Drone && ! movedOff && downStep >= 0) showDroneMenu (downStep);
    dragging = false; downStep = -1;
}

void StepLaneEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! grid.toFloat().contains (e.position) || lane == Gate || lane == Reverse || lane == Drone) return; // toggles / menu: a double-click is two clicks
    const int st = stepAtX (e.position.x);
    if (st >= 0) resetStep (st);
}

void StepLaneEditor::mouseMove (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    const int h = grid.toFloat().expanded (4.0f, 0).contains (e.position) ? stepAtX (e.position.x) : -1;
    if (h != hover) { hover = h; repaint (footer); }
}

void StepLaneEditor::mouseExit (const juce::MouseEvent&) { if (hover != -1) { hover = -1; repaint (footer); } }

juce::String StepLaneEditor::getTooltip()
{
    for (int l = 0; l < NumLanes; ++l)
        if (tabs[(size_t) l].toFloat().contains (lastMouse)) return kLaneTips[l];
    if (clearArea.toFloat().contains (lastMouse)) return "Reset every step of this lane";
    if (grid.toFloat().contains (lastMouse)) return juce::String (kLaneTips[lane]) + ". Right-click a step to reset it";
    return {};
}

void StepLaneEditor::update (int currentStep, int numSteps, bool isRunning)
{
    juce::int64 h = (juce::int64) lane * 1000003 + (isRunning ? currentStep : -1) * 131 + numSteps * 7 + (isRunning ? 1 : 0);
    h = h * 31 + juce::roundToInt (state.getRawParameterValue ("droneType")->load());
    for (int l = 0; l < NumLanes; ++l)
        for (int i = 0; i < 16; ++i)
            if (auto* p = param (l, i))
                h = h * 31 + (juce::int64) juce::roundToInt (p->getValue() * 10000.0f);
    if (h == lastHash) return;
    lastHash = h; cur = currentStep; len = numSteps; running = isRunning;
    repaint();
}

void StepLaneEditor::paint (juce::Graphics& g)
{
    // ---- lane tabs: stamped tags; a lane that's been programmed shows a lit rivet
    for (int l = 0; l < NumLanes; ++l)
    {
        const auto r = tabs[(size_t) l].toFloat();
        const bool sel = l == lane;
        g.setGradientFill (juce::ColourGradient (sel ? juce::Colour (0xff5a2010) : juce::Colour (0xff2a221d), 0, r.getY(),
                                                 sel ? juce::Colour (0xff2a0c06) : juce::Colour (0xff120d0b), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (sel ? pal::signalHot : juce::Colour (0xff5a3420)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, sel ? 1.4f : 1.0f);
        if (laneUsed (l))
        {
            const auto led = juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ r.getRight() - 6.0f, r.getY() + 6.0f });
            g.setColour (pal::signalHot.withAlpha (0.35f)); g.fillEllipse (led.expanded (2.0f));
            g.setColour (pal::signalHot); g.fillEllipse (led);
        }
        g.setColour (sel ? pal::paint : pal::paintDim);
        g.setFont (tex::stencil (13.0f).withExtraKerningFactor (0.06f));
        g.drawFittedText (kLaneNames[l], r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
    }
    {
        const auto r = clearArea.toFloat();
        g.setColour (juce::Colour (0xff1a1310)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff5a3420)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (pal::paintDim); g.setFont (tex::stencil (12.5f).withExtraKerningFactor (0.08f));
        g.drawText ("CLEAR", r, juce::Justification::centred);
    }

    // ---- the recessed grid
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (grid.toFloat().expanded (3.0f).withLeft ((float) labelCol.getX()), 4.0f);

    // axis labels down the left
    g.setFont (tex::stencil (12.0f).withExtraKerningFactor (0.08f));
    auto label3 = [&] (const char* top, const char* mid, const char* bot)
    {
        const auto c = labelCol.toFloat().reduced (6.0f, 0);
        g.setColour (pal::paintDim);
        if (top != nullptr) g.drawText (top, c.withHeight (14.0f), juce::Justification::centredLeft);
        if (mid != nullptr) g.drawText (mid, c.withSizeKeepingCentre (c.getWidth(), 14.0f), juce::Justification::centredLeft);
        if (bot != nullptr) g.drawText (bot, c.withTrimmedTop (c.getHeight() - 14.0f), juce::Justification::centredLeft);
    };
    switch (lane)
    {
        case Pan:     label3 ("RIGHT", "CENTRE", "LEFT"); break;
        case Filter:  label3 ("OPEN", nullptr, "DARK"); break;
        case Pitch:   label3 ("+12 ST", "0", "-12 ST"); break;
        case Chance:  label3 ("ALWAYS", "50%", "NEVER"); break;
        case Ratchet:
            for (int k = 0; k < 4; ++k)
            {
                g.setColour (pal::paintDim);
                g.drawText (juce::String (4 - k) + "X", labelCol.toFloat().reduced (6.0f, 0).withY ((float) grid.getY() + (float) k * (float) grid.getHeight() / 4.0f)
                                                         .withHeight ((float) grid.getHeight() / 4.0f), juce::Justification::centredLeft);
            }
            break;
        case Drone:   label3 (nullptr, "TYPE", nullptr); break;
        case Gate:    label3 (nullptr, "PLAYS", nullptr); break;
        case Reverse: label3 (nullptr, "BACK", nullptr); break;
        default: break;
    }

    const auto hot = juce::Colour (0xffb2361a), hotDeep = juce::Colour (0xff4a0e06);
    const int asSet = juce::roundToInt (state.getRawParameterValue ("droneType")->load());
    for (int i = 0; i < 16; ++i)
    {
        auto c = cellBounds (i);
        const bool inRange = i < len;
        const float alpha = inRange ? 1.0f : 0.3f;
        const float v = plain (lane, i);
        // the empty pad
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff302520).withAlpha (alpha), c.getCentreX(), c.getY(),
                                                 juce::Colour (0xff120d0b).withAlpha (alpha), c.getCentreX(), c.getBottom(), false));
        g.fillRoundedRectangle (c, 2.5f);
        g.setColour (juce::Colour (0xff5a3420).withAlpha (alpha)); g.drawRoundedRectangle (c, 2.5f, 1.0f);

        auto lit = [&] (juce::Rectangle<float> r, float a = 1.0f)
        {
            if (r.getHeight() < 0.5f) return;
            g.setGradientFill (juce::ColourGradient (hot.withAlpha (alpha * a), c.getCentreX(), r.getY(), hotDeep.withAlpha (alpha * a), c.getCentreX(), r.getBottom() + 4.0f, false));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (pal::signalHot.withAlpha (alpha * a)); g.drawRoundedRectangle (r, 2.0f, 1.2f);
        };
        auto idle = [&] (juce::Rectangle<float> r) // a lane value left at its neutral setting
        {
            g.setColour (pal::rust.withAlpha (0.28f * alpha)); g.fillRoundedRectangle (r, 2.0f);
        };
        auto tag = [&] (const juce::String& txt, float y, juce::Colour col = pal::paint)
        {
            g.setColour (col.withAlpha (alpha));
            g.setFont (tex::stencil (11.0f));
            g.drawFittedText (txt, c.toNearestInt().reduced (2, 0).withY ((int) y).withHeight (14), juce::Justification::centred, 1, 0.55f);
        };
        const auto in = c.reduced (2.0f);
        const float midY = in.getCentreY();
        switch (lane)
        {
            case Gate: if (v > 0.5f) lit (in); break;
            case Reverse:
                if (v > 0.5f)
                {
                    lit (in);
                    juce::Path tri; const float s = std::min (in.getWidth() * 0.32f, 9.0f);
                    tri.addTriangle (in.getCentreX() - s, midY, in.getCentreX() + s * 0.7f, midY - s, in.getCentreX() + s * 0.7f, midY + s);
                    g.setColour (pal::paint.withAlpha (alpha)); g.fillPath (tri);
                }
                break;
            case Pan: case Pitch:
            {
                const float n = lane == Pan ? v : v / 12.0f;
                g.setColour (juce::Colour (0xff5a3420).withAlpha (alpha)); g.drawLine (in.getX(), midY, in.getRight(), midY, 1.0f);
                if (std::abs (n) > 1e-3f)
                {
                    const float h = std::abs (n) * in.getHeight() * 0.5f;
                    lit (n > 0 ? juce::Rectangle<float> (in.getX(), midY - h, in.getWidth(), h) : juce::Rectangle<float> (in.getX(), midY, in.getWidth(), h));
                    if (lane == Pitch) tag ((v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)), n > 0 ? midY + 2.0f : midY - 15.0f);
                    else tag (v > 0 ? "R" : "L", n > 0 ? midY + 2.0f : midY - 15.0f);
                }
                break;
            }
            case Filter: case Chance:
            {
                const float h = juce::jlimit (0.0f, 1.0f, v) * in.getHeight();
                const auto bar = in.withTop (in.getBottom() - h);
                if (v > 0.995f) idle (bar); else lit (bar);
                if (lane == Chance && v < 0.995f) tag (juce::String (juce::roundToInt (v * 100.0f)), in.getY() + 1.0f);
                break;
            }
            case Ratchet:
            {
                const int n = juce::jlimit (1, 4, juce::roundToInt (v));
                const float ch = in.getHeight() / 4.0f;
                for (int k = 0; k < n; ++k)
                {
                    const auto block = juce::Rectangle<float> (in.getX(), in.getBottom() - (float) (k + 1) * ch + 1.0f, in.getWidth(), ch - 2.0f);
                    if (n > 1) lit (block); else idle (block);
                }
                break;
            }
            case Drone:
            {
                const int d = juce::roundToInt (v);
                if (d > 0)
                {
                    lit (in);
                    tag (kDroneTags[juce::jlimit (0, dread::kNumDroneTypes - 1, d - 1)], midY - 7.0f);
                }
                else tag (kDroneTags[juce::jlimit (0, dread::kNumDroneTypes - 1, asSet)], midY - 7.0f, pal::paintDim.withAlpha (0.45f));
                break;
            }
            default: break;
        }
        // the playhead
        if (running && i == cur)
        {
            for (int k = 1; k <= 3; ++k)   // glow around the pad, not over it, so the step's value stays readable
            { g.setColour (kPlayhead.withAlpha (0.22f / (float) k)); g.drawRoundedRectangle (c.expanded ((float) k * 1.2f), 3.0f, 1.2f); }
            g.setColour (kPlayhead); g.drawRoundedRectangle (c.reduced (0.5f), 2.5f, 2.0f);
        }
    }

    // footer: how to use this lane, and the value under the mouse
    g.setFont (tex::plainBold (10.0f).withExtraKerningFactor (0.1f));
    g.setColour (pal::paintDim);
    g.drawText (kLaneHints[lane], footer.toFloat().withTrimmedLeft ((float) labelCol.getWidth()), juce::Justification::centredLeft);
    if (hover >= 0)
    {
        g.setColour (pal::paint);
        g.drawText ("STEP " + juce::String (hover + 1) + "  //  " + valueText (lane, hover), footer.toFloat(), juce::Justification::centredRight);
    }
}
