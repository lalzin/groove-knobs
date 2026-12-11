#pragma once

// Connect's look: a dark anthracite theme close to the plug-ins' palettes,
// cream text, coral accent; the system UI font (SF Pro / Segoe UI) for the
// interface and Lilita One (the suite's lettering) only for the brand and
// big titles. Fonts, colours and images are all centralised here.

#include <groove_core/groove_core.h>

namespace gkc
{
//==============================================================================
struct Theme
{
    static juce::Colour window() { return juce::Colour (0xff17181c); }
    static juce::Colour sidebar() { return juce::Colour (0xff111215); }
    static juce::Colour card() { return juce::Colour (0xff22242a); }
    static juce::Colour cardHover() { return juce::Colour (0xff292c33); }
    static juce::Colour raised() { return juce::Colour (0xff2e3139); }
    static juce::Colour line() { return juce::Colours::white.withAlpha (0.07f); }
    static juce::Colour text() { return gk::Palette::grooveDefault().text; } // cream
    static juce::Colour dim() { return text().withAlpha (0.62f); }
    static juce::Colour faint() { return text().withAlpha (0.38f); }
    static juce::Colour coral() { return juce::Colour (0xffff6b4a); }
    static juce::Colour green() { return juce::Colour (0xff3ecf8e); }
    static juce::Colour yellow() { return juce::Colour (0xffffc43d); }
    static juce::Colour ink() { return juce::Colour (0xff121212); } // the plug-ins' outline
    static constexpr float radius = 12.0f;
};

//==============================================================================
/** Every font of the app. To switch to the site's fonts (Bricolage
    Grotesque for titles, Hanken Grotesk for text, both SIL OFL), add their
    TTFs to ConnectAssets and return them from heading() / ui() here. */
struct ConnectFonts
{
    /** Lilita One: the brand and the big titles only. */
    static juce::Font brand (float h) { return gk::GrooveFonts::font (h); }
    /** Titles and labels (system UI font, bold). */
    static juce::Font heading (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }
    /** Body text (system UI font). */
    static juce::Font ui (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }
};

//==============================================================================
/** The embedded images (apps/connect/assets, made by
    scripts/prepare_connect_assets.sh from web-assets/). Invalid images
    when missing: callers fall back to a coloured initial tile. */
struct ConnectImages
{
    static juce::Image icon (const juce::String& slug);
    static juce::Image mascot (const juce::String& slug);
    static juce::Image hero (const juce::String& slug);
    static juce::Image banner();
    static juce::Image suiteIcon();
    /** The plug-in's colour, read from its icon's frame (coral if none). */
    static juce::Colour accentFor (const juce::String& slug);
};

//==============================================================================
namespace draw
{
    /** A soft drop shadow under a rounded rectangle. */
    void shadow (juce::Graphics&, juce::Rectangle<float> r, float radius, float strength = 1.0f, float offsetY = 6.0f);
    /** An image scaled to cover the area (cropped), clipped to a rounded rect. */
    void imageCover (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area, float radius, float alpha = 1.0f,
                     float anchorY = 0.5f);
    /** An image scaled to fit inside the area, centred. */
    void imageFit (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area, float alpha = 1.0f);
    /** The plug-in's icon, or a coloured tile with its initial. */
    void pluginIcon (juce::Graphics&, const juce::String& slug, const juce::String& name, juce::Rectangle<float> area);
    /** A small rounded "chip" with text; returns its width. */
    float chip (juce::Graphics&, juce::Rectangle<float> area, const juce::String& text, juce::Colour fill, juce::Colour ink,
                bool outline = false);
    /** An animated striped progress bar (phase in seconds); progress < 0 = unknown. */
    void progressBar (juce::Graphics&, juce::Rectangle<float> r, float progress, double phase);
} // namespace draw

namespace icons
{
    juce::Path grid();
    juce::Path download();
    juce::Path compass();
    juce::Path gear();
    juce::Path refresh();
    juce::Path back();
    juce::Path dots();
    juce::Path globe();
    juce::Path folder();
    juce::Path trash();
    juce::Path check();
    juce::Path close();
} // namespace icons

//==============================================================================
class ConnectLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ConnectLookAndFeel();

    juce::Font getPopupMenuFont() override { return ConnectFonts::ui (14.5f); }
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Font getAlertWindowTitleFont() override { return ConnectFonts::heading (17.0f); }
    juce::Font getAlertWindowMessageFont() override { return ConnectFonts::ui (14.0f); }
    juce::Font getAlertWindowFont() override { return ConnectFonts::ui (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return ConnectFonts::ui (14.0f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return ConnectFonts::ui (14.5f); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool vertical, int thumbStart,
                        int thumbSize, bool over, bool down) override;
};

//==============================================================================
/** The app's button: coral (primary), ghost (secondary) or danger; an
    optional icon; hover and press animate. */
class ActionButton final : public juce::Button, private juce::Timer
{
public:
    enum class Style
    {
        primary,
        secondary,
        ghost,
        danger
    };

    explicit ActionButton (const juce::String& text = {}, Style s = Style::primary);

    void setStyle (Style s);
    void setIcon (juce::Path p);
    void setFontHeight (float h) { fontHeight = h; repaint(); }

    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    void buttonStateChanged() override;
    void timerCallback() override;

    Style style;
    juce::Path icon;
    float hover = 0.0f, fontHeight = 14.0f;
};

/** A round icon-only button (refresh, menu, back). */
class IconButton final : public juce::Button
{
public:
    explicit IconButton (juce::Path p, const juce::String& tooltip = {});
    void setIcon (juce::Path p) { icon = std::move (p); repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    juce::Path icon;
};
} // namespace gkc
