#include "ConnectViews.h"

#ifndef CONNECT_VERSION_STRING
 #define CONNECT_VERSION_STRING "0.0.0"
#endif

namespace gkc
{
namespace
{
    juce::String arrow() { return juce::String::fromUTF8 (" \xe2\x86\x92 "); }
    juce::String bullet() { return juce::String::fromUTF8 ("\xe2\x80\xa2"); }
    juce::String dash() { return juce::String::fromUTF8 ("\xe2\x80\x94"); }

    struct Pill
    {
        juce::Colour fill, ink;
    };

    Pill statusPill (Status s)
    {
        switch (s)
        {
            case Status::upToDate: return { Theme::green().withAlpha (0.16f), Theme::green() };
            case Status::updateAvailable: return { Theme::yellow().withAlpha (0.17f), Theme::yellow() };
            case Status::notInstalled: return { juce::Colours::white.withAlpha (0.08f), Theme::dim() };
            case Status::unavailableOnOs: return { juce::Colours::white.withAlpha (0.05f), Theme::faint() };
        }
        return {};
    }

    juce::String versionText (const RowState& st)
    {
        const auto& latest = st.entry.version;
        if (st.status == Status::updateAvailable && st.installed.version.isNotEmpty() && latest.isNotEmpty())
            return st.installed.version + arrow() + latest;
        if (st.installed.isInstalled() && st.installed.version.isNotEmpty())
            return "v" + st.installed.version;
        return latest.isNotEmpty() ? "v" + latest : juce::String ("v?");
    }

    juce::String messageFor (const RowState& st, bool& isError)
    {
        isError = st.messageIsError;
        if (st.message.isNotEmpty())
            return st.message;
        isError = false;
        if (st.phase == RowState::Phase::waitingInstaller)
            return tr (currentOs() == Os::windows ? Txt::waitingSilent : Txt::waitingInstaller);
        if (st.phase == RowState::Phase::installing)
            return tr (Txt::installingBundles);
        if (st.installed.duplicates)
            return tr (Txt::duplicates);
        return {};
    }

    void drawMascotArt (juce::Graphics& g, const RowState& st, juce::Rectangle<float> art, float radius, float glow)
    {
        const auto accent = ConnectImages::accentFor (st.entry.slug);
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (art.getX(), art.getY(), art.getWidth(), art.getHeight(), radius, radius, true, true, false, false);
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f), art.getTopLeft(), Theme::card().withAlpha (0.0f),
                                                     art.getBottomLeft(), false));
            g.fillRect (art);
            juce::ColourGradient halo (accent.withAlpha (0.35f + 0.15f * glow), art.getCentreX(), art.getCentreY() + 8.0f,
                                       accent.withAlpha (0.0f), art.getCentreX() + art.getHeight() * 0.75f, art.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillRect (art);
        }
        const auto mascot = ConnectImages::mascot (st.entry.slug);
        if (mascot.isValid())
            draw::imageFit (g, mascot, art.reduced (8.0f, 6.0f).translated (0.0f, -2.0f * glow));
        else
            draw::pluginIcon (g, st.entry.slug, st.entry.name, art.withSizeKeepingCentre (72.0f, 72.0f));
    }
} // namespace

juce::String primaryLabel (const RowState& st)
{
    switch (st.status)
    {
        case Status::updateAvailable: return tr (Txt::update);
        case Status::notInstalled: return tr (Txt::install);
        case Status::upToDate: return tr (Txt::details);
        case Status::unavailableOnOs: return tr (Txt::unavailable);
    }
    return {};
}

juce::String statusLabel (Status s)
{
    switch (s)
    {
        case Status::upToDate: return tr (Txt::upToDate);
        case Status::updateAvailable: return tr (Txt::updateAvailable);
        case Status::notInstalled: return tr (Txt::notInstalled);
        case Status::unavailableOnOs: return tr (Txt::unavailable);
    }
    return {};
}

//==============================================================================
class Sidebar::NavItem final : public juce::Button
{
public:
    NavItem (View v, juce::Path p) : juce::Button ({}), view (v), icon (std::move (p))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    View view;
    bool selected = false;
    int badge = 0;
    bool badgeHot = false;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (10.0f, 2.0f);
        if (selected || over)
        {
            g.setColour (juce::Colours::white.withAlpha (selected ? 0.075f : 0.04f));
            g.fillRoundedRectangle (r, 9.0f);
        }
        if (selected)
        {
            g.setColour (Theme::coral());
            g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() - 10.0f + 1.0f, r.getCentreY() - 9.0f, 3.0f, 18.0f), 1.5f);
        }
        auto row = r.reduced (12.0f, 0.0f);
        const auto iconArea = row.removeFromLeft (20.0f).withSizeKeepingCentre (19.0f, 19.0f);
        const float s = iconArea.getWidth() / 24.0f;
        g.setColour (selected ? Theme::coral() : Theme::text().withAlpha (over ? 0.9f : 0.62f));
        g.strokePath (icon, juce::PathStrokeType (2.0f / s * 0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::scale (s).translated (iconArea.getX(), iconArea.getY()));
        row.removeFromLeft (12.0f);
        if (badge > 0)
        {
            const auto font = ConnectFonts::ui (11.5f, true);
            const auto text = juce::String (badge);
            const float w = juce::jmax (22.0f, juce::GlyphArrangement::getStringWidth (font, text) + 12.0f);
            auto b = row.removeFromRight (w).withSizeKeepingCentre (w, 20.0f);
            g.setColour (badgeHot ? Theme::coral() : juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (b, 10.0f);
            g.setColour (badgeHot ? juce::Colours::white : Theme::dim());
            g.setFont (font);
            g.drawText (text, b, juce::Justification::centred);
        }
        g.setColour (selected ? Theme::text() : Theme::text().withAlpha (over ? 0.95f : 0.75f));
        g.setFont (ConnectFonts::ui (14.5f, selected));
        g.drawText (getButtonText(), row, juce::Justification::centredLeft, true);
    }

private:
    juce::Path icon;
};

Sidebar::Sidebar (Controller& c) : controller (c)
{
    const std::pair<View, juce::Path> entries[] = { { View::myPlugins, icons::grid() },
                                                     { View::updates, icons::download() },
                                                     { View::discover, icons::compass() },
                                                     { View::settings, icons::gear() } };
    for (const auto& [entryView, entryIcon] : entries)
    {
        auto* item = items.add (new NavItem (entryView, entryIcon));
        item->onClick = [this, target = entryView] { controller.navigate (target); };
        addAndMakeVisible (item);
    }
    statusButton.setFontHeight (13.0f);
    statusButton.onClick = [this]
    {
        if (updates > 0)
            controller.updateAll();
        else if (discover > 0)
            controller.navigate (View::discover);
        else
            juce::URL ("https://www.lalzin.com/plugins").launchInDefaultBrowser();
    };
    addAndMakeVisible (statusButton);
    siteLink.setURL (juce::URL ("https://www.lalzin.com/plugins"));
    siteLink.setButtonText ("lalzin.com");
    siteLink.setFont (ConnectFonts::ui (12.5f), false, juce::Justification::centredRight);
    siteLink.setColour (juce::HyperlinkButton::textColourId, Theme::faint());
    addAndMakeVisible (siteLink);
    refresh();
}

Sidebar::~Sidebar() = default;

void Sidebar::setCurrent (View v)
{
    current = v;
    refresh();
}

void Sidebar::refresh()
{
    installed = discover = 0;
    juce::String firstUpdate, firstInstalled;
    for (auto& s : controller.rowStates())
    {
        if (s->installed.isInstalled())
        {
            ++installed;
            if (firstInstalled.isEmpty())
                firstInstalled = s->entry.slug;
        }
        else if (s->status == Status::notInstalled)
            ++discover;
        if (s->status == Status::updateAvailable && firstUpdate.isEmpty())
            firstUpdate = s->entry.slug;
    }
    updates = controller.updateCount();
    // the mascot of the card: the first plug-in to update, else one you have
    statusSlug = firstUpdate.isNotEmpty() ? firstUpdate : firstInstalled.isNotEmpty() ? firstInstalled : juce::String ("ballroom");
    for (auto* item : items)
    {
        item->selected = item->view == current || (current == View::detail && item->view == View::myPlugins);
        switch (item->view)
        {
            case View::myPlugins: item->setButtonText (tr (Txt::navMyPlugins)); item->badge = installed; item->badgeHot = false; break;
            case View::updates:
                item->setButtonText (tr (Txt::navUpdates));
                item->badge = controller.updateCount();
                item->badgeHot = true;
                break;
            case View::discover: item->setButtonText (tr (Txt::navDiscover)); item->badge = discover; item->badgeHot = false; break;
            case View::settings: item->setButtonText (tr (Txt::settings)); item->badge = 0; break;
            case View::detail: break;
        }
        item->repaint();
    }
    statusButton.setButtonText (updates > 0 ? tr (Txt::updateAll) : discover > 0 ? tr (Txt::navDiscover) : tr (Txt::openSite));
    statusButton.setStyle (updates > 0 ? ActionButton::Style::primary : ActionButton::Style::secondary);
    if (updates == 0 && discover > 0)
        statusButton.setIcon (icons::compass());
    else if (updates == 0)
        statusButton.setIcon (icons::globe());
    else
        statusButton.setIcon (icons::download());
    repaint();
}

void Sidebar::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::sidebar().brighter (0.04f), 0.0f, 0.0f, Theme::sidebar(), 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setColour (Theme::line());
    g.fillRect (b.getRight() - 1.0f, 0.0f, 1.0f, b.getHeight());

    // brand: the suite icon + "Groove Knobs" lettering + CONNECT
    const auto iconArea = juce::Rectangle<float> (20.0f, 22.0f, 46.0f, 46.0f);
    const auto suite = ConnectImages::suiteIcon();
    if (suite.isValid())
    {
        draw::shadow (g, iconArea.reduced (3.0f), 9.0f, 0.8f, 3.0f);
        draw::imageFit (g, suite, iconArea);
    }
    g.setColour (Theme::text());
    g.setFont (ConnectFonts::brand (21.0f));
    g.drawText ("Groove Knobs", juce::Rectangle<float> (76.0f, 23.0f, b.getWidth() - 80.0f, 24.0f), juce::Justification::centredLeft);
    g.setColour (Theme::coral());
    g.setFont (ConnectFonts::ui (11.0f, true).withExtraKerningFactor (0.22f));
    g.drawText ("CONNECT", juce::Rectangle<float> (77.0f, 47.0f, 120.0f, 16.0f), juce::Justification::centredLeft);

    // status card: what to do now, with a mascot
    const auto c = statusCard();
    const auto accent = updates > 0 ? Theme::coral() : Theme::green();
    draw::shadow (g, c, Theme::radius, 0.9f, 4.0f);
    g.setGradientFill (juce::ColourGradient (Theme::card(), c.getTopLeft(), Theme::card().darker (0.18f), c.getBottomLeft(), false));
    g.fillRoundedRectangle (c, Theme::radius);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (c, Theme::radius);
        g.reduceClipRegion (clip);
        juce::ColourGradient glow (ConnectImages::accentFor (statusSlug).withAlpha (0.42f), c.getX() + 34.0f, c.getY() + 40.0f,
                                   ConnectImages::accentFor (statusSlug).withAlpha (0.0f), c.getX() + 120.0f, c.getY() + 40.0f, true);
        g.setGradientFill (glow);
        g.fillRect (c);
    }
    g.setColour (Theme::text().withAlpha (0.07f));
    g.drawRoundedRectangle (c.reduced (0.5f), Theme::radius, 1.0f);

    // the mascot steps a little out of the card, at the top
    const auto art = juce::Rectangle<float> (c.getX() + 4.0f, c.getY() - 14.0f, 64.0f, 76.0f);
    const auto mascot = ConnectImages::mascot (statusSlug);
    if (mascot.isValid())
        draw::imageFit (g, mascot, art);
    else
        draw::pluginIcon (g, statusSlug, statusSlug, art.withSizeKeepingCentre (44.0f, 44.0f));

    auto t = juce::Rectangle<float> (art.getRight() + 4.0f, c.getY() + 12.0f, c.getRight() - art.getRight() - 14.0f, 54.0f);
    g.setColour (accent);
    g.fillEllipse (t.getX(), t.getY() + 5.0f, 6.0f, 6.0f);
    g.setFont (ConnectFonts::ui (10.5f, true).withExtraKerningFactor (0.16f));
    g.drawText (tr (Txt::statusLabel).toUpperCase(), t.removeFromTop (16.0f).withTrimmedLeft (11.0f), juce::Justification::centredLeft, true);
    g.setColour (Theme::text());
    g.setFont (ConnectFonts::heading (15.0f));
    const auto title = updates == 1 ? tr (Txt::sidebarUpdatesOne)
                       : updates > 1 ? tr (Txt::sidebarUpdates, juce::String (updates))
                                     : tr (Txt::emptyUpdatesTitle);
    g.drawFittedText (title, t.removeFromTop (20.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
    g.setColour (Theme::faint());
    g.setFont (ConnectFonts::ui (12.0f));
    const auto sub = installed == 0 ? tr (Txt::installedNone)
                     : installed == 1 ? tr (Txt::installedOne)
                                      : tr (Txt::installedMany, juce::String (installed));
    g.drawFittedText (sub, t.removeFromTop (17.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);

    g.setColour (Theme::faint());
    g.setFont (ConnectFonts::ui (11.5f));
    g.drawText ("Connect " CONNECT_VERSION_STRING, getLocalBounds().removeFromBottom (30).reduced (18, 0), juce::Justification::centredLeft);
}

juce::Rectangle<float> Sidebar::statusCard() const
{
    // above the footer (version + lalzin.com)
    return getLocalBounds().withTrimmedBottom (40).removeFromBottom (122).reduced (14, 0).toFloat();
}

void Sidebar::mouseUp (const juce::MouseEvent& e)
{
    // the card itself opens the updates (or my plug-ins when all is up to date)
    if (statusCard().contains (e.position))
        controller.navigate (updates > 0 ? View::updates : View::myPlugins);
}

void Sidebar::resized()
{
    int y = 96;
    for (auto* item : items)
    {
        if (item->view == View::settings)
            y += 14;
        item->setBounds (0, y, getWidth(), 40);
        y += 42;
    }
    const auto c = statusCard().toNearestInt();
    statusButton.setBounds (c.getX() + 12, c.getBottom() - 12 - 32, c.getWidth() - 24, 32);
    siteLink.setBounds (getLocalBounds().removeFromBottom (30).reduced (16, 0).removeFromRight (90));
}

//==============================================================================
PluginCard::PluginCard (Controller& c, RowState& s) : controller (c), st (s)
{
    addAndMakeVisible (action);
    addAndMakeVisible (menu);
    addChildComponent (cancel);
    menu.setTooltip (tr (Txt::more));
    cancel.setTooltip (tr (Txt::cancel));
    action.onClick = [this]
    {
        if (st.status == Status::upToDate)
            controller.openDetail (st.entry.slug);
        else
            controller.primaryAction (st.entry.slug);
    };
    menu.onClick = [this] { controller.showRowMenu (st.entry.slug, &menu); };
    cancel.onClick = [this] { controller.cancelDownload (st.entry.slug); };
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (false);
    refresh();
}

void PluginCard::refresh()
{
    const bool downloading = st.phase == RowState::Phase::downloading;
    const bool waiting = st.phase == RowState::Phase::waitingInstaller || st.phase == RowState::Phase::waitingUninstall
                         || st.phase == RowState::Phase::installing;
    action.setVisible (! downloading);
    cancel.setVisible (downloading);
    action.setButtonText (st.phase == RowState::Phase::installing ? tr (Txt::installingBundles) : waiting ? tr (Txt::inInstaller) : primaryLabel (st));
    action.setEnabled (! waiting && st.status != Status::unavailableOnOs);
    action.setStyle (st.status == Status::updateAvailable || st.status == Status::notInstalled ? ActionButton::Style::primary
                                                                                             : ActionButton::Style::secondary);
    if (downloading || st.highlight > 0.0f)
        startTimerHz (30);
    repaint();
}

juce::Rectangle<float> PluginCard::body() const
{
    return getLocalBounds().toFloat().reduced ((float) margin).translated (0.0f, -3.0f * lift);
}

void PluginCard::mouseEnter (const juce::MouseEvent&)
{
    startTimerHz (60);
}

void PluginCard::mouseExit (const juce::MouseEvent&)
{
    startTimerHz (60);
}

void PluginCard::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && e.eventComponent == this)
        controller.openDetail (st.entry.slug);
}

void PluginCard::timerCallback()
{
    const float target = isMouseOverOrDragging (true) ? 1.0f : 0.0f;
    lift += (target - lift) * 0.25f;
    const bool settled = std::abs (target - lift) < 0.01f;
    if (settled)
        lift = target;
    if (settled && st.phase != RowState::Phase::downloading && st.highlight <= 0.0f)
        stopTimer();
    resized();
    repaint();
}

void PluginCard::paint (juce::Graphics& g)
{
    auto r = body();
    const float rad = Theme::radius;
    draw::shadow (g, r, rad, 0.9f + 0.7f * lift, 5.0f + 5.0f * lift);
    g.setGradientFill (juce::ColourGradient (Theme::card().brighter (0.04f * lift), r.getTopLeft(), Theme::card().darker (0.18f),
                                             r.getBottomLeft(), false));
    g.fillRoundedRectangle (r, rad);
    const float hl = juce::jlimit (0.0f, 1.0f, st.highlight);
    g.setColour (hl > 0.0f ? Theme::coral().withAlpha (0.4f + 0.6f * hl) : Theme::text().withAlpha (0.06f + 0.06f * lift));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, hl > 0.0f ? 2.0f : 1.0f);

    // art: the mascot on the plug-in's colour
    auto art = r.removeFromTop (124.0f);
    drawMascotArt (g, st, art, rad, lift);

    auto content = r.reduced (16.0f, 0.0f);
    content.removeFromTop (12.0f);
    // name, with the icon
    auto nameRow = content.removeFromTop (26.0f);
    draw::pluginIcon (g, st.entry.slug, st.entry.name, nameRow.removeFromLeft (26.0f));
    nameRow.removeFromLeft (9.0f);
    g.setColour (Theme::text());
    g.setFont (ConnectFonts::heading (16.5f));
    g.drawText (st.entry.name, nameRow, juce::Justification::centredLeft, true);

    content.removeFromTop (6.0f);
    auto textArea = content.removeFromTop (36.0f);
    bool isError = false;
    const auto msg = messageFor (st, isError);
    if (msg.isNotEmpty())
    {
        g.setColour (isError ? juce::Colour (0xffff8a80) : st.installed.duplicates && st.message.isEmpty() ? Theme::yellow() : Theme::text());
        g.setFont (ConnectFonts::ui (12.5f, true));
        g.drawFittedText (msg, textArea.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }
    else
    {
        g.setColour (Theme::dim());
        g.setFont (ConnectFonts::ui (13.0f));
        g.drawFittedText (st.entry.tagline, textArea.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }

    content.removeFromTop (8.0f);
    auto chips = content.removeFromTop (22.0f);
    const float vw = draw::chip (g, chips, versionText (st), juce::Colours::white.withAlpha (0.06f), Theme::text().withAlpha (0.85f));
    const auto pill = statusPill (st.status);
    const auto label = statusLabel (st.status);
    const float pw = juce::GlyphArrangement::getStringWidth (ConnectFonts::ui (12.0f, true), label) + 18.0f;
    if (vw + 8.0f + pw <= chips.getWidth())
        draw::chip (g, chips.withTrimmedLeft (chips.getWidth() - pw), label, pill.fill, pill.ink);

    if (st.phase == RowState::Phase::downloading)
    {
        const auto bar = action.getBounds().toFloat().withTrimmedRight (40.0f);
        g.setColour (Theme::text().withAlpha (0.85f));
        g.setFont (ConnectFonts::ui (12.0f, true));
        const auto pct = st.progress < 0.0f ? juce::String ((double) st.bytes / (1024.0 * 1024.0), 1) + " MB"
                                            : juce::String (juce::roundToInt (st.progress * 100.0f)) + " %";
        g.drawText (tr (Txt::downloading, pct), bar.withHeight (16.0f), juce::Justification::centredLeft, true);
        draw::progressBar (g, bar.withTrimmedTop (21.0f).withHeight (9.0f), st.progress, controller.animationTime());
    }
}

void PluginCard::resized()
{
    const auto r = body().toNearestInt();
    menu.setBounds (r.getRight() - 42, r.getY() + 10, 32, 32);
    const auto button = juce::Rectangle<int> (r.getX() + 16, r.getBottom() - 50, r.getWidth() - 32, 36);
    action.setBounds (button);
    cancel.setBounds (button.withTrimmedLeft (button.getWidth() - 32).withSizeKeepingCentre (30, 30));
}

//==============================================================================
GridPage::GridPage (Controller& c, View which) : controller (c), view (which)
{
    addChildComponent (bannerButton);
    addChildComponent (emptyButton);
    bannerButton.setIcon (icons::download());
    bannerButton.onClick = [this] { controller.updateAll(); };
    emptyButton.onClick = [this] { controller.navigate (view == View::discover ? View::myPlugins : View::discover); };
}

bool GridPage::shows (const RowState& st) const
{
    switch (view)
    {
        case View::myPlugins: return st.installed.isInstalled() || st.phase != RowState::Phase::idle;
        case View::updates: return st.status == Status::updateAvailable || (st.phase != RowState::Phase::idle && st.installed.isInstalled());
        case View::discover: return ! st.installed.isInstalled();
        case View::settings:
        case View::detail: break;
    }
    return false;
}

void GridPage::rebuild()
{
    juce::StringArray next;
    for (auto& s : controller.rowStates())
        if (shows (*s))
            next.add (s->entry.slug);
    if (next == slugs && cards.size() == next.size())
    {
        refresh();
        return;
    }
    slugs = next;
    cards.clear();
    for (auto& s : controller.rowStates())
        if (slugs.contains (s->entry.slug))
            addAndMakeVisible (cards.add (new PluginCard (controller, *s)));
    refresh();
    resized();
}

void GridPage::refresh()
{
    for (auto* c : cards)
        c->refresh();
    const int n = controller.updateCount();
    bannerButton.setButtonText (tr (Txt::updateAll));
    bannerButton.setVisible (view == View::updates && n > 0);
    emptyButton.setButtonText (view == View::discover ? tr (Txt::navMyPlugins) : tr (Txt::navDiscover));
    emptyButton.setVisible (cards.isEmpty() && view != View::updates);
    repaint();
}

PluginCard* GridPage::cardFor (const juce::String& slug)
{
    for (auto* c : cards)
        if (c->state().entry.slug == slug)
            return c;
    return nullptr;
}

int GridPage::layoutFor (int width)
{
    int y = 0;
    bannerArea = {};
    emptyArea = {};
    if (view == View::updates && controller.updateCount() > 0)
    {
        bannerArea = { 0, 0, width, 176 };
        y = bannerArea.getBottom() + 14;
    }
    if (cards.isEmpty())
    {
        emptyArea = { 0, y, width, 360 };
        y = emptyArea.getBottom();
    }
    else
    {
        const int gap = 2; // the cards carry their own margin (shadow, lift)
        const int cw = PluginCard::minWidth + 2 * PluginCard::margin;
        const int cols = juce::jmax (1, (width + gap) / (cw + gap));
        const int w = (width - gap * (cols - 1)) / cols;
        y -= PluginCard::margin - 4;
        for (int i = 0; i < cards.size(); ++i)
        {
            const int col = i % cols, rowIndex = i / cols;
            cards[i]->setBounds (col * (w + gap), y + rowIndex * (PluginCard::preferredHeight + gap), w, PluginCard::preferredHeight);
        }
        const int rowsCount = (cards.size() + cols - 1) / cols;
        y += rowsCount * (PluginCard::preferredHeight + gap) + 12;
    }
    setSize (width, y);
    return y;
}

void GridPage::resized()
{
    if (! bannerArea.isEmpty())
    {
        auto b = bannerArea.reduced (28, 0);
        bannerButton.setBounds (b.getX(), b.getBottom() - 64, 210, 40);
    }
    if (! emptyArea.isEmpty())
        emptyButton.setBounds (emptyArea.getCentreX() - 90, emptyArea.getY() + 300, 180, 38);
}

void GridPage::paint (juce::Graphics& g)
{
    if (! bannerArea.isEmpty())
    {
        const auto b = bannerArea.toFloat();
        draw::shadow (g, b, Theme::radius, 1.0f, 6.0f);
        g.setColour (Theme::card());
        g.fillRoundedRectangle (b, Theme::radius);
        draw::imageCover (g, ConnectImages::banner(), b.withTrimmedLeft (b.getWidth() * 0.42f), Theme::radius, 0.95f, 0.62f);
        // fade the banner into the card from the left
        juce::ColourGradient fade (Theme::card(), b.getX() + b.getWidth() * 0.42f, 0.0f, Theme::card().withAlpha (0.0f),
                                   b.getX() + b.getWidth() * 0.66f, 0.0f, false);
        g.setGradientFill (fade);
        g.fillRoundedRectangle (b, Theme::radius);
        g.setColour (Theme::card());
        g.fillRoundedRectangle (b.withWidth (b.getWidth() * 0.42f + 2.0f), Theme::radius);
        juce::ColourGradient warm (Theme::coral().withAlpha (0.12f), b.getX(), b.getY(), Theme::coral().withAlpha (0.0f), b.getX() + 300.0f,
                                   b.getBottom(), false);
        g.setGradientFill (warm);
        g.fillRoundedRectangle (b, Theme::radius);
        g.setColour (Theme::text().withAlpha (0.07f));
        g.drawRoundedRectangle (b.reduced (0.5f), Theme::radius, 1.0f);

        auto t = bannerArea.reduced (28, 22).toFloat();
        g.setColour (Theme::coral());
        g.setFont (ConnectFonts::ui (11.5f, true).withExtraKerningFactor (0.18f));
        g.drawText (tr (Txt::latestBadge).toUpperCase(), t.removeFromTop (16.0f), juce::Justification::centredLeft);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (25.0f));
        const int n = controller.updateCount();
        g.drawText (n == 1 ? tr (Txt::updatesOne) : tr (Txt::updatesCount, juce::String (n)), t.removeFromTop (34.0f).withWidth (b.getWidth() * 0.48f),
                    juce::Justification::centredLeft, true);
        g.setColour (Theme::dim());
        g.setFont (ConnectFonts::ui (13.5f));
        g.drawFittedText (tr (Txt::updatesBannerText), t.removeFromTop (40.0f).withWidth (b.getWidth() * 0.44f).toNearestInt(),
                          juce::Justification::topLeft, 2, 1.0f);
    }
    if (! emptyArea.isEmpty())
    {
        const auto e = emptyArea.toFloat();
        const juce::String slug = view == View::updates ? "french-filter" : view == View::discover ? "ballroom" : "pew-pew";
        const auto mascot = ConnectImages::mascot (slug);
        const auto art = juce::Rectangle<float> (e.getCentreX() - 90.0f, e.getY() + 24.0f, 180.0f, 180.0f);
        juce::ColourGradient halo (ConnectImages::accentFor (slug).withAlpha (0.35f), art.getCentreX(), art.getCentreY(),
                                   Theme::window().withAlpha (0.0f), art.getCentreX() + 140.0f, art.getCentreY(), true);
        g.setGradientFill (halo);
        g.fillEllipse (art.expanded (60.0f));
        draw::imageFit (g, mascot, art);
        const auto title = view == View::updates ? tr (Txt::emptyUpdatesTitle) : view == View::discover ? tr (Txt::emptyDiscoverTitle)
                                                                                                         : tr (Txt::emptyMyTitle);
        const auto text = view == View::updates ? tr (Txt::emptyUpdatesText) : view == View::discover ? tr (Txt::emptyDiscoverText)
                                                                                                       : tr (Txt::emptyMyText);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (21.0f));
        g.drawText (title, juce::Rectangle<float> (e.getX(), art.getBottom() + 14.0f, e.getWidth(), 28.0f), juce::Justification::centred);
        g.setColour (Theme::dim());
        g.setFont (ConnectFonts::ui (14.0f));
        g.drawFittedText (text, juce::Rectangle<float> (e.getCentreX() - 230.0f, art.getBottom() + 46.0f, 460.0f, 40.0f).toNearestInt(),
                          juce::Justification::centredTop, 2, 1.0f);
    }
}

//==============================================================================
DetailPage::DetailPage (Controller& c) : controller (c)
{
    for (auto* b : { &backButton, &action, &cancel, &pageButton, &uninstallButton })
        addAndMakeVisible (*b);
    addAndMakeVisible (revealButton);
    backButton.setIcon (icons::back());
    pageButton.setIcon (icons::globe());
    uninstallButton.setIcon (icons::trash());
    backButton.onClick = [this] { controller.navigate (View::myPlugins); };
    action.onClick = [this] { controller.primaryAction (current); };
    cancel.onClick = [this] { controller.cancelDownload (current); };
    pageButton.onClick = [this] { controller.openPage (current); };
    uninstallButton.onClick = [this] { controller.confirmUninstall (current); };
    revealButton.onClick = [this] { controller.revealFiles (current); };
}

const RowState* DetailPage::state() const
{
    for (auto& s : controller.rowStates())
        if (s->entry.slug == current)
            return s.get();
    return nullptr;
}

void DetailPage::show (const juce::String& slug)
{
    current = slug;
    refresh();
}

void DetailPage::timerCallback()
{
    const auto* st = state();
    if (st == nullptr || st->phase != RowState::Phase::downloading)
        stopTimer();
    repaint (hero);
}

void DetailPage::refresh()
{
    const auto* st = state();
    if (st == nullptr)
        return;
    const bool downloading = st->phase == RowState::Phase::downloading;
    const bool waiting = st->phase == RowState::Phase::waitingInstaller || st->phase == RowState::Phase::waitingUninstall
                         || st->phase == RowState::Phase::installing;
    const bool canAct = st->status == Status::updateAvailable || st->status == Status::notInstalled;
    backButton.setButtonText (tr (Txt::back));
    action.setButtonText (st->phase == RowState::Phase::installing ? tr (Txt::installingBundles) : waiting ? tr (Txt::inInstaller) : primaryLabel (*st));
    action.setVisible (canAct && ! downloading);
    action.setEnabled (! waiting);
    action.setIcon (st->status == Status::updateAvailable || st->status == Status::notInstalled ? icons::download() : juce::Path());
    cancel.setButtonText (tr (Txt::cancel));
    cancel.setVisible (downloading);
    pageButton.setButtonText (tr (Txt::webPage));
    uninstallButton.setButtonText (tr (Txt::uninstall));
    uninstallButton.setVisible (st->installed.isInstalled());
    uninstallButton.setEnabled (st->phase == RowState::Phase::idle);
    revealButton.setVisible (st->installed.isInstalled());
    revealButton.setTooltip (controller.system() == Os::macos ? tr (Txt::revealMac) : tr (Txt::revealWin));
    if (downloading)
        startTimerHz (30);
    resized();
    repaint();
}

juce::TextLayout DetailPage::notesLayout (const ChangelogEntry& e, float width) const
{
    juce::AttributedString as;
    as.setWordWrap (juce::AttributedString::byWord);
    as.setLineSpacing (3.0f);
    for (int i = 0; i < e.notes.size(); ++i)
        as.append ((i > 0 ? "\n" : "") + e.notes[i], ConnectFonts::ui (13.5f), Theme::text().withAlpha (0.78f));
    juce::TextLayout layout;
    layout.createLayout (as, juce::jmax (80.0f, width));
    return layout;
}

int DetailPage::timelineHeight (float width) const
{
    const auto* st = state();
    if (st == nullptr || st->entry.changelog.empty())
        return 40;
    float h = 0.0f;
    for (const auto& e : st->entry.changelog)
        h += 30.0f + notesLayout (e, width).getHeight() + 22.0f;
    return (int) std::ceil (h);
}

int DetailPage::layoutFor (int width)
{
    hero = { 0, 48, width, 300 };
    const int gap = 18;
    const int infoW = juce::jlimit (240, 320, width / 3);
    const int notesW = width - infoW - gap;
    const int notesH = 64 + timelineHeight ((float) notesW - 84.0f);
    notesCard = { 0, hero.getBottom() + gap, notesW, notesH };
    notesCard.setHeight (juce::jmax (notesH, 380));
    infoCard = { notesCard.getRight() + gap, notesCard.getY(), infoW, notesCard.getHeight() };
    const int h = juce::jmax (notesCard.getBottom(), infoCard.getBottom()) + 16;
    setSize (width, h);
    return h;
}

void DetailPage::resized()
{
    backButton.setBounds (0, 4, 112, 34);
    auto row = juce::Rectangle<int> (hero.getX() + 32, hero.getBottom() - 70, hero.getWidth() - 64, 42);
    action.setBounds (row.removeFromLeft (190));
    cancel.setBounds (action.getBounds());
    row.removeFromLeft (10);
    pageButton.setBounds (row.removeFromLeft (170));
    auto infoBottom = infoCard.reduced (20, 20).removeFromBottom (36);
    revealButton.setBounds (infoBottom.removeFromRight (36));
    infoBottom.removeFromRight (8);
    uninstallButton.setBounds (infoBottom);
}

void DetailPage::paint (juce::Graphics& g)
{
    const auto* st = state();
    if (st == nullptr)
        return;
    const auto accent = ConnectImages::accentFor (st->entry.slug);

    // hero: the plug-in's interface, faded into the card on the left
    {
        const auto h = hero.toFloat();
        draw::shadow (g, h, 14.0f, 1.2f, 8.0f);
        g.setColour (Theme::card());
        g.fillRoundedRectangle (h, 14.0f);
        draw::imageCover (g, ConnectImages::hero (st->entry.slug), h.withTrimmedLeft (h.getWidth() * 0.4f), 14.0f, 1.0f, 0.3f);
        juce::ColourGradient fade (Theme::card(), h.getX() + h.getWidth() * 0.4f, 0.0f, Theme::card().withAlpha (0.0f),
                                   h.getX() + h.getWidth() * 0.62f, 0.0f, false);
        g.setGradientFill (fade);
        g.fillRoundedRectangle (h, 14.0f);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (h, 14.0f);
        g.reduceClipRegion (clip);
        g.setColour (Theme::card());
        g.fillRect (h.withWidth (h.getWidth() * 0.4f + 1.0f));
        juce::ColourGradient tint (accent.withAlpha (0.28f), h.getX(), h.getY(), accent.withAlpha (0.0f), h.getX() + h.getWidth() * 0.45f,
                                   h.getBottom(), false);
        g.setGradientFill (tint);
        g.fillRect (h);
        g.setColour (Theme::text().withAlpha (0.07f));
        g.drawRoundedRectangle (h.reduced (0.5f), 14.0f, 1.0f);

        auto t = hero.reduced (32, 30).toFloat();
        auto top = t.removeFromTop (76.0f);
        draw::shadow (g, top.withWidth (76.0f).reduced (6.0f), 14.0f, 0.8f, 4.0f);
        draw::pluginIcon (g, st->entry.slug, st->entry.name, top.removeFromLeft (76.0f));
        top.removeFromLeft (18.0f);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::brand (40.0f));
        g.drawText (st->entry.name, top.removeFromTop (48.0f), juce::Justification::bottomLeft, true);
        const auto pill = statusPill (st->status);
        auto chips = top.removeFromTop (28.0f).withTrimmedTop (4.0f);
        const float vw = draw::chip (g, chips, versionText (*st), juce::Colours::white.withAlpha (0.08f), Theme::text().withAlpha (0.9f));
        draw::chip (g, chips.withTrimmedLeft (vw + 8.0f), statusLabel (st->status), pill.fill, pill.ink);
        t.removeFromTop (16.0f);
        g.setColour (Theme::text().withAlpha (0.82f));
        g.setFont (ConnectFonts::ui (16.0f));
        g.drawFittedText (st->entry.tagline, t.removeFromTop (44.0f).withWidth (h.getWidth() * 0.5f).toNearestInt(), juce::Justification::topLeft,
                          2, 1.0f);

        bool isError = false;
        const auto msg = messageFor (*st, isError);
        if (st->phase == RowState::Phase::downloading)
        {
            const auto bar = juce::Rectangle<float> ((float) cancel.getRight() + 18.0f, (float) cancel.getY() + 8.0f, 260.0f, 10.0f);
            draw::progressBar (g, bar, st->progress, controller.animationTime());
            g.setColour (Theme::text().withAlpha (0.85f));
            g.setFont (ConnectFonts::ui (12.5f, true));
            const auto pct = st->progress < 0.0f ? juce::String ((double) st->bytes / (1024.0 * 1024.0), 1) + " MB"
                                                 : juce::String (juce::roundToInt (st->progress * 100.0f)) + " %";
            g.drawText (tr (Txt::downloading, pct), bar.translated (0.0f, 14.0f).withHeight (18.0f), juce::Justification::centredLeft);
        }
        else if (msg.isNotEmpty())
        {
            g.setColour (isError ? juce::Colour (0xffff8a80) : Theme::yellow());
            g.setFont (ConnectFonts::ui (13.0f, true));
            g.drawFittedText (msg, juce::Rectangle<int> (hero.getX() + 32, hero.getBottom() - 24, hero.getWidth() / 2, 18),
                              juce::Justification::centredLeft, 1, 0.9f);
        }
    }

    auto cardBg = [&g] (juce::Rectangle<int> r)
    {
        const auto f = r.toFloat();
        draw::shadow (g, f, Theme::radius, 0.8f, 5.0f);
        g.setGradientFill (juce::ColourGradient (Theme::card(), f.getTopLeft(), Theme::card().darker (0.12f), f.getBottomLeft(), false));
        g.fillRoundedRectangle (f, Theme::radius);
        g.setColour (Theme::text().withAlpha (0.06f));
        g.drawRoundedRectangle (f.reduced (0.5f), Theme::radius, 1.0f);
    };

    // release notes: a timeline
    {
        cardBg (notesCard);
        auto r = notesCard.reduced (24, 20).toFloat();
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (17.0f));
        g.drawText (tr (Txt::releaseNotes), r.removeFromTop (26.0f), juce::Justification::centredLeft);
        r.removeFromTop (16.0f);
        if (st->entry.changelog.empty())
        {
            g.setColour (Theme::faint());
            g.setFont (ConnectFonts::ui (13.5f));
            g.drawText (tr (Txt::noChangelog), r.removeFromTop (24.0f), juce::Justification::centredLeft);
        }
        const float lineX = r.getX() + 7.0f;
        float y = r.getY();
        for (size_t i = 0; i < st->entry.changelog.size(); ++i)
        {
            const auto& e = st->entry.changelog[i];
            const bool isLatest = i == 0;
            const bool isInstalled = e.version.isNotEmpty() && compareVersions (e.version, st->installed.version) == 0;
            const auto layout = notesLayout (e, r.getWidth() - 36.0f);
            const float blockH = 30.0f + layout.getHeight() + 22.0f;
            if (i + 1 < st->entry.changelog.size())
            {
                g.setColour (Theme::text().withAlpha (0.1f));
                g.fillRect (lineX - 1.0f, y + 16.0f, 2.0f, blockH - 8.0f);
            }
            const auto dot = juce::Rectangle<float> (lineX - 6.0f, y + 6.0f, 12.0f, 12.0f);
            g.setColour (isLatest ? Theme::coral() : Theme::raised().brighter (0.2f));
            g.fillEllipse (dot);
            if (isLatest)
            {
                g.setColour (Theme::coral().withAlpha (0.25f));
                g.drawEllipse (dot.expanded (3.0f), 2.0f);
            }
            const float tx = r.getX() + 30.0f;
            g.setColour (Theme::text());
            g.setFont (ConnectFonts::heading (15.5f));
            const auto vtext = "Version " + e.version;
            g.drawText (vtext, juce::Rectangle<float> (tx, y, 200.0f, 24.0f), juce::Justification::centredLeft);
            float cx = tx + juce::GlyphArrangement::getStringWidth (ConnectFonts::heading (15.5f), vtext) + 10.0f;
            if (e.date.isNotEmpty())
                cx += draw::chip (g, { cx, y + 2.0f, 0.0f, 20.0f }, e.date, juce::Colours::white.withAlpha (0.06f), Theme::dim()) + 6.0f;
            if (isLatest && st->status == Status::updateAvailable)
                cx += draw::chip (g, { cx, y + 2.0f, 0.0f, 20.0f }, tr (Txt::latestBadge), Theme::coral().withAlpha (0.18f), Theme::coral()) + 6.0f;
            if (isInstalled)
                draw::chip (g, { cx, y + 2.0f, 0.0f, 20.0f }, tr (Txt::installedCol), Theme::green().withAlpha (0.15f), Theme::green());
            // bullets
            for (int li = 0; li < layout.getNumLines(); ++li)
            {
                const auto& line = layout.getLine (li);
                if (line.stringRange.getStart() == 0 || e.notes.joinIntoString ("\n")[line.stringRange.getStart() - 1] == '\n')
                {
                    g.setColour (Theme::faint());
                    g.setFont (ConnectFonts::ui (13.5f));
                    g.drawText (bullet(), juce::Rectangle<float> (tx, y + 30.0f + line.getLineBoundsY().getStart() - 1.0f, 12.0f,
                                                                  line.getLineBoundsY().getLength()),
                                juce::Justification::centredLeft);
                }
            }
            layout.draw (g, { tx + 16.0f, y + 30.0f, r.getWidth() - 46.0f, layout.getHeight() });
            y += blockH;
        }
    }

    // information + mascot
    {
        cardBg (infoCard);
        const auto mascot = ConnectImages::mascot (st->entry.slug);
        auto r = infoCard.reduced (20, 20).toFloat();
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (17.0f));
        g.drawText (tr (Txt::infoTitle), r.removeFromTop (26.0f), juce::Justification::centredLeft);
        r.removeFromTop (8.0f);
        auto rowLine = [&g, &r] (const juce::String& label, const juce::String& value, juce::Colour valueColour)
        {
            auto line = r.removeFromTop (30.0f);
            g.setColour (Theme::text().withAlpha (0.06f));
            g.fillRect (line.getX(), line.getBottom() - 1.0f, line.getWidth(), 1.0f);
            g.setColour (Theme::dim());
            g.setFont (ConnectFonts::ui (13.0f));
            g.drawText (label, line, juce::Justification::centredLeft);
            g.setColour (valueColour);
            g.setFont (ConnectFonts::ui (13.0f, true));
            g.drawText (value, line, juce::Justification::centredRight, true);
        };
        rowLine (tr (Txt::installedLabel), st->installed.isInstalled() ? (st->installed.version.isNotEmpty() ? st->installed.version : "?") : dash(),
                 Theme::text());
        rowLine (tr (Txt::latestLabel), st->entry.version.isNotEmpty() ? st->entry.version : dash(), Theme::text());
        rowLine (tr (Txt::statusCol), statusLabel (st->status), statusPill (st->status).ink);
        juce::StringArray systems;
        if (st->entry.onMac)
            systems.add ("macOS");
        if (st->entry.onWindows)
            systems.add ("Windows");
        rowLine (tr (Txt::systemsLabel), systems.joinIntoString (" / "), Theme::text());
        rowLine (tr (Txt::copiesLabel), juce::String ((int) st->installed.copies.size()) + (st->installed.duplicates ? " (!)" : ""),
                 st->installed.duplicates ? Theme::yellow() : Theme::text());
        // the mascot fills the rest of the card
        auto art = r.withTrimmedBottom (st->installed.isInstalled() ? 48.0f : 0.0f).reduced (10.0f, 6.0f);
        if (art.getHeight() > 60.0f && mascot.isValid())
        {
            juce::ColourGradient halo (accent.withAlpha (0.25f), art.getCentreX(), art.getCentreY(), accent.withAlpha (0.0f),
                                       art.getCentreX() + art.getHeight() * 0.6f, art.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillRect (art);
            draw::imageFit (g, mascot, art);
        }
    }
}

//==============================================================================
SettingsPage::SettingsPage (Controller& c) : controller (c)
{
    languageBox.onChange = [this]
    {
        const int id = languageBox.getSelectedId();
        const juce::String value = id == 2 ? "fr" : id == 3 ? "en" : "auto";
        if (value != controller.languageSetting())
            controller.setLanguageSetting (value);
    };
    emailButton.onClick = [this] { controller.requestEmail(); };
    siteButton.setIcon (icons::globe());
    siteButton.onClick = [] { juce::URL ("https://www.lalzin.com/plugins").launchInDefaultBrowser(); };
    addAndMakeVisible (languageBox);
    addAndMakeVisible (emailButton);
    addAndMakeVisible (siteButton);
    refresh();
}

void SettingsPage::refresh()
{
    languageBox.clear (juce::dontSendNotification);
    languageBox.addItem (tr (Txt::langAuto), 1);
    languageBox.addItem (juce::String::fromUTF8 ("Fran\xc3\xa7" "ais"), 2);
    languageBox.addItem ("English", 3);
    const auto l = controller.languageSetting();
    languageBox.setSelectedId (l == "fr" ? 2 : l == "en" ? 3 : 1, juce::dontSendNotification);
    emailButton.setButtonText (controller.emailVerified() ? tr (Txt::changeEmailSetting) : tr (Txt::verifyEmail));
    emailButton.setStyle (controller.emailVerified() ? ActionButton::Style::secondary : ActionButton::Style::primary);
    siteButton.setButtonText (tr (Txt::openSite));
    repaint();
}

int SettingsPage::layoutFor (int width)
{
    const int w = juce::jmin (width, 680);
    languageCard = { 0, 0, w, 110 };
    emailCard = { 0, languageCard.getBottom() + 16, w, 110 };
    aboutCard = { 0, emailCard.getBottom() + 16, w, 150 };
    setSize (width, aboutCard.getBottom() + 16);
    return getHeight();
}

void SettingsPage::resized()
{
    languageBox.setBounds (languageCard.getRight() - 24 - 220, languageCard.getCentreY() - 17, 220, 34);
    emailButton.setBounds (emailCard.getRight() - 24 - 220, emailCard.getCentreY() - 18, 220, 36);
    siteButton.setBounds (aboutCard.getRight() - 24 - 190, aboutCard.getY() + 24, 190, 36);
}

void SettingsPage::paint (juce::Graphics& g)
{
    auto cardBg = [&g] (juce::Rectangle<int> r)
    {
        const auto f = r.toFloat();
        draw::shadow (g, f, Theme::radius, 0.8f, 5.0f);
        g.setGradientFill (juce::ColourGradient (Theme::card(), f.getTopLeft(), Theme::card().darker (0.12f), f.getBottomLeft(), false));
        g.fillRoundedRectangle (f, Theme::radius);
        g.setColour (Theme::text().withAlpha (0.06f));
        g.drawRoundedRectangle (f.reduced (0.5f), Theme::radius, 1.0f);
    };
    auto titled = [&g] (juce::Rectangle<int> r, const juce::String& title, const juce::String& text, int rightReserve)
    {
        auto t = r.reduced (24, 0).withTrimmedRight (rightReserve).toFloat();
        t = t.withSizeKeepingCentre (t.getWidth(), 46.0f);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (16.0f));
        g.drawText (title, t.removeFromTop (22.0f), juce::Justification::centredLeft);
        g.setColour (Theme::dim());
        g.setFont (ConnectFonts::ui (13.0f));
        g.drawFittedText (text, t.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    };
    cardBg (languageCard);
    titled (languageCard, tr (Txt::language), tr (Txt::langAuto), 250);
    cardBg (emailCard);
    titled (emailCard, tr (Txt::emailCardTitle),
            controller.emailVerified() ? tr (Txt::verifiedAs, controller.verifiedEmail()) : tr (Txt::notVerified), 250);
    cardBg (aboutCard);
    auto a = aboutCard.reduced (24, 24).toFloat();
    const auto suite = ConnectImages::suiteIcon();
    draw::imageFit (g, suite, a.removeFromLeft (64.0f).removeFromTop (64.0f));
    a.removeFromLeft (16.0f);
    g.setColour (Theme::text());
    g.setFont (ConnectFonts::heading (16.0f));
    g.drawText ("Groove Knobs Connect " CONNECT_VERSION_STRING, a.removeFromTop (22.0f).withTrimmedRight (210.0f), juce::Justification::centredLeft);
    g.setColour (Theme::dim());
    g.setFont (ConnectFonts::ui (13.0f));
    g.drawText ("by LALZIN " + dash() + " with groove and love", a.removeFromTop (20.0f), juce::Justification::centredLeft);
    a.removeFromTop (12.0f);
    g.setColour (Theme::faint());
    g.setFont (ConnectFonts::ui (12.5f));
    g.drawFittedText (tr (Txt::anonymousStats), a.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
}

//==============================================================================
namespace
{
    /** The welcome card's mascots, left to right (the middle one is the biggest). */
    const char* const welcomeMascots[] = { "crackle", "boogie-trio", "french-filter", "kick-lock", "ballroom" };
    constexpr int cardWidth = 460, padX = 38, mascotsH = 128;
} // namespace

WelcomeOverlay::WelcomeOverlay()
{
    for (auto* f : { &emailField, &codeField })
    {
        f->setIndents (14, 0);
        f->setJustification (juce::Justification::centredLeft);
        f->onReturnKey = [this] { submit(); };
        addAndMakeVisible (*f);
    }
    emailField.setFont (ConnectFonts::ui (16.0f));
    emailField.setInputRestrictions (254);
    codeField.setInputRestrictions (7, "0123456789 ");
    codeField.setFont (ConnectFonts::heading (26.0f).withExtraKerningFactor (0.35f));
    codeField.setJustification (juce::Justification::centred);
    newsletter.setToggleState (false, juce::dontSendNotification); // opt-in: off by default
    newsletter.setColour (juce::ToggleButton::textColourId, Theme::dim());
    newsletter.setColour (juce::ToggleButton::tickColourId, Theme::coral());
    newsletter.setColour (juce::ToggleButton::tickDisabledColourId, Theme::faint());
    newsletter.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (newsletter);
    primary.onClick = [this] { submit(); };
    later.onClick = [this]
    {
        if (onLater)
            onLater();
    };
    back.setIcon (icons::back());
    back.onClick = [this] { showEmailStep (emailField.getText()); };
    addAndMakeVisible (primary);
    addAndMakeVisible (later);
    addChildComponent (back);
    showEmailStep ({});
}

juce::Rectangle<int> WelcomeOverlay::card() const
{
    const int h = step == 1 ? 560 : 476;
    return getLocalBounds().withSizeKeepingCentre (juce::jmin (cardWidth, getWidth() - 40), juce::jmin (h, getHeight() - 40));
}

void WelcomeOverlay::retranslate()
{
    primary.setButtonText (step == 1 ? tr (Txt::sendCode) : tr (Txt::verify));
    later.setButtonText (tr (Txt::later));
    back.setButtonText (tr (Txt::changeEmail));
    newsletter.setButtonText (tr (Txt::newsletterOptIn));
    emailField.setTextToShowWhenEmpty (tr (Txt::emailLabel), Theme::faint());
    codeField.setTextToShowWhenEmpty ("000000", Theme::text().withAlpha (0.18f));
    repaint();
}

void WelcomeOverlay::showEmailStep (const juce::String& email)
{
    step = 1;
    error.clear();
    emailField.setText (email, false);
    emailField.setVisible (true);
    newsletter.setVisible (true);
    codeField.setVisible (false);
    back.setVisible (false);
    later.setVisible (true);
    setBusy (false);
    retranslate();
    resized();
    if (isShowing())
        emailField.grabKeyboardFocus();
}

void WelcomeOverlay::showCodeStep (const juce::String& email)
{
    step = 2;
    sentTo = email;
    error.clear();
    codeField.clear();
    emailField.setVisible (false);
    newsletter.setVisible (false); // its choice is kept and sent with the code
    codeField.setVisible (true);
    back.setVisible (true);
    later.setVisible (false);
    setBusy (false);
    retranslate();
    resized();
    if (isShowing())
        codeField.grabKeyboardFocus();
}

void WelcomeOverlay::setBusy (bool b)
{
    busy = b;
    primary.setEnabled (! b);
    emailField.setReadOnly (b);
    codeField.setReadOnly (b);
    newsletter.setEnabled (! b);
}

void WelcomeOverlay::setError (const juce::String& message)
{
    error = message;
    repaint();
}

void WelcomeOverlay::visibilityChanged()
{
    if (isVisible())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<WelcomeOverlay> (this)]
                                         {
                                             if (safe != nullptr && safe->isShowing())
                                                 (safe->step == 1 ? safe->emailField : safe->codeField).grabKeyboardFocus();
                                         });
}

void WelcomeOverlay::submit()
{
    if (busy)
        return;
    if (step == 1)
    {
        const auto email = emailField.getText().trim();
        if (! isPlausibleEmail (email))
            return setError (tr (Txt::badEmail));
        setError ({});
        if (onSendCode)
            onSendCode (email);
    }
    else
    {
        const auto code = normaliseCode (codeField.getText());
        if (code.isEmpty())
            return setError (tr (Txt::badCode));
        setError ({});
        if (onVerify)
            onVerify (sentTo, code, newsletter.getToggleState());
    }
}

void WelcomeOverlay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.fillAll (Theme::window());
    draw::imageCover (g, ConnectImages::banner(), b, 0.0f, 0.4f, 0.5f);
    g.setGradientFill (juce::ColourGradient (Theme::window().withAlpha (0.55f), b.getCentreX(), b.getCentreY(), Theme::window().withAlpha (0.97f),
                                             b.getCentreX(), b.getHeight() * 1.2f, true));
    g.fillAll();

    const auto c = card().toFloat();
    draw::shadow (g, c, 20.0f, 2.2f, 12.0f);
    g.setGradientFill (juce::ColourGradient (Theme::raised().withAlpha (0.98f), c.getTopLeft(), Theme::card().withAlpha (0.99f), c.getBottomLeft(), false));
    g.fillRoundedRectangle (c, 20.0f);

    // a warm stage behind the mascots
    const auto stage = c.withHeight ((float) mascotsH + 26.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (stage.getX(), stage.getY(), stage.getWidth(), stage.getHeight(), 20.0f, 20.0f, true, true, false, false);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (Theme::coral().withAlpha (0.30f), stage.getCentreX(), stage.getBottom() - 10.0f,
                                                 Theme::coral().withAlpha (0.0f), stage.getCentreX(), stage.getY() - 60.0f, true));
        g.fillRect (stage);
        g.setColour (Theme::text().withAlpha (0.06f));
        g.fillRect (stage.getX(), stage.getBottom() - 1.0f, stage.getWidth(), 1.0f);
    }
    g.setColour (Theme::text().withAlpha (0.08f));
    g.drawRoundedRectangle (c.reduced (0.5f), 20.0f, 1.0f);

    // five mascots standing on the stage, the middle one in front
    {
        const float base = stage.getBottom() - 4.0f;
        const float heights[] = { 84.0f, 104.0f, 132.0f, 104.0f, 84.0f };
        const float offsets[] = { -150.0f, -82.0f, 0.0f, 82.0f, 150.0f };
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < 5; ++i)
            {
                if ((i == 2) != (pass == 1))
                    continue; // the middle one is drawn last
                const auto img = ConnectImages::mascot (welcomeMascots[i]);
                const auto h = heights[i];
                const auto area = juce::Rectangle<float> (stage.getCentreX() + offsets[i] - h * 0.5f, base - h, h, h);
                if (img.isValid())
                    draw::imageFit (g, img, area, i == 2 ? 1.0f : 0.92f);
            }
    }

    auto r = card().reduced (padX, 0).withTrimmedTop (mascotsH + 26 + 18).toFloat();
    g.setColour (Theme::coral());
    g.setFont (ConnectFonts::ui (11.0f, true).withExtraKerningFactor (0.22f));
    g.drawText (tr (Txt::welcomeKicker).toUpperCase(), r.removeFromTop (16.0f), juce::Justification::centred);
    g.setColour (Theme::text());
    if (step == 1)
    {
        g.setFont (ConnectFonts::brand (30.0f));
        g.drawText (tr (Txt::welcomeTitle), r.removeFromTop (38.0f), juce::Justification::centred);
    }
    else
    {
        g.setFont (ConnectFonts::heading (21.0f));
        g.drawText (tr (Txt::codeLabel), r.removeFromTop (38.0f), juce::Justification::centred);
    }
    r.removeFromTop (4.0f);
    g.setColour (Theme::dim());
    g.setFont (ConnectFonts::ui (13.5f));
    g.drawFittedText (step == 1 ? tr (Txt::welcomeText) : tr (Txt::codeSent, sentTo), r.removeFromTop (54.0f).toNearestInt(),
                      juce::Justification::centredTop, 3, 1.0f);

    if (error.isNotEmpty())
    {
        g.setColour (juce::Colour (0xffff8a80));
        g.setFont (ConnectFonts::ui (13.0f, true));
        g.drawFittedText (error, errorArea, juce::Justification::centred, 2, 0.9f);
    }
    if (step == 1)
    {
        // the privacy line, under the button
        auto p = privacyArea.toFloat();
        const auto lock = p.removeFromLeft (16.0f).withSizeKeepingCentre (10.0f, 12.0f).translated (0.0f, -6.0f);
        g.setColour (Theme::faint());
        g.drawRoundedRectangle (lock.withTrimmedTop (5.0f), 2.0f, 1.2f);
        g.drawEllipse (lock.getX() + 2.0f, lock.getY(), 6.0f, 9.0f, 1.2f);
        p.removeFromLeft (4.0f);
        g.setFont (ConnectFonts::ui (12.0f));
        g.drawFittedText (tr (Txt::privacyLine), p.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }
}

void WelcomeOverlay::resized()
{
    auto r = card().reduced (padX, 0).withTrimmedTop (mascotsH + 26 + 18);
    r.removeFromTop (16 + 38 + 4 + 54 + 10);
    const auto field = r.removeFromTop (48);
    emailField.setBounds (field);
    codeField.setBounds (field.withSizeKeepingCentre (240, 56));
    errorArea = r.removeFromTop (24).reduced (0, 2);
    if (step == 1)
    {
        newsletter.setBounds (r.removeFromTop (26));
        r.removeFromTop (12);
    }
    primary.setBounds (r.removeFromTop (44));
    r.removeFromTop (12);
    if (step == 1)
    {
        privacyArea = r.removeFromTop (34);
        r.removeFromTop (6);
    }
    const auto second = r.removeFromTop (34);
    later.setBounds (second.withSizeKeepingCentre (160, 34));
    back.setBounds (second.withSizeKeepingCentre (220, 34));
}
} // namespace gkc
