#pragma once

// The pages of Connect: sidebar, card grids (my plug-ins, updates,
// discover), a plug-in's detail page, settings, and the sign-in overlay.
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
        waitingUninstall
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
    virtual bool signedIn() const = 0;
    virtual juce::String accountEmail() const = 0;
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
    virtual void requestSignIn() = 0;
    virtual void signOut() = 0;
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
    Controller& controller;
    juce::OwnedArray<NavItem> items;
    ActionButton accountButton { {}, ActionButton::Style::secondary };
    juce::HyperlinkButton siteLink;
    View current = View::myPlugins;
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
    ActionButton accountButton { {}, ActionButton::Style::secondary }, siteButton { {}, ActionButton::Style::secondary };
    juce::Rectangle<int> languageCard, accountCard, aboutCard;
};

//==============================================================================
/** Full-window sign-in: e-mail, then the 6-digit code. */
class SignInOverlay final : public juce::Component
{
public:
    SignInOverlay();

    std::function<void (const juce::String& email)> onSendCode;
    std::function<void (const juce::String& email, const juce::String& code)> onVerify;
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
    ActionButton primary { {}, ActionButton::Style::primary }, later { {}, ActionButton::Style::ghost },
        back { {}, ActionButton::Style::ghost };
};
} // namespace gkc
