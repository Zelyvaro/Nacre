// L'écran d'arrêt : le fond flouté sur tous les écrans, l'heure et cinq choix sur celui de la souris.
#include "panneau.h"

struct ArretV;
static vector<std::shared_ptr<ArretV>> g_arrets;
static const struct { const wchar_t* t; const char* i; int a; } CHOIX[] = { { L"Verrouiller", "cadenas", 0 }, { L"Veille", "lune", 1 }, { L"Éteindre", "alim", 4 }, { L"Redémarrer", "redemarrer", 3 }, { L"Déconnexion", "retour", 2 } };
static constexpr int NB = 5; static constexpr float COTE = 108, PAS = 152;

struct ArretV : Surface {
    Moniteur m; bool maitre = false; int sel = 2, vu = 0; double ne = 0; ComPtr<ID2D1Bitmap> flou;
    const wchar_t* Nom() override { return maitre ? L"Arrêt Nacre" : L"Voile Nacre"; }
    void Go(const Moniteur& mo, bool chef) {
        m = mo; ech = m.ech; maitre = chef; elan = 0; flou = BureauFlou(m, .62f); Creer(WS_EX_TOOLWINDOW | (chef ? 0 : WS_EX_NOACTIVATE));
        Placer(m.r.left, m.r.top, m.r.right - m.r.left, m.r.bottom - m.r.top); ne = Maintenant();
    }
    void Prendre(int i) { int a = CHOIX[i].a; ArretFermer(); Alim(a); }
    void Peindre(Toile& g) override {
        float w = L(), h = Ha(); if (flou) g.Image(flou.Get(), { 0, 0, w, h }); else g.Plein({ 0, 0, w, h }, 0, C(0x0C0E13));
        Ajouter(90, { 0, 0, w, h }, [] { ArretFermer(); }); if (!maitre) return;
        if (survol != vu) { vu = survol; if (survol > 0 && survol <= NB) sel = survol - 1; }
        double t = Maintenant() - ne; auto entree = [&](float retard, float duree) { float k = std::clamp((float)(t - retard) / duree, 0.f, 1.f); if (k < 1) bouge = true; return 1 - powf(1 - k, 3); };
        SYSTEMTIME s; GetLocalTime(&s); static const wchar_t* J[] = { L"Dimanche", L"Lundi", L"Mardi", L"Mercredi", L"Jeudi", L"Vendredi", L"Samedi" }; static const wchar_t* M[] = { L"janvier", L"février", L"mars", L"avril", L"mai", L"juin", L"juillet", L"août", L"septembre", L"octobre", L"novembre", L"décembre" };
        const float z = std::min(1.f, (w - 40) / (PAS * NB)), cx = w / 2, hy = h / 2 - 168; const Coul blanc = C(0xFFFFFF);
        float e = entree(.02f, .5f), mo = 18 * (1 - e); g.Texte(Format(L"%02d:%02d", s.wHour, s.wMinute), { 0, hy + mo, w, hy + 118 + mo }, 92, 650, Fondu(blanc, e), Centre);
        e = entree(.07f, .5f); mo = 18 * (1 - e); g.Texte(Format(L"%s %d%s %s", J[s.wDayOfWeek], s.wDay, s.wDay == 1 ? L"er" : L"", M[s.wMonth - 1]), { 0, hy + 116 + mo, w, hy + 146 + mo }, 18, 600, Fondu(T.acc[1], e), Centre);
        for (int i = 0; i < NB; i++) {
            float k = entree(.10f + .045f * i, .55f), a = Anim(-10 - i, sel == i ? 1.f : 0.f, 15), p = Anim(-20 - i, appui == i + 1 ? 1.f : 0.f, 30), q = COTE * z * (.86f + .14f * k) * (1 + .06f * a - .05f * p), x = cx + (i - (NB - 1) / 2.f) * PAS * z, y = hy + 200 + COTE * z / 2 + 26 * (1 - k), ray = q * .315f;
            Rf r{ x - q / 2, y - q / 2, x + q / 2, y + q / 2 }; if (a > .01f) g.Halo(x, y + 8, q * 1.05f, Fondu(T.acc[1], .30f * a * k));
            g.Plein(r, ray, C(0xFFFFFF, .12f * k)); g.Contour(r, ray, C(0xFFFFFF, .10f * k * (1 - a))); if (a > .01f) g.Nacre(r, ray, a * k);
            g.Icone(CHOIX[i].i, x, y, 38 * z * (1 + .05f * a), Fondu(Entre(blanc, T.surAccent, a), k), 1.75f);
            g.Texte(CHOIX[i].t, { x - PAS * z / 2, hy + 200 + COTE * z + 18, x + PAS * z / 2, hy + 200 + COTE * z + 44 }, 16 * std::max(z, .8f), a > .5f ? 650 : 500, Fondu(blanc, k * (.72f + .28f * a)), Centre);
            Ajouter(i + 1, { x - PAS * z / 2, hy + 186, x + PAS * z / 2, hy + 200 + COTE * z + 50 }, [this, i] { Prendre(i); });
        }
    }
    void Touche(UINT k) override {
        if (k == VK_ESCAPE || k == VK_F4) { ArretFermer(); return; } if (k == VK_RETURN || k == VK_SPACE) { if (!(GetKeyState(VK_LWIN) < 0) && Maintenant() - ne > .25) Prendre(sel); return; }
        if (k == VK_RIGHT || (k == VK_TAB && GetKeyState(VK_SHIFT) >= 0)) sel = (sel + 1) % NB; else if (k == VK_LEFT || k == VK_TAB) sel = (sel + NB - 1) % NB; else return; Redessiner();
    }
    void Perdu() override { if (!g_essai) Plus_tard(40, [] { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); if (p != GetCurrentProcessId()) ArretFermer(); }); }
};
bool ArretLa() { return !g_arrets.empty(); }
void ArretFermer() {
    if (g_arrets.empty()) return; auto v = std::move(g_arrets); g_arrets.clear(); for (auto& a : v) a->Cacher(); BarresRedessiner();
    Plus_tard(600, [v]() mutable { v.clear(); });      // la mémoire de ces grandes images est rendue
}
static void Battre() { static int mi = -1; Plus_tard(1000, [] { if (g_arrets.empty()) return; SYSTEMTIME s; GetLocalTime(&s); if (s.wMinute != mi) { mi = s.wMinute; for (auto& a : g_arrets) if (a->maitre) a->Redessiner(); } Battre(); }); }
void MenuAlim() {
    if (ArretLa()) { ArretFermer(); return; } FermerPanneaux(); POINT p; GetCursorPos(&p); auto la = MoniteurDe(p); auto ms = Moniteurs();
    for (int chef = 0; chef < 2; chef++) for (auto& m : ms) if (EqualRect(&m.r, &la.r) == !!chef) { auto a = std::make_shared<ArretV>(); a->Go(m, chef); g_arrets.push_back(a); a->Montrer(chef && !g_essai); }
    Battre();
}
void PhotosArret(const wstring& d) {
    auto m = Moniteurs()[0]; ArretV a; a.Go(m, true); double n = Maintenant(); a.ne = n - 5; a.Photo(d + L"\\arret.png"); a.sel = 3; a.anims.clear(); a.Photo(d + L"\\arret-2.png");
    int i = 0; for (double t : { .1, .2, .3 }) { a.anims.clear(); a.sel = 2; a.ne = Maintenant() - t; a.dernier = 0; a.Rendre(); a.PhotoTelle(d + Format(L"\\arret-entree-%d.png", i++)); }
    double t0 = Maintenant(); for (int k = 0; k < 20; k++) a.Rendre(); Journal(L"arrêt : %.1f ms par image en %d x %d", (Maintenant() - t0) * 50, a.W, a.H);
}
