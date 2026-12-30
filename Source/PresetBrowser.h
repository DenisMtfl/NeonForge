#pragma once

#include "PluginEditor.h"
#include "Presets.h"

// Preset-Browser: Suche, Kategorien, Favoriten und eigene Presets.
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    struct Entry { juce::String name, category; int factory = -1; juce::File file; };

    explicit PresetBrowser (NeonForgeProcessor& p) : proc (p)
    {
        using namespace NeonColours;
        search.setTextToShowWhenEmpty ("Search: sound or style ...", textDim);
        search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0a0b14).withAlpha (0.55f));
        search.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.16f));
        search.setColour (juce::TextEditor::focusedOutlineColourId, cyan);
        search.setColour (juce::TextEditor::textColourId, text);
        search.setFont (juce::FontOptions (15.0f));
        search.onTextChange = [this] { rebuild(); };
        search.onReturnKey = [this] { if (! shown.empty()) load (0); };
        search.onEscapeKey = [this] { if (onClose) onClose(); };
        search.setJustification (juce::Justification::centredLeft); search.setIndents (14, 0);
        addAndMakeVisible (search);

        name.setTextToShowWhenEmpty ("Name", textDim);
        for (auto c : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId, juce::TextEditor::textColourId })
            name.setColour (c, search.findColour (c));
        name.setFont (juce::FontOptions (15.0f));
        name.setInputRestrictions (40);
        name.onReturnKey = [this] { save(); };
        name.setJustification (juce::Justification::centredLeft); name.setIndents (14, 0);
        addAndMakeVisible (name);
        saveButton.onClick = [this] { save(); };
        addAndMakeVisible (saveButton);
        closeButton.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (closeButton);

        previewButton.setColour (juce::ToggleButton::tickColourId, cyan);
        previewButton.setToggleState (proc.previewOn, juce::dontSendNotification);
        previewButton.setTooltip ("Play a few notes when selecting a preset");
        previewButton.onClick = [this] { proc.setPreviewOn (previewButton.getToggleState()); };
        addAndMakeVisible (previewButton);
        cats.setModel (this); cats.setRowHeight (20);
        cats.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (cats);
        view.setViewedComponent (&grid, false);
        view.setScrollBarsShown (true, false);
        addAndMakeVisible (view);
        grid.owner = this;
        refresh();
    }
    ~PresetBrowser() override { cats.setModel (nullptr); }

    std::function<void()> onClose;

    void refresh()          // Werks-Presets, eigene Dateien und Favoriten neu einlesen
    {
        all.clear();
        const auto& ps = getFactoryPresets();
        categories = { juce::String ("All"), juce::String ("Favorites"), juce::String ("My Presets") };
        for (const auto& f : proc.userPresets()) all.push_back ({ f.getFileNameWithoutExtension(), "My Presets", -1, f });
        for (int i = 0; i < (int) ps.size(); ++i)
        {
            all.push_back ({ juce::String::fromUTF8 (ps[(size_t) i].name), ps[(size_t) i].category, i, {} });
            categories.addIfNotAlreadyThere (ps[(size_t) i].category);
        }
        favourites = proc.loadFavourites();
        cats.updateContent();
        cats.selectRow (juce::jmax (0, categories.indexOf (category)), false, true);
        rebuild();
    }

    void focusSearch() { search.grabKeyboardFocus(); }

    void clearSearch() { if (search.getText().isNotEmpty()) search.setText ({}, true); }      // sonst liefen die Pfeile unsichtbar nur durch die Treffer

    void step (int d)       // die Pfeile im Kopf laufen durch die gerade gefilterte Liste
    {
        const int n = (int) shown.size(); if (n == 0) return;
        const int at = currentIndex();
        load (at < 0 ? 0 : (at + d + n) % n);
    }

    void load (int i)
    {
        if (! juce::isPositiveAndBelow (i, (int) shown.size())) return;
        const auto e = all[(size_t) shown[(size_t) i]];
        proc.pushUndo();
        if (e.factory >= 0) proc.setCurrentProgram (e.factory);
        else                proc.loadUserPreset (e.file);
        proc.requestPreview();
        grid.repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        glass.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& ig)
        {
            const auto* parent = getParentComponent();
            NeonGlass::backdrop (ig, (float) (parent ? parent->getWidth() : getWidth()), (float) (parent ? parent->getHeight() : getHeight()),
                                 (float) getX(), (float) getY());
            NeonGlass::panel (ig, getLocalBounds().toFloat().reduced (1.0f), cyan, 24.0f, false);
        });
        g.setColour (textDim); g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String ((int) shown.size()) + " Presets", getWidth() - 200, getHeight() - 26, 184, 18, juce::Justification::centredRight);
        g.drawText (juce::String::fromUTF8 ("Star = favorite. Right-click one of your presets to update or delete it."), 176, getHeight() - 26, 560, 18, juce::Justification::centredLeft);
    }

    void resized() override
    {
        glass.invalidate();
        auto r = getLocalBounds().reduced (14, 12);
        auto top = r.removeFromTop (30);
        closeButton.setBounds (top.removeFromRight (34)); top.removeFromRight (16);
        saveButton.setBounds (top.removeFromRight (110)); top.removeFromRight (8);
        name.setBounds (top.removeFromRight (220)); top.removeFromRight (24);
        search.setBounds (top);
        r.removeFromTop (12); r.removeFromBottom (18);
        auto left = r.removeFromLeft (150);
        previewButton.setBounds (left.removeFromBottom (28)); left.removeFromBottom (8);
        cats.setBounds (left); r.removeFromLeft (12);
        view.setBounds (r);
        layoutGrid();
    }

private:
    struct Grid : public juce::Component
    {
        PresetBrowser* owner = nullptr;
        static constexpr int cols = 4, rowH = 32;
        int hover = -1;
        juce::Rectangle<int> cell (int i) const { const int w = getWidth() / cols; return { (i % cols) * w, (i / cols) * rowH, w - 6, rowH - 5 }; }
        int at (juce::Point<int> p) const
        {
            const int i = (p.y / rowH) * cols + p.x / juce::jmax (1, getWidth() / cols);
            return juce::isPositiveAndBelow (i, (int) owner->shown.size()) && cell (i).contains (p) ? i : -1;
        }
        void paint (juce::Graphics& g) override
        {
            using namespace NeonColours;
            const int cur = owner->currentIndex();
            const auto clip = g.getClipBounds();
            for (int i = 0; i < (int) owner->shown.size(); ++i)
            {
                const auto c = cell (i); if (! c.intersects (clip)) continue;
                const auto& e = owner->all[(size_t) owner->shown[(size_t) i]];
                const auto r = c.toFloat().reduced (0.5f);
                NeonGlass::pill (g, r, 6.0f, i == cur ? cyan : violet, i == cur ? 0.24f : i == hover ? 0.12f : 0.0f,
                                 i == cur ? cyan : juce::Colours::white.withAlpha (i == hover ? 0.28f : 0.12f));
                g.setColour (i == cur ? juce::Colours::white : text); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (e.name, c.withTrimmedLeft (10).withTrimmedRight (30), juce::Justification::centredLeft);
                const bool fav = owner->favourites.contains (key (e));
                if (fav || i == hover)
                {
                    juce::Path star; star.addStar ({ (float) c.getRight() - 15.0f, (float) c.getCentreY() }, 5, 3.0f, 7.0f);
                    g.setColour (fav ? magenta : textDim); if (fav) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.0f));
                }
            }
            if (owner->shown.empty()) { g.setColour (textDim); g.setFont (juce::FontOptions (14.0f)); g.drawText ("Nothing found", getLocalBounds().removeFromTop (60), juce::Justification::centred); }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = at (e.getPosition()); if (i < 0) return;
            const auto entry = owner->all[(size_t) owner->shown[(size_t) i]];
            if (e.mods.isPopupMenu()) { if (entry.factory < 0) owner->ownPresetMenu (entry); return; }
            if (e.x > cell (i).getRight() - 28) owner->toggleFavourite (entry); else owner->load (i);
        }
    };

    static juce::String key (const Entry& e) { return (e.factory >= 0 ? "W:" : "E:") + e.name; }

    int currentIndex() const
    {
        for (int i = 0; i < (int) shown.size(); ++i)
        {
            const auto& e = all[(size_t) shown[(size_t) i]];
            if (proc.userPresetName.isNotEmpty() ? (e.factory < 0 && e.name == proc.userPresetName) : e.factory == proc.getCurrentProgram()) return i;
        }
        return -1;
    }
    void toggleFavourite (const Entry& e)
    {
        const auto k = key (e);
        if (favourites.contains (k)) favourites.removeString (k); else favourites.add (k);
        proc.saveFavourites (favourites);
        rebuild();
    }
    void ownPresetMenu (const Entry& e)
    {
        juce::PopupMenu m; m.addSectionHeader (e.name); m.addItem (2, "Update with the current sound"); m.addItem (1, "Move to the trash");
        m.showMenuAsync ({}, [safe = juce::Component::SafePointer<PresetBrowser> (this), e] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1) e.file.moveToTrash(); else safe->proc.saveUserPreset (e.name);
            safe->refresh();
        });
    }
    void save()
    {
        const auto n = juce::File::createLegalFileName (name.getText().trim());
        if (n.isEmpty()) { name.grabKeyboardFocus(); return; }
        // vorhandene eigene Presets nie stillschweigend ueberschreiben
        auto unique = n; for (int i = 2; proc.userPresetFile (unique).existsAsFile(); ++i) unique = n + " " + juce::String (i);
        if (! proc.saveUserPreset (unique)) { name.setText ("Could not save", false); return; }
        name.clear(); search.clear(); category = "My Presets"; refresh();
    }
    void rebuild()
    {
        shown.clear();
        const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& e = all[(size_t) i];
            if (category == "Favorites" ? ! favourites.contains (key (e)) : category != "All" && e.category != category) continue;
            const auto hay = (e.name + " " + e.category).toLowerCase();
            bool hit = true; for (auto& w : words) hit = hit && hay.contains (w);
            if (hit) shown.push_back (i);
        }
        layoutGrid(); grid.repaint(); repaint();
    }
    void layoutGrid()
    {
        const int rows = ((int) shown.size() + Grid::cols - 1) / Grid::cols;
        grid.setSize (juce::jmax (100, view.getWidth() - 12), juce::jmax (60, rows * Grid::rowH));
    }

    int getNumRows() override { return categories.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        using namespace NeonColours;
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h - 4.0f);
        if (selected) NeonGlass::pill (g, r, 0.0f, magenta, 0.30f, magenta);
        g.setColour (selected ? juce::Colours::white : row < 3 ? cyan : text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (categories[row], r.withTrimmedLeft (10.0f), juce::Justification::centredLeft);
    }
    void selectedRowsChanged (int row) override { if (row >= 0) { category = categories[row]; rebuild(); view.setViewPosition (0, 0); } }

    NeonForgeProcessor& proc;
    NeonGlass::Cache glass;
    std::vector<Entry> all;
    std::vector<int> shown;
    juce::StringArray categories, favourites;
    juce::String category { "All" };
    juce::TextEditor search, name;
    juce::TextButton saveButton { "SAVE" }, closeButton { "X" };
    juce::ToggleButton previewButton { "PREVIEW" };
    juce::ListBox cats;
    Grid grid;
    juce::Viewport view;
};
