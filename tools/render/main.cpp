// Captures PNG de la fenetre reelle de Tolana (meme code que le plugin), pour le controle, l'apercu et la notice.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const String out = argc > 1 ? argv[1] : ".";
    TolanaProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    auto* te = static_cast<TolanaEditor*> (ed.get());
    std::printf ("taille par defaut : %d x %d, latence %d\n", ed->getWidth(), ed->getHeight(), proc.getLatencySamples());

    auto pump = [] (int n) { for (int i = 0; i < n; ++i) MessageManager::getInstance()->runDispatchLoopUntil (35); };
    auto set = [&] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    auto run = [&] (int blocks, float amp)
    {
        AudioBuffer<float> b (2, 256); MidiBuffer m; double ph = 0;
        for (int i = 0; i < blocks; ++i)
        {
            for (int s = 0; s < 256; ++s, ph += 2 * MathConstants<double>::pi * 220.0 / 48000.0)
                b.setSample (0, s, (float) (amp * std::sin (ph))), b.setSample (1, s, (float) (amp * 0.8 * std::sin (ph * 1.01)));
            proc.processBlock (b, m);
        }
    };
    auto save = [&] (const String& name, float scale)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        File f (out + "/" + name + ".png"); f.deleteFile();
        FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        std::printf ("%s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    };
    auto state = [&] (int preset, bool play, int glowPc, const String& status)
    {
        proc.setCurrentProgram (preset);
        set ("play", play ? 1.f : 0.f);
        te->setGlowPercent (glowPc);
        run (120, 0.12f); pump (12);
        te->flash (status, status.isNotEmpty() ? 60.0 : 0.0);
        te->settleForCapture();
        pump (4);
    };

    te->forceRenderScale (2.0f);
    state (1, true, 100, {});                         save ("tl_default", 2.0f);       // 960 x 600 rendu en 2x
    te->setWindowHeight (1000); te->forceRenderScale (2.0f); pump (8);
    state (1, true, 100, {});                         save ("tl_exact_on", 2.0f);       // 3200 x 2000
    state (8, true, 100, {});                         save ("tl_exact_lofi", 2.0f);
    state (1, false, 100, {});                        save ("tl_exact_stop", 2.0f);
    state (1, true, 100, "Wow  35 %");                save ("tl_exact_status", 2.0f);
    for (int g : { 25, 50, 75 }) { state (1, true, g, {}); save ("tl_glow_" + String (g), 2.0f); }
    te->setGlowPercent (100);

    // menus clic droit : arbre du menu (controle hors ecran)
    {
        std::function<void (const PopupMenu&, int)> dump = [&] (const PopupMenu& m, int depth)
        {
            for (PopupMenu::MenuItemIterator it (m); it.next();)
            {
                auto& i = it.getItem();
                std::printf ("%*s%s%s%s\n", depth * 2, "", i.isSeparator ? "----" : i.text.toRawUTF8(), i.isTicked ? "  [x]" : "", i.subMenu ? "  >" : "");
                if (i.subMenu) dump (*i.subMenu, depth + 1);
            }
        };
        dump (te->buildContextMenu (-1), 0);
        std::printf ("== menu d'une commande ==\n");
        dump (te->buildContextMenu (4), 0);
    }
    ed.reset();
    return 0;
}
