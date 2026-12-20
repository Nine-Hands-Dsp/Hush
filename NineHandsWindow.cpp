#include "NineHandsWindow.h"

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <commctrl.h>
 #include <cmath>
 #pragma comment (lib, "comctl32.lib")

namespace
{
inline int juce_max (int a, int b) { return a > b ? a : b; }

struct LockData
{
    HWND root = nullptr, child = nullptr;
    int minW = 0, minH = 0, curW = 1, curH = 1;
};

constexpr UINT_PTR kSubclassId = 0x4E484857; // 'NHHW'

LRESULT CALLBACK lockProc (HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    if (msg == WM_GETMINMAXINFO)
    {
        const LRESULT r = DefSubclassProc (h, msg, wp, lp);
        auto* d = reinterpret_cast<LockData*> (ref);
        // taille mini de la fenetre de l'hote = position du plugin dans la fenetre + taille mini du plugin
        // + bordures droite / basse de la fenetre. L'espace vide que l'hote ajoute autour du plugin
        // (fenetre FX de Reaper plus large) n'entre pas dans le calcul : on peut la retrecir jusqu'au plugin.
        RECT wr {}, cr {}, rc {};
        if (d != nullptr && IsWindow (d->child) && GetWindowRect (h, &wr) && GetClientRect (d->child, &cr) && GetClientRect (h, &rc)
            && d->curW > 0 && d->curH > 0 && cr.right > 0 && cr.bottom > 0)
        {
            const double pxX = (double) cr.right / (double) d->curW;
            const double pxY = (double) cr.bottom / (double) d->curH;
            const int needW = (int) std::ceil (d->minW * pxX);
            const int needH = (int) std::ceil (d->minH * pxY);
            POINT childTL { 0, 0 }, rootClientBR { rc.right, rc.bottom };
            ClientToScreen (d->child, &childTL);
            ClientToScreen (h, &rootClientBR);
            const int leftExtra   = childTL.x - wr.left;                 // bordure gauche + ce qui precede le plugin
            const int topExtra    = childTL.y - wr.top;                  // barre de titre, barre FX de Reaper...
            const int rightBorder = juce_max (0, (int) (wr.right - rootClientBR.x));
            const int bottomBorder = juce_max (0, (int) (wr.bottom - rootClientBR.y));
            auto* mmi = reinterpret_cast<MINMAXINFO*> (lp);
            const int minX = leftExtra + needW + rightBorder;
            const int minY = topExtra + needH + bottomBorder;
            if (minX > mmi->ptMinTrackSize.x) mmi->ptMinTrackSize.x = minX;
            if (minY > mmi->ptMinTrackSize.y) mmi->ptMinTrackSize.y = minY;
        }
        return r;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass (h, lockProc, id);
    return DefSubclassProc (h, msg, wp, lp);
}
} // namespace

void NineHandsWindow::HostLock::apply (void* nativeChild, int minW, int minH, int curW, int curH)
{
    auto child = static_cast<HWND> (nativeChild);
    if (child == nullptr || ! IsWindow (child)) return;
    HWND root = GetAncestor (child, GA_ROOT);
    if (root == nullptr) return;

    auto* d = static_cast<LockData*> (data);
    if (d != nullptr && (d->root != root || d->child != child))
    {
        release();
        d = nullptr;
    }
    if (d == nullptr)
    {
        d = new LockData();
        d->root = root; d->child = child;
        if (! SetWindowSubclass (root, lockProc, kSubclassId, reinterpret_cast<DWORD_PTR> (d)))
        {
            delete d;
            return;
        }
        data = d;
    }
    d->minW = minW; d->minH = minH; d->curW = curW; d->curH = curH;
}

void NineHandsWindow::HostLock::release()
{
    if (auto* d = static_cast<LockData*> (data))
    {
        if (IsWindow (d->root))
            RemoveWindowSubclass (d->root, lockProc, kSubclassId);
        delete d;
        data = nullptr;
    }
}

#else

void NineHandsWindow::HostLock::apply (void*, int, int, int, int) {}
void NineHandsWindow::HostLock::release() {}

#endif
