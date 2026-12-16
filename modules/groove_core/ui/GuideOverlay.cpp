namespace gk
{
//==============================================================================
class GuideOverlay::Pill final : public juce::Button
{
public:
    Pill (const Palette& p, const juce::String& text, bool filledIn) : juce::Button (text), palette (p), filled (filledIn)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (true);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f).translated (0.0f, down ? 1.0f : 0.0f);
        const auto fill = filled ? palette (palette.beret) : palette (palette.plaque);
        g.setColour (fill.withMultipliedBrightness (over ? 1.12f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        g.setColour (filled ? palette (palette.text) : palette (palette.outline));
        g.setFont (GrooveFonts::font (12.0f).withExtraKerningFactor (0.06f));
        g.drawText (getButtonText(), b, juce::Justification::centred);
    }

private:
    const Palette& palette;
    bool filled;
};

//==============================================================================
class GuideOverlay::Content final : public juce::Component
{
public:
    Content (const Palette& p, std::vector<Section> s) : palette (p), sections (std::move (s)) {}

    void layout (int w)
    {
        blocks.clear();
        float y = 0.0f;
        for (const auto& s : sections)
        {
            juce::AttributedString t, b;
            t.append (s.title, GrooveFonts::font (14.0f).withExtraKerningFactor (0.05f), palette (palette.beret));
            b.append (s.body, juce::FontOptions (13.0f), palette (palette.text).withAlpha (0.9f));
            b.setLineSpacing (2.0f);
            juce::TextLayout lt, lb;
            if (s.title.isNotEmpty())
                lt.createLayout (t, (float) w);
            lb.createLayout (b, (float) w);
            y += lt.getHeight() + (s.title.isNotEmpty() ? 4.0f : 0.0f) + lb.getHeight() + 16.0f;
            blocks.emplace_back (std::move (lt), std::move (lb));
        }
        setSize (w, (int) std::ceil (y));
    }

    void paint (juce::Graphics& g) override
    {
        float y = 0.0f;
        for (const auto& [lt, lb] : blocks)
        {
            if (lt.getHeight() > 0.0f)
            {
                lt.draw (g, { 0.0f, y, (float) getWidth(), lt.getHeight() });
                y += lt.getHeight() + 4.0f;
            }
            lb.draw (g, { 0.0f, y, (float) getWidth(), lb.getHeight() });
            y += lb.getHeight() + 16.0f;
        }
    }

private:
    const Palette& palette;
    std::vector<Section> sections;
    std::vector<std::pair<juce::TextLayout, juce::TextLayout>> blocks;
};

//==============================================================================
std::vector<GuideOverlay::Section> GuideOverlay::parse (const juce::String& text)
{
    std::vector<Section> out;
    for (const auto& line : juce::StringArray::fromLines (text))
    {
        if (line.startsWith ("# "))
            out.push_back ({ line.substring (2).trim(), {} });
        else
        {
            if (out.empty())
                out.push_back ({});
            auto& body = out.back().body;
            if (body.isNotEmpty() || line.isNotEmpty())
                body << (body.isEmpty() ? "" : "\n") << line;
        }
    }
    for (auto& s : out)
        s.body = s.body.trimEnd();
    return out;
}

bool GuideOverlay::useFrench()
{
    static const bool french = [] {
        const auto forced = juce::SystemStats::getEnvironmentVariable ("GK_LANG", {});
        if (forced.isNotEmpty())
            return forced.startsWithIgnoreCase ("fr");
        return juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("fr")
               || juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("fr");
    }();
    return french;
}

GuideOverlay::GuideOverlay (const Palette& p, juce::String pluginName, juce::String text, juce::String updateSlug)
    : palette (p), name (std::move (pluginName))
{
    const bool french = useFrench();
    content = std::make_unique<Content> (palette, parse (text));
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    okButton = std::make_unique<Pill> (palette, "OK", false);
    okButton->onClick = [this] { setVisible (false); };
    addAndMakeVisible (*okButton);

    // updates and the other plug-ins: Groove Knobs Connect
    connectButton = std::make_unique<Pill> (palette, connect::isInstalled() ? (french ? juce::String::fromUTF8 ("OUVRIR GROOVE KNOBS CONNECT") : "OPEN GROOVE KNOBS CONNECT")
                                                                           : (french ? juce::String::fromUTF8 ("MISES \xc3\x80 JOUR : GROOVE KNOBS CONNECT") : "UPDATES: GET GROOVE KNOBS CONNECT"),
                                            true);
    connectButton->setTooltip (french ? juce::String::fromUTF8 ("L'appli gratuite qui installe et met \xc3\xa0 jour tous les plugins Groove Knobs")
                                      : "The free app that installs and updates every Groove Knobs plug-in");
    connectButton->onClick = [updateSlug] { connect::open (updateSlug); };
    addAndMakeVisible (*connectButton);

    setWantsKeyboardFocus (true);
}

GuideOverlay::~GuideOverlay() = default;

void GuideOverlay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillAll();
    g.setColour (palette (palette.surface).darker (0.35f).withAlpha (0.98f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (palette (palette.outline));
    g.drawRoundedRectangle (b.reduced (0.75f), 12.0f, 1.5f);
    g.setColour (palette (palette.text));
    g.setFont (GrooveFonts::font (20.0f).withExtraKerningFactor (0.06f));
    g.drawText (juce::String ("GUIDE ") + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) + " " + name.toUpperCase(),
                juce::Rectangle<int> (24, 16, getWidth() - 110, 30), juce::Justification::left, true);
}

void GuideOverlay::resized()
{
    okButton->setBounds (getWidth() - 76, 18, 52, 26);
    connectButton->setBounds (juce::Rectangle<int> (juce::jmin (300, getWidth() - 48), 30).withCentre ({ getWidth() / 2, getHeight() - 32 }));
    viewport.setBounds (getLocalBounds().reduced (20, 0).withTrimmedTop (56).withTrimmedBottom (60));
    content->layout (viewport.getWidth() - 14);
}

bool GuideOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        setVisible (false);
        return true;
    }
    return false;
}
} // namespace gk
