// Base des petites fenêtres : cadre arrondi, boutons, interrupteurs.
#pragma once
#include "dessin.h"
#include "pose.h"
static constexpr float MF = 34;

struct Fenetre : Surface {
    bool finie = false, quitte = true; Fenetre() { topmost = false; } void Ferme() override { finie = true; if (quitte) Plus(); } static void Plus() { SetTimer(nullptr, 0, 220, [](HWND, UINT, UINT_PTR, DWORD) { PostQuitMessage(0); }); }
    bool Deplacable(float, float y) override { return y < MF + 60; }
    void Centrer(float w, float h) { auto m = Moniteurs()[0]; if (g_ecran < 0) { POINT p; GetCursorPos(&p); m = MoniteurDe(p); } ech = m.ech; int lw = (int)((w + 2 * MF) * ech), lh = (int)((h + 2 * MF) * ech); Placer((m.r.left + m.r.right - lw) / 2, (m.r.top + m.r.bottom - lh) / 2, lw, lh); }
    Rf Cadre() const { return { MF, MF, L() - MF, Ha() - MF }; }
    void Bouton(Toile& g, int id, Rf r, const wstring& t, Fn f, int style = 0, const char* ic = nullptr) {   // 0 nacre, 1 discret, 2 rouge
        float s = Sur(id), a = Anim(id + 5000, appui == id ? 1.f : 0.f, 30), d = a * 1.5f; Rf q{ r.left + d, r.top + d, r.right - d, r.bottom - d }; float ray = 15; Coul c = T.texte;
        if (style == 0) { g.Ombre(q, ray, 12 + 6 * s, .28f); g.Nacre(q, ray); g.Plein(q, ray, C(0xFFFFFF, .22f * s)); c = T.surAccent; } else if (style == 2) { g.Plein(q, ray, Entre(T.rouge, C(0xFFFFFF), .12f * s)); c = C(0xFFFFFF); if (!T.clair) c = C(0x1A0C0E); } else { g.Plein(q, ray, T.carte); g.Plein(q, ray, Fondu(T.plein, s)); g.Contour(q, ray, T.trait); }
        float w = g.Largeur(t, 14.5f, 650); if (ic) { float x = (q.left + q.right - w - 28) / 2; g.Icone(ic, x + 9, (q.top + q.bottom) / 2, 18, c, 2); g.Texte(t, { x + 28, q.top, q.right, q.bottom }, 14.5f, 650, c); } else g.Texte(t, q, 14.5f, 650, c, Centre); Ajouter(id, r, f);
    }
    void Inter(Toile& g, int id, float x, float y, bool on, Fn f) { float k = Anim(id + 5000, on ? 1.f : 0.f, 18); Rf r = Boite(x, y, 46, 26); g.Plein(r, 13, T.appui); if (k > .01f) g.Nacre(r, 13, k); float cx = x + 13 + 20 * k; g.Ombre({ cx - 9, y + 4, cx + 9, y + 22 }, 9, 4, .3f); g.Plein({ cx - 9, y + 4, cx + 9, y + 22 }, 9, C(0xFFFFFF)); (void)f; }
    void Croix(Toile& g, Rf p) { Rf r = Boite(p.right - 50, p.top + 14, 36, 36); float s = Sur(9001); g.Plein(r, 12, Fondu(T.plein, s)); g.Icone("croix", r.left + 18, r.top + 18, 15, T.doux, 2.1f); Ajouter(9001, r, [this] { Cacher(); }); }
    void Touche(UINT k) override { if (k == VK_F4) Cacher(); }
};
