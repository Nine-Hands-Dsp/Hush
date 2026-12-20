// HushTool : verification hors DAW.
//   HushTool render <dossier>  -> captures PNG de l'interface (60 % et 100 %, LED, Learn)
//   HushTool dsp <dossier>     -> test du debruiteur sur bruit de fond + guitare simulee (WAV + mesures)
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"
#include "../PluginEditor.h"

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static void savePng (juce::Component& c, const juce::File& f, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("  %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

static int render (const juce::File& dir)
{
    dir.createDirectory();
    HushAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    ed->setSize (338, 493);
    pump (400);
    savePng (*ed, dir.getChildFile ("hush_60.png"), 2.0f);
    // Learn en cours : anneau + LED
    proc.param (HushAudioProcessor::pLearn)->setValueNotifyingHost (1.0f);
    juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer mb;
    for (int i = 0; i < 60; ++i) { buf.clear(); proc.processBlock (buf, mb); }
    pump (400);
    savePng (*ed, dir.getChildFile ("hush_learning.png"), 2.0f);
    ed->setSize (656, 958);
    pump (400);
    savePng (*ed, dir.getChildFile ("hush_100.png"), 1.0f);
    return 0;
}

// captures pleine resolution (1235 x 1800) pour la notice
static int shots (const juce::File& dir)
{
    dir.createDirectory();
    HushAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    ed->setSize (1235, 1800);
    pump (3500);                         // cache reconstruit, ligne d'etat retombee
    savePng (*ed, dir.getChildFile ("shot_main.png"), 1.0f);
    proc.param (HushAudioProcessor::pLearn)->setValueNotifyingHost (1.0f);
    juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer mb;
    for (int i = 0; i < 90; ++i) { buf.clear(); proc.processBlock (buf, mb); }
    pump (500);
    savePng (*ed, dir.getChildFile ("shot_learn.png"), 1.0f);
    // statut d'un potard
    for (int i = 0; i < 400; ++i) { buf.clear(); proc.processBlock (buf, mb); }
    pump (3500);
    proc.param (HushAudioProcessor::pReduction)->setValueNotifyingHost (0.72f);
    pump (600);
    savePng (*ed, dir.getChildFile ("shot_status.png"), 1.0f);
    proc.param (HushAudioProcessor::pOn)->setValueNotifyingHost (0.0f);
    pump (3500);
    savePng (*ed, dir.getChildFile ("shot_bypass.png"), 1.0f);
    return 0;
}

// test du menu clic droit : clic droit simule sur le fond, puis capture de la fenetre du menu
static int menuTest (const juce::File& dir)
{
    dir.createDirectory();
    HushAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (656, 958);
    ed->setVisible (true);
    pump (500);
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    const juce::Point<float> pos (330.0f, 560.0f);
    juce::MouseEvent e (src, pos, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier), 1.0f, 0, 0, 0, 0,
                        ed.get(), ed.get(), juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), 1, false);
    ed->mouseDown (e);
    pump (600);
    int n = 0;
    for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
        if (auto* c = juce::Desktop::getInstance().getComponent (i); c != ed.get())
        {
            ++n;
            savePng (*c, dir.getChildFile ("menu_" + juce::String (n) + ".png"), 2.0f);
        }
    std::printf ("fenetres de menu : %d, menu actif : %s\n", n, juce::PopupMenu::dismissAllActiveMenus() ? "oui" : "non");
    ed->removeFromDesktop();
    return 0;
}

// verification du menu clic droit : ouvre le menu comme un clic droit sur la facade
static int menu (const juce::File& dir)
{
    dir.createDirectory();
    HushAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (338, 493);
    ed->setVisible (true);
    pump (500);
    const int before = juce::Desktop::getInstance().getNumComponents();
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    juce::MouseEvent e (src, { 100.0f, 300.0f }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier), 1.0f, 0, 0, 0, 0,
                        ed.get(), ed.get(), juce::Time::getCurrentTime(), { 100.0f, 300.0f }, juce::Time::getCurrentTime(), 1, false);
    ed->mouseDown (e);
    pump (600);
    const int after = juce::Desktop::getInstance().getNumComponents();
    savePng (*ed, dir.getChildFile ("hush_menu.png"), 2.0f);
    std::printf ("fenetres : avant %d, apres %d, menu actif : %s\n", before, after,
                 juce::PopupMenu::dismissAllActiveMenus() ? "oui" : "non");
    return 0;
}

// dessin hors ecran d'un menu avec le MenuLnf du plugin (controle avant livraison)
static juce::Image drawMenu (const juce::PopupMenu& menu, NineHandsMenu::MenuLnf& lnf, float scale = 2.0f)
{
    struct Row { const juce::PopupMenu::Item* it; int h; };
    std::vector<Row> rows;
    int width = 200;
    for (juce::PopupMenu::MenuItemIterator i (menu); i.next();)
    {
        auto& it = i.getItem();
        int w = 0, h = 0;
        if (it.customComponent != nullptr) it.customComponent->getIdealSize (w, h);
        else if (it.isSectionHeader) { w = 120; h = 24; }
        else lnf.getIdealPopupMenuItemSize (it.text, it.isSeparator, 32, w, h);
        width = juce::jmax (width, w);
        rows.push_back ({ &it, h });
    }
    int height = 0; for (auto& r : rows) height += r.h;
    const int border = lnf.getPopupMenuBorderSize();
    const int W = width + 2 * border, H = height + 2 * border;
    juce::Image img (juce::Image::ARGB, juce::roundToInt (W * scale), juce::roundToInt (H * scale), true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (scale));
    lnf.drawPopupMenuBackground (g, W, H);
    int y = border; bool first = true;
    for (auto& r : rows)
    {
        auto& it = *r.it;
        juce::Rectangle<int> area (border, y, width, r.h);
        if (it.customComponent != nullptr)
        {
            it.customComponent->setSize (width, r.h);
            juce::Graphics::ScopedSaveState ss (g);
            g.setOrigin (area.getPosition());
            it.customComponent->paint (g);
        }
        else if (it.isSectionHeader) lnf.drawPopupMenuSectionHeader (g, area, it.text);
        else lnf.drawPopupMenuItem (g, area, it.isSeparator, it.isEnabled, false, it.isTicked, it.subMenu != nullptr,
                                    it.text, {}, it.image.get(), nullptr);
        y += r.h; first = false;
    }
    juce::ignoreUnused (first);
    return img;
}

static void saveImg (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("  %s\n", f.getFullPathName().toRawUTF8());
}

static int menus (const juce::File& dir)
{
    dir.createDirectory();
    HushAudioProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> base (proc.createEditor());
    auto* ed = dynamic_cast<HushAudioProcessorEditor*> (base.get());
    auto& lnf = ed->menuLnf;
    auto main = ed->buildContextMenu (-1);
    saveImg (drawMenu (main, lnf), dir.getChildFile ("menu_main.png"));
    for (juce::PopupMenu::MenuItemIterator i (main); i.next();)
        if (auto* sub = i.getItem().subMenu.get())
            saveImg (drawMenu (*sub, lnf), dir.getChildFile ("menu_" + i.getItem().text.replaceCharacter (' ', '_') + ".png"));
    saveImg (drawMenu (ed->buildContextMenu (HushAudioProcessor::pReduction), lnf), dir.getChildFile ("menu_knob.png"));
    return 0;
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, (unsigned) b.getNumChannels(), 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static double rmsDb (const juce::AudioBuffer<float>& b, int start, int len)
{
    double s = 0.0;
    for (int i = start; i < start + len; ++i) s += (double) b.getSample (0, i) * b.getSample (0, i);
    return 10.0 * std::log10 (s / juce::jmax (1, len) + 1e-20);
}

static int dsp (const juce::File& dir)
{
    dir.createDirectory();
    const double sr = 48000.0; const int bs = 256;
    const int total = (int) (sr * 8.0);
    juce::AudioBuffer<float> in (1, total);
    juce::Random rng (42);
    // bruit de fond : souffle (-50 dBFS) + ronflement 50 Hz et harmoniques (-56 dBFS)
    float lp = 0.0f;
    for (int i = 0; i < total; ++i)
    {
        const float t = (float) i / (float) sr;
        float w = (rng.nextFloat() * 2.0f - 1.0f);
        lp += 0.35f * (w - lp);
        float noise = 0.0055f * (w * 0.6f + lp);
        float hum = 0.0f;
        for (int h = 1; h <= 6; ++h) hum += 0.0016f / (float) h * std::sin (juce::MathConstants<float>::twoPi * 50.0f * h * t + h);
        in.setSample (0, i, noise + hum);
    }
    juce::AudioBuffer<float> clean (1, total); clean.clear();
    // « guitare » : notes pincees de 3 s a 6 s (harmoniques decroissantes)
    const float notes[3] = { 82.4f, 110.0f, 146.8f };
    for (int n = 0; n < 3; ++n)
    {
        const int start = (int) (sr * (3.0 + n * 1.0));
        for (int i = 0; i < (int) (sr * 1.6) && start + i < total; ++i)
        {
            const float t = (float) i / (float) sr;
            float v = 0.0f;
            for (int h = 1; h <= 12; ++h) v += std::sin (juce::MathConstants<float>::twoPi * notes[n] * h * t) * std::exp (-t * (1.2f + 0.6f * h)) / (float) h;
            clean.addSample (0, start + i, 0.25f * v);
        }
    }
    juce::AudioBuffer<float> mix (in);
    mix.addFrom (0, 0, clean, 0, 0, total);

    auto run = [&] (bool doLearn, int modeIdx, const char* name)
    {
        HushAudioProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        proc.param (HushAudioProcessor::pMode)->setValueNotifyingHost ((float) modeIdx);
        juce::AudioBuffer<float> out (1, total);
        juce::AudioBuffer<float> blk (2, bs); juce::MidiBuffer mb;
        for (int pos = 0; pos < total; pos += bs)
        {
            const int n = juce::jmin (bs, total - pos);
            if (doLearn && pos == bs * 20) proc.param (HushAudioProcessor::pLearn)->setValueNotifyingHost (1.0f);
            if (doLearn && pos == bs * 40) proc.param (HushAudioProcessor::pLearn)->setValueNotifyingHost (0.0f);
            blk.setSize (2, n, false, false, true);
            blk.copyFrom (0, 0, mix, 0, pos, n); blk.copyFrom (1, 0, mix, 0, pos, n);
            proc.processBlock (blk, mb);
            out.copyFrom (0, pos, blk, 0, 0, n);
        }
        const int lat = proc.getLatencySamples();
        // realignement
        juce::AudioBuffer<float> al (1, total); al.clear();
        al.copyFrom (0, 0, out, 0, lat, total - lat);
        writeWav (dir.getChildFile (juce::String (name) + ".wav"), al, sr);
        const int s0 = (int) (sr * 2.2), sl = (int) (sr * 0.7);            // silence apres apprentissage
        const int g0 = (int) (sr * 3.05), gl = (int) (sr * 0.4);           // attaque de la premiere note
        juce::AudioBuffer<float> diff (1, total);
        diff.copyFrom (0, 0, al, 0, 0, total);
        diff.addFrom (0, 0, clean, 0, 0, total, -1.0f);
        std::printf ("%-14s latence %d | bruit seul : entree %.1f dB -> sortie %.1f dB | note : signal %.1f dB, ecart a la guitare propre %.1f dB (bruit d'entree %.1f dB)\n",
                     name, lat, rmsDb (mix, s0, sl), rmsDb (al, s0, sl), rmsDb (clean, g0, gl), rmsDb (diff, g0, gl), rmsDb (in, g0, gl));
    };
    writeWav (dir.getChildFile ("input.wav"), mix, sr);
    run (true, 1, "learn_hold");
    run (false, 0, "auto");
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String cmd = argc > 1 ? argv[1] : "render";
    const juce::File dir (argc > 2 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]) : juce::File::getCurrentWorkingDirectory());
    if (cmd == "dsp") return dsp (dir);
    if (cmd == "shots") return shots (dir);
    if (cmd == "menu") return menu (dir);
    if (cmd == "menus") return menus (dir);
    if (cmd == "menu") return menuTest (dir);
    return render (dir);
}
