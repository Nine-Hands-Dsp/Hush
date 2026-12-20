#pragma once
// NineHandsWindow::HostLock : empeche de reduire la fenetre (celle du DAW comprise)
// en dessous de la taille par defaut « 60 % ».
// Windows : sous-classe la fenetre racine de l'hote et complete WM_GETMINMAXINFO.
// macOS / Linux : sans effet (le constrainer de JUCE limite deja l'editeur).

namespace NineHandsWindow
{
struct HostLock
{
    HostLock() = default;
    ~HostLock() { release(); }

    /** nativeChild : handle natif du peer de l'editeur. Tailles en unites logiques de l'editeur. */
    void apply (void* nativeChild, int minW, int minH, int curW, int curH);
    void release();

private:
    void* data = nullptr;
};
} // namespace NineHandsWindow
