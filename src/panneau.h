// Base des panneaux : au-dessus de la barre, fermés dès qu'on clique ailleurs.
#pragma once
#include "interface.h"

Surface* MenuSurface();
extern vector<Surface*> g_panneaux;
static constexpr float MG = 26;

struct Volet : Surface {
    double ferme = 0; Moniteur m;
    Volet() { g_panneaux.push_back(this); }
    void Perdu() override { Cacher(); }
    void Ferme() override { ferme = Maintenant(); BarresRedessiner(); }
    void Touche(UINT k) override { if (k == VK_ESCAPE) Cacher(); }
    // posé au-dessus de la barre, centré sur cx, sans sortir de l'écran
    void Poser(int cx, float w, float ht) {
        POINT p{ cx, 0 }; GetCursorPos(&p); if (cx >= 0 || g_essai) p.x = cx; m = MoniteurDe(p); ech = m.ech;
        if (cx == -1) cx = m.r.right;
        RECT a = AncreMenu(m); int lw = (int)((w + 2 * MG) * ech), lh = (int)((ht + 2 * MG) * ech), b = (int)((MG - 8) * ech);
        int x = std::clamp(cx - lw / 2, (int)m.r.left - b, std::max((int)m.r.left - b, (int)m.r.right - lw + b));
        Placer(x, a.bottom - lh + (int)((MG - 4) * ech), lw, lh);
    }
    bool Rouvrir() const { return Maintenant() - ferme > .25; }   // le clic qui ferme ne rouvre pas
};
template <class V> V* Unique() { static V* v = nullptr; if (!v) { v = new V; v->Creer(WS_EX_TOOLWINDOW); } return v; }
