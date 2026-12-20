#pragma once
// NineHandsMenu.h : menus clic droit NINE HANDS | DSP, design d'Octopus (MenuStyle.h v1.17).
// Recree pour Hush d'apres la skill menus-nine-hands-dsp (copie autonome, sans dependance).
// Fond #13171d arrondi (10), bord #262c36, lignes de 32 px, Poppins, icone fine devant chaque commande,
// survol #1c222b + icone bleue #4fc3f7, coche bleue pour l'element actif, chevron des sous-menus, en-tete teinte.
#include <juce_gui_basics/juce_gui_basics.h>

namespace NineHandsMenu
{
struct Fonts { juce::Typeface::Ptr regular, medium, bold; };

inline juce::Font font (const juce::Typeface::Ptr& tf, float h)
{
    // meme mesure que les menus d'Octopus : hauteur de police (et non taille en points)
    juce::FontOptions o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    return juce::Font (o.withHeight (h));
}

const juce::Colour bg (0xff13171d), border (0xff262c36), sep (0xff20252e), hover (0xff1c222b),
                   text (0xffeef1f5), section (0xff8d96a4), dim (0xff5b6370), blue (0xff4fc3f7), chevron (0xff6f7884);

enum Icon { icoNone, icoSave, icoLoad, icoClear, icoMidi, icoSwitch, icoSize, icoPreset, icoUser, icoGate,
            icoSettings, icoGlow, icoInfo, icoPedal, icoKnob, icoFoot };

// ---- icones fines (grille 16), dessinees dans r
inline void drawIcon (juce::Graphics& g, Icon ic, juce::Rectangle<float> r, juce::Colour c, float stroke = 1.1f)
{
    const float s = r.getWidth() / 16.0f;
    auto P = [&] (float x, float y) { return juce::Point<float> (r.getX() + x * s, r.getY() + y * s); };
    juce::Path p;
    auto line = [&] (float x0, float y0, float x1, float y1) { p.startNewSubPath (P (x0, y0)); p.lineTo (P (x1, y1)); };
    auto circ = [&] (float cx, float cy, float rr) { p.addEllipse (P (cx - rr, cy - rr).x, P (cx - rr, cy - rr).y, 2 * rr * s, 2 * rr * s); };
    auto rect = [&] (float x, float y, float w, float h, float rad) { p.addRoundedRectangle (P (x, y).x, P (x, y).y, w * s, h * s, rad * s); };
    switch (ic)
    {
        case icoSave:     rect (2, 2, 12, 12, 1.8f); rect (5, 2, 6, 4, 0.6f); rect (4.5f, 9, 7, 5, 0.6f); break;
        case icoLoad:     line (8, 2, 8, 10); line (5, 7, 8, 10); line (11, 7, 8, 10); line (2.5f, 11, 2.5f, 14); line (2.5f, 14, 13.5f, 14); line (13.5f, 14, 13.5f, 11); break;
        case icoClear:    circ (8, 8, 6); line (5.5f, 5.5f, 10.5f, 10.5f); line (10.5f, 5.5f, 5.5f, 10.5f); break;
        case icoMidi:     circ (8, 8, 6); for (int i = 0; i < 5; ++i) { const float a = juce::MathConstants<float>::pi * (1.0f + i * 0.25f); circ (8 + 3.6f * std::cos (a), 8 + 3.6f * std::sin (a), 0.55f); } break;
        case icoSwitch:   rect (2, 5, 12, 6, 3); circ (11, 8, 1.8f); break;
        case icoSize:     line (3, 13, 13, 3); line (9, 3, 13, 3); line (13, 3, 13, 7); line (3, 9, 3, 13); line (3, 13, 7, 13); break;
        case icoPreset:   rect (3, 2, 10, 12, 1.5f); line (5.5f, 6, 10.5f, 6); line (5.5f, 8.5f, 10.5f, 8.5f); line (5.5f, 11, 8.5f, 11); break;
        case icoUser:     circ (8, 5.5f, 2.8f); p.startNewSubPath (P (2.5f, 14)); p.quadraticTo (P (8, 7.5f), P (13.5f, 14)); break;
        case icoGate:     line (2, 12, 5, 12); line (5, 12, 5, 4); line (5, 4, 11, 4); line (11, 4, 11, 12); line (11, 12, 14, 12); break;
        case icoSettings: circ (8, 8, 2.4f); circ (8, 8, 5.2f); for (int i = 0; i < 8; ++i) { const float a = juce::MathConstants<float>::twoPi * i / 8.0f; line (8 + 5.2f * std::cos (a), 8 + 5.2f * std::sin (a), 8 + 6.8f * std::cos (a), 8 + 6.8f * std::sin (a)); } break;
        case icoGlow:     circ (8, 8, 3); for (int i = 0; i < 8; ++i) { const float a = juce::MathConstants<float>::twoPi * i / 8.0f; line (8 + 4.8f * std::cos (a), 8 + 4.8f * std::sin (a), 8 + 6.6f * std::cos (a), 8 + 6.6f * std::sin (a)); } break;
        case icoInfo:     circ (8, 8, 6); line (8, 7, 8, 11.5f); circ (8, 4.8f, 0.4f); break;
        case icoPedal:    rect (3.5f, 1.5f, 9, 13, 1.8f); circ (8, 5.5f, 1.7f); circ (8, 11, 1.4f); break;
        case icoKnob:     circ (8, 8, 5.8f); line (8, 8, 8, 2.8f); break;
        case icoFoot:     circ (8, 8, 5.8f); circ (8, 8, 3.2f); break;
        default: return;
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (stroke * juce::jmax (1.0f, s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawCheck (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const float s = r.getWidth() / 16.0f;
    juce::Path p;
    p.startNewSubPath (r.getX() + 3.0f * s, r.getY() + 8.5f * s);
    p.lineTo (r.getX() + 6.5f * s, r.getY() + 12.0f * s);
    p.lineTo (r.getX() + 13.0f * s, r.getY() + 4.5f * s);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.9f * juce::jmax (1.0f, s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// icone choisie d'apres le texte de la commande
inline Icon iconFor (const juce::String& t)
{
    const auto s = t.toLowerCase();
    if (s.contains ("glow") || s.contains ("halo")) return icoGlow;
    if (s.startsWith ("hush") || s.contains (" v1.") || s.contains ("version")) return icoInfo;
    if (s.contains ("save")) return icoSave;
    if (s.startsWith ("factory")) return icoPreset;
    if (s.contains ("load") || s.contains ("open")) return icoLoad;
    if (s.contains ("clear") || s.contains ("cancel") || s.contains ("reset") || s.contains ("forget")) return icoClear;
    if (s.contains ("latching") || s.contains ("momentary")) return icoSwitch;
    if (s.contains ("midi") || s.contains ("learn") || s.contains ("program")) return icoMidi;
    if (s.contains ("size")) return icoSize;
    if (s.contains ("user")) return icoUser;
    if (s.contains ("preset") || s.contains ("factory")) return icoPreset;
    if (s.contains ("gate")) return icoGate;
    if (s.contains ("settings") || s.contains ("invert") || s.contains ("expression")) return icoSettings;
    return icoPreset;
}

// ---- LookAndFeel des menus
struct MenuLnf : public juce::LookAndFeel_V4
{
    Fonts f;
    float textScale = 1.0f;

    MenuLnf()
    {
        // couleur non opaque : la fenetre du menu devient transparente, les coins arrondis restent propres
        setColour (juce::PopupMenu::backgroundColourId, bg.withAlpha (0.99f));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, hover);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::PopupMenu::headerTextColourId, section);
    }

    juce::Font getPopupMenuFont() override { return font (f.medium, 15.0f * textScale); }
    int getPopupMenuBorderSize() override { return 7; }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (juce::Colours::transparentBlack);
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (bg);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
    }

    void getIdealPopupMenuItemSize (const juce::String& t, bool isSeparator, int, int& w, int& h) override
    {
        if (isSeparator) { w = 60; h = 11; return; }
        h = juce::roundToInt (32.0f * textScale);
        juce::GlyphArrangement ga;
        ga.addLineOfText (font (f.medium, 15.0f * textScale), t, 0.0f, 0.0f);
        w = juce::roundToInt (juce::jmax (220.0f, ga.getBoundingBox (0, -1, true).getWidth() + 86.0f) * textScale);
    }

    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        auto fnt = font (f.bold, 11.5f * textScale);
        fnt = fnt.withExtraKerningFactor (0.12f);
        g.setFont (fnt);
        g.setColour (section);
        g.drawFittedText (name.toUpperCase(), area.reduced (juce::roundToInt (14 * textScale), 0).withTrimmedTop (4),
                          juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& t,
                            const juce::String&, const juce::Drawable* icon, const juce::Colour*) override
    {
        if (isSeparator)
        {
            g.setColour (sep);
            g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
            return;
        }
        auto r = area.toFloat().reduced (2.0f, 1.0f);
        const bool hot = isHighlighted && isActive;
        if (hot)
        {
            g.setColour (hover);
            g.fillRoundedRectangle (r, 7.0f);
        }
        const float is = 16.0f * textScale;
        auto ir = juce::Rectangle<float> (r.getX() + 12.0f * textScale, r.getCentreY() - is * 0.5f, is, is);
        Icon ic = iconFor (t);
        if (icon != nullptr && icon->getName().startsWith ("ico:")) ic = (Icon) icon->getName().substring (4).getIntValue();
        if (isTicked) drawCheck (g, ir, blue);
        else drawIcon (g, ic, ir, ! isActive ? dim : (hot ? blue : juce::Colour (0xffaab2bf)));

        g.setFont (font (f.medium, 15.0f * textScale));
        g.setColour (! isActive ? dim : (hot ? juce::Colours::white : text));
        g.drawFittedText (t, r.withTrimmedLeft (40.0f * textScale).withTrimmedRight (26.0f * textScale).toNearestInt(),
                          juce::Justification::centredLeft, 1);
        if (hasSubMenu)
        {
            juce::Path c;
            const float x = r.getRight() - 14.0f * textScale, y = r.getCentreY(), k = textScale;
            c.startNewSubPath (x - 2.5f * k, y - 4.5f * k);
            c.lineTo (x + 2.0f * k, y);
            c.lineTo (x - 2.5f * k, y + 4.5f * k);
            g.setColour (chevron);
            g.strokePath (c, juce::PathStrokeType (1.6f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
};

// ---- en-tete : pastille teintee 30 px + icone, titre Bold 15,5, sous-titre Regular 12,5
struct Header : public juce::PopupMenu::CustomComponent
{
    Header (const Fonts& fonts, Icon ic, juce::Colour accent, juce::String title, juce::String subtitle, float scale)
        : juce::PopupMenu::CustomComponent (false), f (fonts), icon (ic), tint (accent),
          t (std::move (title)), st (std::move (subtitle)), k (scale) {}

    void getIdealSize (int& w, int& h) override
    {
        juce::GlyphArrangement a, b;
        a.addLineOfText (font (f.bold, 15.5f * k), t, 0, 0);
        b.addLineOfText (font (f.regular, 12.5f * k), st, 0, 0);
        w = juce::roundToInt (juce::jmax (a.getBoundingBox (0, -1, true).getWidth(), b.getBoundingBox (0, -1, true).getWidth()) + 70.0f * k);
        h = juce::roundToInt (52.0f * k);
    }

    void paint (juce::Graphics& g) override
    {
        const float pill = 30.0f * k;
        auto pr = juce::Rectangle<float> (12.0f * k, (getHeight() - pill) * 0.5f, pill, pill);
        g.setColour (tint.withAlpha (0.28f));                 // pastille teintee + contour de la couleur de la pedale
        g.fillRoundedRectangle (pr, 7.0f * k);
        g.setColour (tint);
        g.drawRoundedRectangle (pr.reduced (0.75f), 7.0f * k, 1.3f * k);
        drawIcon (g, icon, pr.withSizeKeepingCentre (16.0f * k, 16.0f * k), tint, 1.3f);
        const float x = pr.getRight() + 12.0f * k;
        g.setColour (text);
        g.setFont (font (f.bold, 15.5f * k));
        g.drawText (t, juce::Rectangle<float> (x, getHeight() * 0.5f - 19.0f * k, getWidth() - x, 20.0f * k), juce::Justification::bottomLeft);
        g.setColour (section);
        g.setFont (font (f.regular, 12.5f * k));
        g.drawText (st, juce::Rectangle<float> (x, getHeight() * 0.5f + 1.0f * k, getWidth() - x, 18.0f * k), juce::Justification::topLeft);
    }

    Fonts f; Icon icon; juce::Colour tint; juce::String t, st; float k;
};

// commande avec une icone imposee (ex. glow sur « 25 % », switch sur « Learn: Bypass »)
inline void addItem (juce::PopupMenu& m, int id, const juce::String& t, bool enabled, bool ticked, Icon ic)
{
    juce::PopupMenu::Item it (t);
    it.itemID = id; it.isEnabled = enabled; it.isTicked = ticked;
    auto d = std::make_unique<juce::DrawableRectangle>();
    d->setName ("ico:" + juce::String ((int) ic));
    it.image = std::move (d);
    m.addItem (std::move (it));
}

inline void addHeader (juce::PopupMenu& m, const Fonts& f, Icon ic, juce::Colour accent,
                       const juce::String& title, const juce::String& subtitle, float scale = 1.0f)
{
    m.addCustomItem (-1, std::make_unique<Header> (f, ic, accent, title, subtitle, scale), nullptr, title);
    m.addSeparator();
}
} // namespace NineHandsMenu
