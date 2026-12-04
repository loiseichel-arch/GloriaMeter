#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Views.h"
#include "../PluginProcessor.h"

// The three meter windows (Dials, Plasma, Phase). They belong to the
// processor: closing the plugin window leaves them open. Each one is moved and
// resized on its own; its content keeps its proportions. Their place, size
// and whether they are open are saved in the session (properties of the
// plugin state, under "windows").
class WindowManager : private juce::Timer
{
public:
    enum Kind { dials = 0, plasma, phase };
    static constexpr int numKinds = 3;

    explicit WindowManager (GloriaMeterProcessor& p) : proc (p) { startTimerHz (2); }
    ~WindowManager() override { stopTimer(); for (auto& w : wins) w.reset(); }

    static juce::String kindName (int k) { return k == dials ? "Dials" : k == plasma ? "Plasma" : "Phase"; }

    bool isOpen (int k) const { return wins[(size_t) k] != nullptr && wins[(size_t) k]->isVisible(); }

    void setOpen (int k, bool open)
    {
        if (open == isOpen (k)) { if (open) wins[(size_t) k]->toFront (true); return; }
        if (open)
        {
            if (wins[(size_t) k] == nullptr)
                wins[(size_t) k] = std::make_unique<MeterWindow> (*this, k);
            auto& w = *wins[(size_t) k];
            w.setBounds (savedBounds (k));
            w.setAlwaysOnTop (onTop());
            w.setVisible (true);
            w.toFront (true);
        }
        else if (wins[(size_t) k] != nullptr)
            wins[(size_t) k]->setVisible (false);
        state().setProperty (openKey (k), open, nullptr);
        listeners.call ([] (Listener& l) { l.windowsChanged(); });
    }

    bool onTop() const { return (bool) state().getProperty ("onTop", true); }
    void setOnTop (bool b)
    {
        state().setProperty ("onTop", b, nullptr);
        for (auto& w : wins) if (w != nullptr) w->setAlwaysOnTop (b);
        listeners.call ([] (Listener& l) { l.windowsChanged(); });
    }

    // Opens the windows that were open when the session was saved (called
    // when the plugin window opens, and when a session is loaded).
    void restoreFromState()
    {
        const bool any = state().hasProperty (openKey (dials));
        for (int k = 0; k < numKinds; ++k)
        {
            const bool open = any ? (bool) state().getProperty (openKey (k)) : (k != phase);   // first time: Dials and Plasma
            if (wins[(size_t) k] != nullptr && open) wins[(size_t) k]->setBounds (savedBounds (k));
            setOpen (k, open);
        }
    }

    struct Listener { virtual ~Listener() = default; virtual void windowsChanged() = 0; };
    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

private:
    class MeterWindow : public juce::DocumentWindow
    {
    public:
        MeterWindow (WindowManager& m, int k)
            : DocumentWindow ("GloriaMeter", juce::Colour (0xff0B0704), DocumentWindow::closeButton, true),
              owner (m), kind (k)
        {
            setUsingNativeTitleBar (true);
            std::unique_ptr<ScaledView> view;
            if (k == dials)       view = std::make_unique<DialsView>  (m.proc);
            else if (k == plasma) view = std::make_unique<PlasmaView> (m.proc);
            else                  view = std::make_unique<PhaseView>  (m.proc);
            const float bw = view->baseWidth(), bh = view->baseHeight();
            view->setSize ((int) bw, (int) bh);
            setContentOwned (view.release(), true);
            setResizable (true, true);
            if (k == plasma)
            {
                // free shape: tall and thin on the side of a screen, or short and wide
                setResizeLimits (110, 200, 8000, 8000);
            }
            else
            {
                setResizeLimits ((int) (bw * minScale (k)), (int) (bh * minScale (k)), 8000, 8000);
                if (auto* c = getConstrainer())
                    c->setFixedAspectRatio ((double) bw / (double) bh);
            }
            updateTitle();
        }

        void closeButtonPressed() override { owner.setOpen (kind, false); }

        void moved() override   { DocumentWindow::moved();   owner.remember (kind, getBounds()); }
        void resized() override { DocumentWindow::resized(); if (isVisible()) owner.remember (kind, getBounds()); }

        void updateTitle()
        {
            const auto t = owner.proc.trackName();
            setName ((t.isNotEmpty() ? t + " - " : juce::String()) + "GloriaMeter " + kindName (kind));
        }

    private:
        static float minScale (int k) { return k == dials ? 0.35f : 0.5f; }
        WindowManager& owner;
        int kind;
    };

    juce::ValueTree state() const { return proc.apvts.state.getOrCreateChildWithName ("windows", nullptr); }
    static juce::Identifier openKey (int k)   { return kindName (k).toLowerCase() + "Open"; }
    static juce::Identifier boundsKey (int k) { return kindName (k).toLowerCase() + "Bounds"; }

    void remember (int k, juce::Rectangle<int> b)
    {
        if (b.getWidth() > 50 && b.getHeight() > 50)
            state().setProperty (boundsKey (k), b.toString(), nullptr);
    }

    juce::Rectangle<int> savedBounds (int k) const
    {
        auto b = juce::Rectangle<int>::fromString (state().getProperty (boundsKey (k)).toString());
        const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1440, 900);
        if (b.getWidth() < 50 || b.getHeight() < 50)
        {
            // first opening: Dials on top, Plasma on its right, Phase below Plasma
            if (k == dials)       b = { area.getX() + 60, area.getY() + 60, 820, 245 };
            else if (k == plasma) b = { area.getX() + 900, area.getY() + 60, 200, 520 };
            else                  b = { area.getX() + 1200, area.getY() + 60, 300, 375 };
        }
        // never lost off-screen (a screen was unplugged since)
        bool visible = false;
        for (auto& d : juce::Desktop::getInstance().getDisplays().displays)
            if (d.userArea.intersects (b.withHeight (40))) visible = true;
        if (! visible) b.setPosition (area.getX() + 60, area.getY() + 60);
        return b;
    }

    void timerCallback() override
    {
        for (auto& w : wins) if (w != nullptr) w->updateTitle();   // track name may change
    }

    GloriaMeterProcessor& proc;
    std::array<std::unique_ptr<MeterWindow>, numKinds> wins;
    juce::ListenerList<Listener> listeners;
};
