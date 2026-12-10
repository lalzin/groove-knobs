#include "Theme.h"
#include <ConnectAssets.h>

namespace gkc
{
//==============================================================================
namespace
{
    juce::Image loadAsset (const juce::String& fileName)
    {
        for (int i = 0; i < ConnectAssets::namedResourceListSize; ++i)
            if (fileName == ConnectAssets::originalFilenames[i])
            {
                int size = 0;
                if (const auto* data = ConnectAssets::getNamedResource (ConnectAssets::namedResourceList[i], size))
                    return juce::ImageCache::getFromMemory (data, size);
            }
        return {};
    }

    /** Icons are 24 x 24 outlines, stroked. */
    juce::Path fromSvgPath (const char* d)
    {
        return juce::Drawable::parseSVGPath (d);
    }
} // namespace

juce::Image ConnectImages::icon (const juce::String& slug) { return loadAsset (slug + "_icon.png"); }
juce::Image ConnectImages::mascot (const juce::String& slug) { return loadAsset (slug + "_mascot.png"); }
juce::Image ConnectImages::hero (const juce::String& slug) { return loadAsset (slug + "_hero.png"); }
juce::Image ConnectImages::banner() { return loadAsset ("banner.png"); }
juce::Image ConnectImages::suiteIcon() { return loadAsset ("suite_icon.png"); }

juce::Colour ConnectImages::accentFor (const juce::String& slug)
{
    static std::map<juce::String, juce::Colour> cache;
    if (auto it = cache.find (slug); it != cache.end())
        return it->second;
    auto colour = Theme::coral();
    const auto img = icon (slug);
    if (img.isValid())
    {
        // the icons have a coloured frame: average a strip of it (left edge, middle)
        float r = 0, g = 0, b = 0;
        int n = 0;
        const int w = img.getWidth(), h = img.getHeight();
        for (int y = h / 3; y < 2 * h / 3; y += 2)
            for (int x = 1; x < juce::jmax (2, w / 40); ++x)
            {
                const auto c = img.getPixelAt (x, y);
                if (c.getFloatAlpha() > 0.6f && c.getBrightness() > 0.25f)
                {
                    r += c.getFloatRed();
                    g += c.getFloatGreen();
                    b += c.getFloatBlue();
                    ++n;
                }
            }
        if (n > 0)
            colour = juce::Colour::fromFloatRGBA (r / (float) n, g / (float) n, b / (float) n, 1.0f);
        if (colour.getSaturation() < 0.15f)
            colour = Theme::coral().withRotatedHue ((float) (slug.hashCode() % 360) / 360.0f);
    }
    else
    {
        colour = Theme::coral().withRotatedHue ((float) (slug.hashCode() % 360) / 360.0f);
    }
    cache[slug] = colour;
    return colour;
}

//==============================================================================
namespace draw
{
    void shadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float strength, float offsetY)
    {
        // a few stacked translucent layers: cheap and soft
        for (int i = 4; i >= 1; --i)
        {
            const float grow = (float) i * 2.5f;
            g.setColour (juce::Colours::black.withAlpha (0.07f * strength));
            g.fillRoundedRectangle (r.expanded (grow).translated (0.0f, offsetY * (float) i / 4.0f), radius + grow);
        }
    }

    void imageCover (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> area, float radius, float alpha, float anchorY)
    {
        if (! img.isValid())
            return;
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (area, radius);
        g.reduceClipRegion (clip);
        const float scale = juce::jmax (area.getWidth() / (float) img.getWidth(), area.getHeight() / (float) img.getHeight());
        const float w = (float) img.getWidth() * scale, h = (float) img.getHeight() * scale;
        const float x = area.getCentreX() - w * 0.5f, y = area.getY() - (h - area.getHeight()) * anchorY;
        g.setOpacity (alpha);
        g.drawImage (img, juce::Rectangle<float> (x, y, w, h), juce::RectanglePlacement::stretchToFit);
    }

    void imageFit (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> area, float alpha)
    {
        if (! img.isValid())
            return;
        g.setOpacity (alpha);
        g.drawImage (img, area, juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    void pluginIcon (juce::Graphics& g, const juce::String& slug, const juce::String& name, juce::Rectangle<float> area)
    {
        const auto img = ConnectImages::icon (slug);
        if (img.isValid())
        {
            imageFit (g, img, area);
            return;
        }
        const auto c = ConnectImages::accentFor (slug);
        const float rad = area.getWidth() * 0.22f;
        g.setGradientFill (juce::ColourGradient (c.brighter (0.2f), area.getTopLeft(), c.darker (0.4f), area.getBottomRight(), false));
        g.fillRoundedRectangle (area, rad);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::brand (area.getHeight() * 0.55f));
        g.drawText (name.substring (0, 1).toUpperCase(), area, juce::Justification::centred);
    }

    float chip (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, juce::Colour fill, juce::Colour ink, bool outline)
    {
        const auto font = ConnectFonts::ui (12.0f, true);
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 18.0f;
        const auto r = area.withWidth (w);
        g.setColour (fill);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        if (outline)
        {
            g.setColour (ink.withAlpha (0.35f));
            g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        }
        g.setColour (ink);
        g.setFont (font);
        g.drawText (text, r, juce::Justification::centred, false);
        return w;
    }

    void progressBar (juce::Graphics& g, juce::Rectangle<float> r, float progress, double phase)
    {
        const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r, rad);
        const float frac = progress < 0.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, progress);
        auto fill = r.withWidth (juce::jmax (r.getHeight(), r.getWidth() * frac));
        g.setGradientFill (juce::ColourGradient (Theme::coral().brighter (0.15f), fill.getTopLeft(), Theme::coral().darker (0.15f),
                                                 fill.getBottomLeft(), false));
        g.fillRoundedRectangle (fill, rad);
        // moving stripes
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (fill, rad);
        g.reduceClipRegion (clip);
        g.setColour (juce::Colours::white.withAlpha (progress < 0.0f ? 0.22f : 0.14f));
        const float step = 14.0f, offset = (float) std::fmod (phase * 28.0, (double) step);
        for (float x = fill.getX() - fill.getHeight() - step + offset; x < fill.getRight(); x += step)
        {
            juce::Path p;
            p.startNewSubPath (x, fill.getBottom());
            p.lineTo (x + fill.getHeight(), fill.getY());
            p.lineTo (x + fill.getHeight() + step * 0.45f, fill.getY());
            p.lineTo (x + step * 0.45f, fill.getBottom());
            p.closeSubPath();
            g.fillPath (p);
        }
    }
} // namespace draw

namespace icons
{
    juce::Path grid() { return fromSvgPath ("M4 4h6v6H4z M14 4h6v6h-6z M4 14h6v6H4z M14 14h6v6h-6z"); }
    juce::Path download() { return fromSvgPath ("M12 4v11 M7 10.5l5 5 5-5 M5 20h14"); }
    juce::Path compass() { return fromSvgPath ("M12 3a9 9 0 1 0 0.01 0z M15.5 8.5l-2 5-5 2 2-5z"); }
    juce::Path gear()
    {
        juce::Path p;
        p.addEllipse (8.8f, 8.8f, 6.4f, 6.4f);
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 8.0f;
            p.startNewSubPath (12.0f + 5.2f * std::sin (a), 12.0f - 5.2f * std::cos (a));
            p.lineTo (12.0f + 8.6f * std::sin (a), 12.0f - 8.6f * std::cos (a));
        }
        return p;
    }
    juce::Path refresh() { return fromSvgPath ("M19 12a7 7 0 1 1-2.05-4.95 M19 4v4h-4"); }
    juce::Path back() { return fromSvgPath ("M15 5l-7 7 7 7"); }
    juce::Path dots()
    {
        juce::Path p;
        for (int i = 0; i < 3; ++i)
            p.addEllipse (4.5f + (float) i * 6.0f, 11.0f, 2.0f, 2.0f);
        return p;
    }
    juce::Path globe() { return fromSvgPath ("M12 3a9 9 0 1 0 0.01 0z M3 12h18 M12 3c3 3 3 15 0 18 M12 3c-3 3-3 15 0 18"); }
    juce::Path folder() { return fromSvgPath ("M3 6h6l2 2h10v11H3z"); }
    juce::Path trash() { return fromSvgPath ("M4 7h16 M9 7V4h6v3 M6 7l1 13h10l1-13"); }
    juce::Path check() { return fromSvgPath ("M5 12.5l4.5 4.5L19 7"); }
    juce::Path close() { return fromSvgPath ("M7 7l10 10 M17 7L7 17"); }
} // namespace icons

namespace
{
    void strokeIcon (juce::Graphics& g, const juce::Path& icon, juce::Rectangle<float> area, juce::Colour c, float thickness = 1.9f)
    {
        if (icon.isEmpty())
            return;
        const float s = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
        const auto t = juce::AffineTransform::scale (s).translated (area.getCentreX() - 12.0f * s, area.getCentreY() - 12.0f * s);
        g.setColour (c);
        g.strokePath (icon, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t.scaled (1.0f));
    }
} // namespace

//==============================================================================
ConnectLookAndFeel::ConnectLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Theme::window());
    setColour (juce::DocumentWindow::textColourId, Theme::text());
    setColour (juce::PopupMenu::backgroundColourId, Theme::raised());
    setColour (juce::PopupMenu::textColourId, Theme::text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::coral());
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, Theme::raised());
    setColour (juce::TooltipWindow::textColourId, Theme::text());
    setColour (juce::TooltipWindow::outlineColourId, Theme::line());
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1b1d22));
    setColour (juce::TextEditor::textColourId, Theme::text());
    setColour (juce::TextEditor::highlightColourId, Theme::coral().withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, Theme::text());
    setColour (juce::TextEditor::outlineColourId, Theme::line().withAlpha (0.16f));
    setColour (juce::TextEditor::focusedOutlineColourId, Theme::coral());
    setColour (juce::CaretComponent::caretColourId, Theme::coral());
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b1d22));
    setColour (juce::ComboBox::textColourId, Theme::text());
    setColour (juce::ComboBox::outlineColourId, Theme::line().withAlpha (0.16f));
    setColour (juce::ComboBox::arrowColourId, Theme::dim());
    setColour (juce::AlertWindow::backgroundColourId, Theme::raised());
    setColour (juce::AlertWindow::textColourId, Theme::text());
    setColour (juce::AlertWindow::outlineColourId, Theme::line());
    setColour (juce::TextButton::buttonColourId, Theme::coral());
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::ScrollBar::thumbColourId, Theme::text().withAlpha (0.25f));
}

void ConnectLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (Theme::raised());
    g.setColour (Theme::line().withAlpha (0.15f));
    g.drawRect (0, 0, width, height, 1);
}

void ConnectLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (c.withMultipliedBrightness (down ? 0.9f : over ? 1.1f : 1.0f));
    g.fillRoundedRectangle (r, 8.0f);
}

void ConnectLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (box.hasKeyboardFocus (true) ? Theme::coral() : Theme::text().withAlpha (0.14f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);
    juce::Path arrow;
    const float cx = (float) width - 18.0f, cy = (float) height * 0.5f;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.5f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (Theme::dim());
    g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ConnectLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& ed)
{
    g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f), 10.0f);
}

void ConnectLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& ed)
{
    const bool focused = ed.hasKeyboardFocus (true) && ! ed.isReadOnly();
    g.setColour (focused ? Theme::coral() : Theme::text().withAlpha (0.14f));
    g.drawRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0.75f), 10.0f, focused ? 1.6f : 1.0f);
}

void ConnectLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                                        int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<float> thumb = vertical ? juce::Rectangle<float> ((float) x, (float) thumbStart, (float) width, (float) thumbSize)
                                            : juce::Rectangle<float> ((float) thumbStart, (float) y, (float) thumbSize, (float) height);
    thumb = thumb.reduced (vertical ? 3.0f : 1.0f, vertical ? 1.0f : 3.0f);
    g.setColour (Theme::text().withAlpha (down ? 0.4f : over ? 0.3f : 0.16f));
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
ActionButton::ActionButton (const juce::String& text, Style s) : juce::Button (text), style (s)
{
    setButtonText (text);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
}

void ActionButton::setStyle (Style s)
{
    style = s;
    repaint();
}

void ActionButton::setIcon (juce::Path p)
{
    icon = std::move (p);
    repaint();
}

void ActionButton::buttonStateChanged()
{
    startTimerHz (60);
}

void ActionButton::timerCallback()
{
    const float target = isOver() && isEnabled() ? 1.0f : 0.0f;
    hover += (target - hover) * 0.3f;
    if (std::abs (target - hover) < 0.01f)
    {
        hover = target;
        stopTimer();
    }
    repaint();
}

void ActionButton::paintButton (juce::Graphics& g, bool, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = juce::jmin (10.0f, r.getHeight() * 0.5f);
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    juce::Colour fill, ink = Theme::text();
    switch (style)
    {
        case Style::primary: fill = Theme::coral(); ink = juce::Colours::white; break;
        case Style::secondary: fill = Theme::raised(); break;
        case Style::ghost: fill = juce::Colours::white.withAlpha (0.0f); break;
        case Style::danger: fill = juce::Colour (0xff3a2326); ink = juce::Colour (0xffff8a80); break;
    }
    if (down)
        r = r.translated (0.0f, 1.0f);
    if (style == Style::primary)
    {
        g.setColour (Theme::coral().withAlpha (0.25f * hover * alpha));
        g.fillRoundedRectangle (r.expanded (2.0f).translated (0.0f, 2.0f), rad + 2.0f);
        g.setGradientFill (juce::ColourGradient (fill.brighter (0.08f + 0.1f * hover).withMultipliedAlpha (alpha), r.getTopLeft(),
                                                 fill.darker (0.12f).withMultipliedAlpha (alpha), r.getBottomLeft(), false));
    }
    else if (style == Style::ghost)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f * hover * alpha));
    }
    else
    {
        g.setColour (fill.brighter (0.12f * hover).withMultipliedAlpha (alpha));
    }
    g.fillRoundedRectangle (r, rad);
    if (style == Style::secondary || style == Style::ghost)
    {
        g.setColour (Theme::text().withAlpha ((style == Style::ghost ? 0.12f : 0.06f) * alpha));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }

    const auto font = ConnectFonts::ui (fontHeight, true);
    const float textW = juce::GlyphArrangement::getStringWidth (font, getButtonText());
    const float iconW = icon.isEmpty() ? 0.0f : fontHeight + 6.0f;
    const float total = textW + iconW;
    float x = r.getCentreX() - total * 0.5f;
    if (! icon.isEmpty())
    {
        strokeIcon (g, icon, { x, r.getCentreY() - fontHeight * 0.6f, fontHeight * 1.2f, fontHeight * 1.2f }, ink.withMultipliedAlpha (alpha), 2.0f);
        x += iconW;
    }
    g.setColour (ink.withMultipliedAlpha (alpha));
    g.setFont (font);
    g.drawText (getButtonText(), juce::Rectangle<float> (x, r.getY(), textW + 2.0f, r.getHeight()), juce::Justification::centredLeft, false);
    if (hasKeyboardFocus (false))
    {
        g.setColour (Theme::coral().withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), rad + 1.0f, 1.2f);
    }
}

//==============================================================================
IconButton::IconButton (juce::Path p, const juce::String& tip) : juce::Button (tip), icon (std::move (p))
{
    setTooltip (tip);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.14f : over ? 0.09f : 0.04f));
    g.fillRoundedRectangle (r, juce::jmin (10.0f, r.getHeight() * 0.5f));
    g.setColour (Theme::text().withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.5f), juce::jmin (10.0f, r.getHeight() * 0.5f), 1.0f);
    strokeIcon (g, icon, r.withSizeKeepingCentre (18.0f, 18.0f), Theme::text().withAlpha (over ? 1.0f : 0.8f), 2.0f);
}
} // namespace gkc
