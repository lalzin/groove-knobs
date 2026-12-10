#pragma once

// The pages of Connect: sidebar, card grids (my plug-ins, updates,
// discover), a plug-in's detail page, settings, and the one-time e-mail
// verification (welcome overlay).
// They only draw and forward clicks; MainComponent (the Controller) owns the
// state and does the work.

#include "ConnectCore.h"
#include "ConnectStrings.h"
#include "Theme.h"

namespace gkc
{
/** One catalog plug-in and what Connect knows about it. */
struct RowState
{
    enum class Phase
    {
        idle,
        downloading,
        waitingInstaller,
        waitingUninstall,
        installing // transparent install (macOS): unzip, checks, swap
    };

    PluginEntry entry;
    InstalledInfo installed;
    Status status = Status::notInstalled;
    Phase phase = Phase::idle;
    float progress = 0.0f; // < 0: size unknown
    juce::int64 bytes = 0;
    juce::String message;
    bool messageIsError = false;
    float highlight = 0.0f; // 1 -> 0 after "--plugin <slug>"
};

enum class View
{
    myPlugins,
    updates,
    discover,
    settings,
    detail
};

class Controller
{
public:
    virtual ~Controller() = default;
    virtual const std::vector<std::unique_ptr<RowState>>& rowStates() const = 0;
    virtual Os system() const = 0;
    /** The e-mail was verified once (a download token is stored). */
    virtual bool emailVerified() const = 0;
    virtual juce::String verifiedEmail() const = 0;
    virtual juce::String languageSetting() const = 0;
    virtual int updateCount() const = 0;
    virtual double animationTime() const = 0;

    virtual void navigate (View v) = 0;
    virtual void openDetail (const juce::String& slug) = 0;
    virtual void primaryAction (const juce::String& slug) = 0;
    virtual void cancelDownload (const juce::String& slug) = 0;
    virtual void showRowMenu (const juce::String& slug, juce::Component* target) = 0;
    virtual void confirmUninstall (const juce::String& slug) = 0;
    virtual void openPage (const juce::String& slug) = 0;
    virtual void revealFiles (const juce::String& slug) = 0;
    virtual void updateAll() = 0;
    /** Shows the e-mail verification (first time, or to change the address). */
    virtual void requestEmail() = 0;
    virtual void setLanguageSetting (const juce::String& setting) = 0;
};

/** "Mettre a jour", "Installer"... for a row's main button (empty = none). */
juce::String primaryLabel (const RowState& st);
juce::String statusLabel (Status s);

//==============================================================================
class Sidebar final : public juce::Component
{
public:
    explicit Sidebar (Controller& c);
    ~Sidebar() override;
    void setCurrent (View v);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int width = 232;

private:
    class NavItem;
    juce::Rectangle<float> statusCard() const;
    void mouseUp (const juce::MouseEvent&) override;

    Controller& controller;
    juce::OwnedArray<NavItem> items;
    /** The status card: "Update all", "Discover" or "Open lalzin.com". */
    ActionButton statusButton { {}, ActionButton::Style::secondary };
    juce::HyperlinkButton siteLink;
    View current = View::myPlugins;
    int updates = 0, installed = 0, discover = 0;
    juce::String statusSlug; // the mascot shown on the card
};

//==============================================================================
/** A plug-in card: mascot art, name, tagline, versions, status, action. */
class PluginCard final : public juce::Component, private juce::Timer
{
public:
    PluginCard (Controller& c, RowState& s);
    void refresh();
    RowState& state() { return st; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int preferredHeight = 312, minWidth = 220, margin = 8;

private:
    void timerCallback() override;
    juce::Rectangle<float> body() const;

    Controller& controller;
    RowState& st;
    ActionButton action;
    IconButton menu { icons::dots() }, cancel { icons::close() };
    float lift = 0.0f;
};

//==============================================================================
/** A grid of cards (my plug-ins, updates, discover), with the updates
    banner and the empty state. Sized by layoutFor (width). */
class GridPage final : public juce::Component
{
public:
    GridPage (Controller& c, View which);
    /** Recreates the cards (the set of plug-ins changed). */
    void rebuild();
    /** Re-reads the states (texts, progress). */
    void refresh();
    int layoutFor (int width);
    PluginCard* cardFor (const juce::String& slug);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    bool shows (const RowState& st) const;

    Controller& controller;
    View view;
    juce::OwnedArray<PluginCard> cards;
    juce::StringArray slugs;
    ActionButton bannerButton { {}, ActionButton::Style::primary }, emptyButton { {}, ActionButton::Style::secondary };
    juce::Rectangle<int> bannerArea, emptyArea;
};

//==============================================================================
class DetailPage final : public juce::Component, private juce::Timer
{
public:
    explicit DetailPage (Controller& c);
    void show (const juce::String& slug);
    const juce::String& slug() const { return current; }
    void refresh();
    int layoutFor (int width);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    const RowState* state() const;
    juce::TextLayout notesLayout (const ChangelogEntry& e, float width) const;
    int timelineHeight (float width) const;

    Controller& controller;
    juce::String current;
    ActionButton backButton { {}, ActionButton::Style::ghost }, action { {}, ActionButton::Style::primary },
        cancel { {}, ActionButton::Style::secondary }, pageButton { {}, ActionButton::Style::secondary },
        uninstallButton { {}, ActionButton::Style::danger };
    IconButton revealButton { icons::folder() };
    juce::Rectangle<int> hero, notesCard, infoCard;
};

//==============================================================================
class SettingsPage final : public juce::Component
{
public:
    explicit SettingsPage (Controller& c);
    void refresh();
    int layoutFor (int width);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Controller& controller;
    juce::ComboBox languageBox;
    ActionButton emailButton { {}, ActionButton::Style::secondary }, siteButton { {}, ActionButton::Style::secondary };
    juce::Rectangle<int> languageCard, emailCard, aboutCard;
};

//==============================================================================
/** The one-time e-mail verification, shown as a welcome card over the
    window: the mascots, the e-mail and a newsletter opt-in (off by
    default), then the 6-digit code. No account: once verified, never
    asked again (unless the token is refused or the user changes address). */
class WelcomeOverlay final : public juce::Component
{
public:
    WelcomeOverlay();

    std::function<void (const juce::String& email)> onSendCode;
    std::function<void (const juce::String& email, const juce::String& code, bool newsletter)> onVerify;
    std::function<void()> onLater;

    void showEmailStep (const juce::String& email);
    void showCodeStep (const juce::String& email);
    void setBusy (bool busy);
    void setError (const juce::String& message);
    void retranslate();

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override {}

private:
    void submit();
    juce::Rectangle<int> card() const;

    int step = 1;
    bool busy = false;
    juce::String sentTo, error;
    juce::TextEditor emailField, codeField;
    juce::ToggleButton newsletter;
    ActionButton primary { {}, ActionButton::Style::primary }, later { {}, ActionButton::Style::ghost },
        back { {}, ActionButton::Style::ghost };
    juce::Rectangle<int> errorArea, privacyArea;
};
} // namespace gkc
