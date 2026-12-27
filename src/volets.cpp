// Panneaux : centre de contrôle, calendrier, icônes de notification, petit menu, aperçus, volume, avis, Alt + Tab.
#include "panneau.h"
#include "ile.h"

void ApercuEtat(bool);
vector<UnAvis> g_avis;
vector<Surface*> g_panneaux;

void FermerPanneaux(Surface* sauf) {
    for (auto p : g_panneaux) if (p != sauf) p->Cacher();
    if (MenuSurface() && MenuSurface() != sauf) MenuSurface()->Cacher();
    ApercuFermer(true);
}
bool PanneauOuvert() {
    for (auto p : g_panneaux) if (p->visible) return true;
    return MenuSurface() && MenuSurface()->visible;
}

// ── Petit menu ──
struct MenuP : Volet {
    vector<Entree> e; vector<vector<Entree>> pile; int px = 0, py = 0, cur = -1; float w = 250, defile = 0, tout = 0; const wchar_t* Nom() override { return L"Petit menu Nacre"; }
    void Perdu() override { Cacher(); if (MenuSurface() && MenuSurface()->visible && GetForegroundWindow() != MenuSurface()->h) Plus_tard(60, [] { if (MenuSurface()->visible && !MenuSurface()->active && !PanneauAutre()) MenuSurface()->Cacher(); }); }
    static bool PanneauAutre() { for (auto p : g_panneaux) if (p->visible) return true; return false; }
    void Mesurer() {
        Toile g{ nullptr }; w = 210; tout = 14; bool im = false; (void)im;
        for (auto& x : e) { tout += x.texte.empty() ? 11.f : 36.f; w = std::max(w, 42 + g.Largeur(x.texte, 13.5f, 500) + (x.touche.empty() ? 0 : 28 + g.Largeur(x.touche, 12, 500)) + (x.sous ? 26 : 0) + 34); }
        w = std::min(w, 440.f); POINT p{ px, py }; m = MoniteurDe(p); ech = m.ech; float ht = std::min(tout, (m.r.bottom - m.r.top) / ech - 40);
        int lw = (int)((w + 2 * MG) * ech), lh = (int)((ht + 2 * MG) * ech), g2 = (int)(MG * ech);
        int x = std::min(px, (int)m.r.right - lw + 2 * g2 - 8) - g2; x = std::max(x, (int)m.r.left - g2 + 8);
        int y = py + lh - 2 * g2 > m.r.bottom - 8 ? py - lh + g2 : py - g2; y = std::max(y, (int)m.r.top - g2 + 8); defile = 0; cur = -1; Placer(x, y, lw, lh); anims.clear();
    }
    void Go() { pile.clear(); Mesurer(); Montrer(!g_essai); }
    void Entrer(int i) {
        if (i < 0 || i >= (int)e.size() || e[i].gris || e[i].texte.empty()) return;
        if (e[i].sous) { auto n = e[i].sous(); if (n.empty()) return; pile.push_back(e); n.insert(n.begin(), Entree{ "gauche", pile.back()[i].texte, [] {} }); e = std::move(n); Mesurer(); Rendre(); return; }
        if (!pile.empty() && !i) { e = pile.back(); pile.pop_back(); Mesurer(); Rendre(); return; }
        Fn f = e[i].action; Cacher(); if (f) f();
    }
    void Touche(UINT k) override {
        int n = (int)e.size(); if (k == VK_ESCAPE) { if (pile.empty()) Cacher(); else Entrer(0); return; }
        if (k == VK_DOWN || k == VK_UP) { for (int i = 0; i < n; i++) { cur = (cur + (k == VK_DOWN ? 1 : cur < 0 ? n : n - 1)) % n; if (!e[cur].texte.empty() && !e[cur].gris) break; } } else if (k == VK_RETURN || (k == VK_RIGHT && cur >= 0 && e[cur].sous)) Entrer(cur); else if (k == VK_LEFT && !pile.empty()) Entrer(0); Redessiner();
    }
    void Molette(float d) override { float v = Ha() - 2 * MG; defile = std::clamp(defile - d * 72, 0.f, std::max(0.f, tout - v)); Redessiner(); }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 17); g.Decouper({ p.left, p.top + 4, p.right, p.bottom - 4 }); float y = p.top + 7 - defile; int i = 0;
        for (auto& x : e) {
            i++; if (x.texte.empty()) { g.Plein({ p.left + 14, y + 5, p.right - 14, y + 6 }, 0, T.trait); y += 11; continue; }
            Rf r{ p.left + 7, y, p.right - 7, y + 36 }; bool la = y > p.top - 30 && y < p.bottom; if (la) {
                if (!x.gris) g.Plein(r, 11, Fondu(T.plein, std::max(Sur(i), cur == i - 1 ? 1.f : 0.f))); Coul c = x.rouge ? T.rouge : T.texte; if (x.gris) c = Fondu(T.doux, .6f); else if (!pile.empty() && i == 1) c = T.doux;
                if (x.img) g.ImageDans(x.img.Get(), Boite(r.left + 13, y + 10, 16, 16), x.gris ? .4f : 1); else if (x.coche) g.Icone("verif", r.left + 21, y + 18, 16, T.acc[1], 2.2f); else if (x.icone) g.Icone(x.icone, r.left + 21, y + 18, 16.5f, c);
                g.Texte(x.texte, { r.left + 42, y, r.right - 10, y + 36 }, 13.5f, 500, c); if (!x.touche.empty()) g.Texte(x.touche, { r.left + 42, y, r.right - 12, y + 36 }, 12, 500, T.doux, Droite); if (x.sous) g.Icone("droite", r.right - 14, y + 18, 13, T.doux);
                int k = i - 1; if (!x.gris) Ajouter(i, r, [this, k] { Entrer(k); });
            } y += 36;
        } g.FinDecouper();
    }
};
void MenuPetit(int x, int y, vector<Entree> e) { auto v = Unique<MenuP>(); v->e = std::move(e); v->px = x; v->py = y; v->Go(); }
bool MenuDehors() { HWND h = GetForegroundWindow(); wchar_t t[40] = L""; if (!h || !IsWindowVisible(h)) return false; GetWindowTextW(h, t, 40); return !wcscmp(t, L"Petit menu Nacre"); }
void MenuComplet(const vector<wstring>& v, POINT p, const wstring& suite) { wstring s; for (auto& c : v) s += c + L"\n"; wstring f = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(f, Utf8(s)); AllowSetForegroundWindow(ASFW_ANY); Outil(L"--menu \"" + f + L"\"" + Format(L" %d %d 0 \"", p.x, p.y) + suite + L"\""); }
Surface* MenuPetitSurface() { return Unique<MenuP>(); }

void Alim(int q) {
    FermerPanneaux();
    static const wchar_t* a[] = { L"verrou", L"veille", L"session", L"redemarrer", L"arreter" };
    Outil(wstring(L"--alim ") + a[q]);
}
void MenuAlim(int x, int y) {
    MenuPetit(x, y, { { "cadenas", L"Verrouiller", [] { Alim(0); } }, { "lune", L"Mettre en veille", [] { Alim(1); } }, { "sortie", L"Fermer la session", [] { Alim(2); } },
        { nullptr, L"", {} }, { "redemarrer", L"Redémarrer", [] { Alim(3); } }, { "alim", L"Arrêter", [] { Alim(4); }, true } });
}

// ── Centre de contrôle ──
struct Controle : Volet {
    Media md; vector<SonApp> sons; double relu = 0;
    float Haut() const { return 20 + 78 + 14 + 58 + (sons.empty() ? 0 : 14 + 20 + sons.size() * 44.f) + (md.la ? 14 + 78 : 0) + 20; }
    void Lire() { sons = SonApps(); if (sons.size() > 5) sons.resize(5); MediaLire([this](Media x) { bool c = x.la != md.la; md = x; if (visible) { if (c) { Poser(ancre, 372, Haut()); } Redessiner(); } }); }
    int ancre = 0;
    void Ouvrir_(int x) { ancre = x; Lire(); Poser(x, 372, Haut()); anims.clear(); Montrer(!g_essai); SetTimer(h, 7, 1500, nullptr); }
    void Ferme() override { Volet::Ferme(); KillTimer(h, 7); }
    LRESULT Message(UINT ms, WPARAM w, LPARAM, bool& f) override { if (ms == WM_TIMER && w == 7) { f = true; if (visible && !appui) Lire(); } return 0; }
    void Curseur(Toile& g, int id, Rf r, float v, std::function<void(float)> fn, bool grand) {
        float ht = grand ? 8.f : 5.f, cy = (r.top + r.bottom) / 2, x = r.left + (r.right - r.left) * v, s = Anim(id, survol == id || appui == id ? 1.f : 0.f); ht += s * 2;
        g.Plein({ r.left, cy - ht / 2, r.right, cy + ht / 2 }, ht / 2, T.plein);
        if (v > .01f) g.Nacre({ r.left, cy - ht / 2, std::max(x, r.left + ht), cy + ht / 2 }, ht / 2);
        float k = (grand ? 9.f : 6.f) + s * 1.5f; g.Ombre({ x - k, cy - k, x + k, cy + k }, k, 5, .3f); g.Plein({ x - k, cy - k, x + k, cy + k }, k, C(0xFFFFFF));
        Ajouter(id, { r.left - 8, r.top, r.right + 8, r.bottom }, {}); float a = r.left, l = r.right - r.left;
        zones.back().glisse = [=](float mx, float) { fn(std::clamp((mx - a) / l, 0.f, 1.f)); };
    }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 24); float x = p.left + 20, w = p.right - p.left - 40, y = p.top + 20;
        bool nuit = RegNombre(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1) == 0;
        float cw = (w - 20) / 3;
        auto tuile = [&](int id, const char* ic, const wchar_t* t, bool on, Fn f, Fn d = {}) {
            Rf r = Boite(x, y, cw, 78); float k = Anim(id + 50, on ? 1.f : 0.f), s = Sur(id);
            g.Plein(r, 18, T.carte); g.Contour(r, 18, T.trait); if (k > .01f) g.Nacre(r, 18, k); g.Plein(r, 18, Fondu(T.plein, s));
            Coul c = Entre(T.texte, T.surAccent, k); g.Icone(ic, x + 24, y + 26, 20, c); g.Texte(t, { x + 13, y + 46, x + cw - 6, y + 70 }, 12.5f, 600, c);
            Ajouter(id, r, f, d); x += cw + 10;
        };
        tuile(1, g_reseau == 2 ? "wifi" : g_reseau ? "filaire" : "horsligne", g_reseau == 2 ? L"Wi-Fi" : g_reseau ? L"Connecté" : L"Hors ligne", g_reseau != 0, [this] { Cacher(); Ouvrir(L"ms-settings:network"); });
        tuile(2, "lune", L"Apps sombres", nuit, [this, nuit] { Outil(nuit ? L"--apps claires" : L"--apps sombres"); Plus_tard(400, [this] { Redessiner(); }); });
        tuile(3, "cloche", L"Notifications", R.avis, [this] { R.avis = !R.avis; R.Ecrire(); Redessiner(); });
        x = p.left + 20; y += 92;
        g.Plein(Boite(x, y, w, 58), 18, T.carte); g.Contour(Boite(x, y, w, 58), 18, T.trait);
        float v = Volume(); bool mu = Muet();
        g.Plein(Boite(x + 7, y + 9, 40, 40), 13, Fondu(T.plein, Sur(10))); g.Icone(mu ? "muet" : v < .5f ? "sonbas" : "son", x + 27, y + 29, 20, mu ? T.doux : T.texte);
        Ajouter(10, Boite(x + 7, y + 9, 40, 40), [this] { MuetMettre(!Muet()); Redessiner(); BarresRedessiner(); });
        Curseur(g, 11, { x + 60, y + 9, x + w - 62, y + 49 }, mu ? 0 : v, [](float n) { if (Muet()) MuetMettre(false); VolumeMettre(n); BarresRedessiner(); }, true);
        g.Texte(Format(L"%d", (int)lroundf(v * 100)), Boite(x + w - 52, y, 38, 58), 14, 600, T.texte, Droite); y += 58;
        if (!sons.empty()) {
            y += 14; g.Texte(L"Par app", Boite(x + 4, y - 2, w, 20), 12.5f, 600, T.doux); y += 20; int i = 0;
            for (auto& s : sons) {
                if (g.App(Bas(s.exe), Boite(x + 5, y + 10, 24, 24))) {} else g.Icone("appli", x + 17, y + 22, 20, T.doux);
                g.Texte(s.nom, Boite(x + 40, y, 112, 44), 13, 500, T.texte); DWORD pid = s.pid; SonApp* q = &s;
                Curseur(g, 20 + i++, { x + 164, y + 4, x + w - 10, y + 40 }, s.vol, [pid, q](float n) { q->vol = n; SonAppMettre(pid, n); }, false); y += 44;
            }
        }
        if (md.la) {
            y += 14; Rf r = Boite(x, y, w, 78); g.Plein(r, 18, T.carte); g.Contour(r, 18, T.trait);
            g.Texte(md.titre, { x + 18, y + 14, x + w - 136, y + 38 }, 14.5f, 600, T.texte); g.Texte(md.artiste, { x + 18, y + 38, x + w - 136, y + 62 }, 12.5f, 400, T.doux);
            float bx = x + w - 128; int k = 0;
            for (auto ic : { "precedent", md.lecture ? "pause" : "lecture", "suivant" }) {
                int id = 40 + k, a = k == 1 ? 0 : k == 0 ? 2 : 1; g.Plein(Boite(bx, y + 20, 38, 38), 13, Fondu(T.plein, Sur(id))); g.Icone(ic, bx + 19, y + 39, 17, T.texte);
                Ajouter(id, Boite(bx, y + 20, 38, 38), [this, a] { MediaAction(a); if (!a) md.lecture = !md.lecture; Redessiner(); Plus_tard(500, [this] { if (visible) Lire(); }); }); bx += 40; k++;
            }
        }
    }
};
void VoletBasculer(int x) { auto v = Unique<Controle>(); if (v->visible) { v->Cacher(); return; } if (!v->Rouvrir()) return; FermerPanneaux(); v->Ouvrir_(x); BarreMontrer(true); }

// ── Calendrier et notifications ──
struct Calendrier : Volet {
    const wchar_t* Nom() override { return L"Calendrier Nacre"; }
    int mois = 0, an = 0; float defil = 0, cible = 0;
    static constexpr float W0 = 372, H0 = 404;
    float HautAvis() const { return g_avis.empty() ? 0 : std::min(4, (int)g_avis.size()) * 78.f + 46; }
    void Ouvrir_(int x) { SYSTEMTIME t; GetLocalTime(&t); mois = t.wMonth; an = t.wYear; cible = defil = 0; Poser(x, W0, H0 + HautAvis()); anims.clear(); Montrer(!g_essai); }
    void Molette(float d) override { cible -= d * 78; Redessiner(); }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 24); float x = p.left + 20, w = p.right - p.left - 40, y = p.top + 16;
        if (!g_avis.empty()) {
            g.Texte(L"Notifications", Boite(x + 4, y, 200, 28), 14, 600, T.texte);
            Rf b = Boite(x + w - 96, y, 96, 28); g.Plein(b, 10, Fondu(T.plein, Sur(5))); g.Texte(L"Tout effacer", b, 12.5f, 500, T.doux, Centre);
            Ajouter(5, b, [this] { AvisRetirer(0); Poser(X + W / 2, W0, H0); Redessiner(); BarresRedessiner(); }); y += 34;
            float vis = std::min(4, (int)g_avis.size()) * 78.f; cible = std::clamp(cible, 0.f, std::max(0.f, g_avis.size() * 78.f - vis)); defil = Anim(3, cible, 18);
            g.Decouper(Boite(x, y, w, vis)); int i = 0;
            for (auto& a : g_avis) {
                float yy = y + i * 78 - defil; int id = 100 + i++; if (yy > y + vis || yy < y - 78) continue;
                Rf r = Boite(x, yy, w, 70); g.Plein(r, 16, T.carte); g.Plein(r, 16, Fondu(T.plein, Sur(id))); g.Contour(r, 16, T.trait);
                if (g.App(a.source, Boite(x + 14, yy + 19, 32, 32))) {} else g.Icone("cloche", x + 30, yy + 35, 20, T.doux);
                g.Texte(a.titre, { x + 58, yy + 9, x + w - 54, yy + 33 }, 13.5f, 600, T.texte); g.Texte(a.texte.empty() ? a.app : a.texte, { x + 58, yy + 33, x + w - 14, yy + 58 }, 12.5f, 400, T.doux);
                g.Texte(a.quand, { x + w - 60, yy + 9, x + w - 13, yy + 33 }, 11.5f, 400, T.doux, Droite);
                UnAvis q = a; Ajouter(id, r, [this, q] { AvisRetirer(q.id); if (q.source.rfind(L"app:", 0) == 0) LancerApp(q.source.substr(4)); Cacher(); }, [this, q] { AvisRetirer(q.id); Poser(X + W / 2, W0, H0 + HautAvis()); Redessiner(); BarresRedessiner(); });
            }
            g.FinDecouper(); y += vis + 4; g.Plein(Boite(x, y, w, 1), 0, T.trait); y += 8;
        }
        static const wchar_t* M[] = { L"Janvier", L"Février", L"Mars", L"Avril", L"Mai", L"Juin", L"Juillet", L"Août", L"Septembre", L"Octobre", L"Novembre", L"Décembre" };
        SYSTEMTIME t; GetLocalTime(&t);
        g.Texte(M[mois - 1], Boite(x + 6, y, 200, 40), 19, 650, T.texte); g.Texte(Format(L"%d", an), Boite(x + 14 + g.Largeur(M[mois - 1], 19, 650), y, 80, 40), 19, 400, T.doux);
        auto fl = [&](int id, const char* ic, float bx, int d) { g.Plein(Boite(bx, y + 3, 34, 34), 11, Fondu(T.plein, Sur(id))); g.Icone(ic, bx + 17, y + 20, 17, T.texte); Ajouter(id, Boite(bx, y + 3, 34, 34), [this, d] { mois += d; if (mois < 1) { mois = 12; an--; } if (mois > 12) { mois = 1; an++; } Redessiner(); }); };
        fl(1, "gauche", x + w - 72, -1); fl(2, "droite", x + w - 36, 1); y += 48;
        float c = w / 7; int i = 0; for (auto j : { L"L", L"M", L"M", L"J", L"V", L"S", L"D" }) g.Texte(j, Boite(x + c * i++, y, c, 28), 12, 600, T.doux, Centre);
        y += 30; static const int K[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }; int a = an - (mois < 3), d1 = (a + a / 4 - a / 100 + a / 400 + K[mois - 1] + 1) % 7; d1 = (d1 + 6) % 7;
        auto nb = [](int m, int a) { return m == 2 ? (a % 4 == 0 && (a % 100 || a % 400 == 0) ? 29 : 28) : m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31; };
        int n = nb(mois, an), pr = nb(mois == 1 ? 12 : mois - 1, an);
        for (int k = 0; k < 42; k++) {
            int j = k - d1 + 1; bool ici = j >= 1 && j <= n; int v = j < 1 ? pr + j : j > n ? j - n : j; float cx = x + c * (k % 7) + c / 2, cy = y + 40 * (k / 7) + 20;
            bool auj = ici && j == t.wDay && mois == t.wMonth && an == t.wYear; if (auj) g.Nacre({ cx - 17, cy - 17, cx + 17, cy + 17 }, 13);
            g.Texte(Format(L"%d", v), { cx - 20, cy - 18, cx + 20, cy + 18 }, 13.5f, auj ? 700 : 500, auj ? T.surAccent : ici ? T.texte : Fondu(T.doux, .45f), Centre);
        }
        // minuteurs : ils vivent dans l'île
        y += 252; g.Icone("horloge", x + 15, y + 17, 18, T.doux); float bx = x + 36, lw = (w - 36) / 5 - 6; const int D[] = { 5, 10, 20, 30 };
        for (int k = 0; k < 5; k++) { bool c5 = k == 4; int id = 40 + k; Rf r = Boite(bx + k * (lw + 6) + 6, y, lw, 34); float s = Sur(id); g.Plein(r, 12, T.plein); g.Plein(r, 12, Fondu(T.appui, s)); if (c5 && ChronoLa()) g.Nacre(r, 12); g.Texte(c5 ? L"Chrono" : Format(L"%d min", D[k]), r, 12.5f, 600, c5 && ChronoLa() ? T.surAccent : T.texte, Centre); int n = c5 ? 0 : D[k] * 60; Ajouter(id, r, [this, n] { if (n) MinuteurAjouter(n); else ChronoBasculer(); Cacher(); }); }
    }
};
void CalendrierSuivre() { auto v = Unique<Calendrier>(); if (v->visible) { v->Poser(v->X + v->W / 2, v->W0, v->H0 + v->HautAvis()); v->Redessiner(); } }
static void AvisRanger();
void CalendrierBasculer(int x) { auto v = Unique<Calendrier>(); if (v->visible) { v->Cacher(); return; } if (!v->Rouvrir()) return; FermerPanneaux(); AvisRanger(); AvisLire(); v->Ouvrir_(x); BarreMontrer(true); }

// ── Icônes de notification ──
struct PlateauV : Volet {
    static vector<int> Visibles() { vector<int> v; for (int i = 0; i < (int)g_plateau.size(); i++) if (!g_plateau[i].cachee && g_plateau[i].img) v.push_back(i); return v; }
    void Ouvrir_(int x) { int n = std::max(1, (int)Visibles().size()), l = (n + 4) / 5; Poser(x, 5 * 46 + 20.f, l * 46 + 20.f + 24); Montrer(!g_essai); }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 20); auto v = Visibles(); wstring bulle;
        for (int k = 0; k < (int)v.size(); k++) {
            float x = p.left + 10 + (k % 5) * 46, y = p.top + 10 + (k / 5) * 46; int id = 1 + k; g.Plein(Boite(x + 2, y + 2, 42, 42), 13, Fondu(T.plein, Sur(id)));
            auto& i = g_plateau[v[k]]; g.Image(i.img.Get(), Boite(x + 13, y + 13, 20, 20)); if (survol == id) bulle = i.infobulle;
            HWND w = i.h; UINT u = i.id; POINT q = Ecran(x + 23, y + 23);
            auto clic = [w, u, q](int b) { for (auto& i : g_plateau) if (i.h == w && i.id == u) { Icone c = i; PlateauClic(c, b, q.x, q.y); return; } };
            Ajouter(id, Boite(x, y, 46, 46), [this, clic] { clic(0); Plus_tard(150, [this] { Cacher(); }); }, [clic] { clic(1); });
        }
        size_t nl = bulle.find(L'\n'); if (nl != wstring::npos) bulle.resize(nl);
        g.Texte(v.empty() ? L"Aucune icône" : bulle, { p.left + 12, p.bottom - 32, p.right - 12, p.bottom - 8 }, 12, 500, T.doux, Centre);
    }
};
void PlateauBasculer(int x) { auto v = Unique<PlateauV>(); if (v->visible) { v->Cacher(); return; } if (!v->Rouvrir()) return; FermerPanneaux(); v->Ouvrir_(x); BarreMontrer(true); }

// ── Aperçus des fenêtres ──
struct ApercuV : Surface {
    Groupe q; vector<HTHUMBNAIL> th; bool dedans = false; int jeton = 0; static constexpr float CW = 232, CH = 172;
    void Vider() { for (auto t : th) DwmUnregisterThumbnail(t); th.clear(); }
    void Ferme() override { Vider(); ApercuEtat(false); }
    void Entre_() override { dedans = true; } void Sorti() override { dedans = false; ApercuFermer(); }
    void Go(const Groupe& g, int cx, int ht) {
        jeton++; Vider(); q = g; int n = std::max(1, (int)q.fen.size()); POINT p{ cx, ht }; auto m = MoniteurDe(p); ech = m.ech;
        int mx = std::max(1, (int)((m.r.right - m.r.left) / ech - 40) / (int)CW); if (n > mx) { n = mx; q.fen.resize(mx); }
        float w = q.fen.empty() ? 0 : n * CW + 12, hh = q.fen.empty() ? 38 : CH + 12;
        if (q.fen.empty()) { HDC d = nullptr; (void)d; w = 40.f + q.nom.size() * 8.2f; }
        int lw = (int)((w + 2 * MG) * ech), lh = (int)((hh + 2 * MG) * ech), b = (int)(MG * ech);
        Placer(std::clamp(cx - lw / 2, (int)m.r.left - b + 6, (int)m.r.right - lw + b - 6), ht - lh + b, lw, lh);
        bool deja = visible; if (deja) { propre = true; Redessiner(); Rendre(); } else { anims.clear(); Montrer(false); } ApercuEtat(true);
        for (int i = 0; i < (int)q.fen.size(); i++) {
            HTHUMBNAIL t; if (FAILED(DwmRegisterThumbnail(h, q.fen[i].h, &t))) continue; SIZE s{}; DwmQueryThumbnailSourceSize(t, &s); if (!s.cx || !s.cy) { DwmUnregisterThumbnail(t); continue; }
            float bw = CW - 24, bh = CH - 52, k = std::min(bw / s.cx, bh / s.cy), x = MG + 6 + i * CW + 12 + (bw - s.cx * k) / 2, y = MG + 6 + 38 + (bh - s.cy * k) / 2;
            DWM_THUMBNAIL_PROPERTIES d{}; d.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY; d.fVisible = TRUE; d.opacity = 255;
            d.rcDestination = { (int)(x * ech), (int)(y * ech), (int)((x + s.cx * k) * ech), (int)((y + s.cy * k) * ech) }; DwmUpdateThumbnailProperties(t, &d); th.push_back(t);
        }
    }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, q.fen.empty() ? 13.f : 20.f);
        if (q.fen.empty()) { g.Texte(q.nom, p, 13, 500, T.texte, Centre); return; }
        for (int i = 0; i < (int)q.fen.size(); i++) {
            Rf r = Boite(p.left + 6 + i * CW, p.top + 6, CW, CH); HWND w = q.fen[i].h; g.Plein({ r.left + 2, r.top, r.right - 2, r.bottom }, 15, Fondu(T.plein, std::max(Sur(1 + i), Sur(100 + i))));
            if (g.App(q.source, Boite(r.left + 13, r.top + 11, 17, 17))) {} g.Texte(q.fen[i].titre, { r.left + 38, r.top + 4, r.right - 38, r.top + 35 }, 12.5f, 500, T.texte);
            Ajouter(1 + i, r, [this, w] { Cacher(); Activer(w); });
            Rf c = Boite(r.right - 36, r.top + 6, 28, 28); g.Plein(c, 9, Fondu(T.rouge, Sur(100 + i) * .9f)); g.Icone("croix", c.left + 14, c.top + 14, 13, Entre(T.doux, C(0xFFFFFF), Sur(100 + i)), 2.2f);
            Ajouter(100 + i, c, [this, w] { PostMessageW(w, WM_SYSCOMMAND, SC_CLOSE, 0); Cacher(); });
        }
    }
};
static ApercuV* Ap() { static ApercuV* v = nullptr; if (!v) { v = new ApercuV; v->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); } return v; }
void Apercu(const Groupe& g, int cx, int haut) { Ap()->Go(g, cx, haut); }
void ApercuFermer(bool vite) { auto v = Ap(); if (!v->visible) return; if (vite) { v->Cacher(); return; } int j = ++v->jeton; Plus_tard(220, [v, j] { if (v->jeton == j && !v->dedans) v->Cacher(); }); }

// ── Volume ──
struct PastilleV : Surface {
    const char* ic = "son"; wstring t; float v = -1; int jeton = 0;
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; float r = (p.bottom - p.top) / 2; g.Ombre(p, r, 16, .3f); g.Plein(p, r, T.fond); g.Contour(p, r, T.trait);
        float cy = (p.top + p.bottom) / 2; g.Icone(ic, p.left + 26, cy, 19, T.texte);
        if (v >= 0) { float a = p.left + 48, b = p.right - 56, k = Anim(1, v, 22); g.Plein({ a, cy - 3, b, cy + 3 }, 3, T.plein); if (k > .01f) g.Nacre({ a, cy - 3, a + std::max(6.f, (b - a) * k), cy + 3 }, 3); g.Texte(t, { b, p.top, p.right - 20, p.bottom }, 13.5f, 600, T.texte, Droite); }
        else g.Texte(t, { p.left + 46, p.top, p.right - 18, p.bottom }, 13.5f, 600, T.texte);
    }
};
void Pastille(const char* ic, const wstring& t, float v) {
    if (IleDire(ic, t, v)) return;
    static PastilleV* s = nullptr; if (!s) { s = new PastilleV; s->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT); }
    POINT c; GetCursorPos(&c); auto m = MoniteurDe(c); s->ech = m.ech; s->ic = ic; s->t = t; s->v = v; int w = (int)((250 + 2 * MG) * m.ech), h = (int)((48 + 2 * MG) * m.ech);
    s->Placer((m.r.left + m.r.right - w) / 2, AncreMenu(m).bottom - h, w, h); if (s->visible) { s->propre = true; s->Redessiner(); } else s->Montrer(false);
    int j = ++s->jeton; Plus_tard(1500, [j] { if (s->jeton == j) s->Cacher(); });
}

// ── Avis (notification qui arrive) ──
struct AvisV : Surface {
    wstring app, titre, texte, source; Fn clic; int jeton = 0; bool dedans = false;
    void Entre_() override { dedans = true; } void Sorti() override { dedans = false; Bientot(1500); }
    void Bientot(int ms) { int j = ++jeton; Plus_tard(ms, [this, j] { if (jeton == j && !dedans) Cacher(); }); }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 20); g.Plein(p, 20, Fondu(T.plein, Sur(1) * .5f));
        if (g.App(source, Boite(p.left + 18, p.top + 22, 38, 38))) {} else g.Icone("cloche", p.left + 37, p.top + 41, 25, T.texte);
        g.Texte(titre, { p.left + 72, p.top + 13, p.right - 42, p.top + 37 }, 14.5f, 600, T.texte); g.Texte(texte.empty() ? app : texte, { p.left + 72, p.top + 37, p.right - 18, p.bottom - 10 }, 13, 400, T.doux, Gauche, true);
        Ajouter(1, p, [this] { Cacher(); if (clic) clic(); }); Rf c = Boite(p.right - 38, p.top + 10, 28, 28); g.Plein(c, 9, Fondu(T.plein, Sur(2))); g.Icone("croix", c.left + 14, c.top + 14, 13, T.doux, 2.2f); Ajouter(2, c, [this] { Cacher(); });
    }
};
static AvisV* g_bulle = nullptr; static void AvisRanger() { if (g_bulle && g_bulle->visible) g_bulle->Cacher(); }      // le calendrier la montre déjà
void Avis_(const wstring& app, const wstring& titre, const wstring& texte, const wstring& source, Fn clic) {
    auto m = Moniteurs()[0]; if (!R.avis || PleinEcran(m.h)) return;          // jamais par-dessus un jeu
    auto& s = g_bulle; if (Unique<Calendrier>()->visible) return; if (!s) { s = new AvisV; s->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); }
    s->app = app; s->titre = titre; s->texte = texte; s->source = source; s->clic = clic; s->ech = m.ech; int w = (int)((370 + 2 * MG) * m.ech), h = (int)((90 + 2 * MG) * m.ech);
    s->Placer(m.r.right - w + (int)((MG - 8) * m.ech), AncreMenu(m).bottom - h + (int)((MG - 4) * m.ech), w, h); if (s->visible) { s->propre = true; s->Redessiner(); } else s->Montrer(false); s->Bientot(6000);
}

// ── Alt + Tab ──
struct BasculeV : Surface {
    vector<Fen> f; int k = 0; vector<HTHUMBNAIL> th; int col = 1; static constexpr float CW = 268, CH = 200;
    void Vider() { for (auto t : th) DwmUnregisterThumbnail(t); th.clear(); } void Ferme() override { Vider(); KillTimer(h, 9); }
    void Go(bool ar) {
        FenetresRelire(); f = g_fen; if (f.empty()) return; POINT c; GetCursorPos(&c); auto m = MoniteurDe(c); ech = m.ech; float ew = (m.r.right - m.r.left) / ech, eh = (m.r.bottom - m.r.top) / ech;
        col = std::max(1, std::min((int)f.size(), (int)((ew - 120) / CW))); int mxl = std::max(1, (int)((eh - 120) / CH)); if ((int)f.size() > col * mxl) f.resize(col * mxl);
        int li = ((int)f.size() + col - 1) / col; k = ar ? (int)f.size() - 1 : f.size() > 1 ? 1 : 0; int w = (int)((col * CW + 24 + 2 * MG) * ech), hh = (int)((li * CH + 24 + 2 * MG) * ech);
        Placer((m.r.left + m.r.right - w) / 2, (m.r.top + m.r.bottom - hh) / 2, w, hh); anims.clear(); Montrer(false); SetTimer(h, 9, 15, nullptr);
        for (int i = 0; i < (int)f.size(); i++) {
            HTHUMBNAIL t; if (FAILED(DwmRegisterThumbnail(h, f[i].h, &t))) continue; SIZE s{}; DwmQueryThumbnailSourceSize(t, &s); if (!s.cx || !s.cy) { DwmUnregisterThumbnail(t); continue; }
            float bw = CW - 28, bh = CH - 58, z = std::min(bw / s.cx, bh / s.cy), x = MG + 12 + (i % col) * CW + 14 + (bw - s.cx * z) / 2, y = MG + 12 + (i / col) * CH + 42 + (bh - s.cy * z) / 2;
            DWM_THUMBNAIL_PROPERTIES d{}; d.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE; d.fVisible = TRUE; d.rcDestination = { (int)(x * ech), (int)(y * ech), (int)((x + s.cx * z) * ech), (int)((y + s.cy * z) * ech) };
            DwmUpdateThumbnailProperties(t, &d); th.push_back(t);
        }
    }
    void Choisir() { HWND w = k < (int)f.size() ? f[k].h : nullptr; Cacher(false); if (w) Activer(w); }
    LRESULT Message(UINT ms, WPARAM w, LPARAM, bool& fait) override {
        if (ms == WM_TIMER && w == 9) { fait = true; if (GetAsyncKeyState(VK_ESCAPE) < 0) Cacher(); else if (GetAsyncKeyState(VK_MENU) >= 0) Choisir(); }
        return 0;
    }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 26);
        for (int i = 0; i < (int)f.size(); i++) {
            Rf r = Boite(p.left + 12 + (i % col) * CW, p.top + 12 + (i / col) * CH, CW, CH); Rf z{ r.left + 3, r.top + 3, r.right - 3, r.bottom - 3 }; float s = Anim(500 + i, i == k ? 1.f : 0.f, 26);
            g.Plein(z, 18, Fondu(T.plein, std::max(s, Sur(1 + i) * .6f))); g.NacreContour(z, 18, s, 2); if (g.App(f[i].cle, Boite(r.left + 16, r.top + 13, 19, 19))) {}
            g.Texte(f[i].titre, { r.left + 44, r.top + 6, r.right - 14, r.top + 39 }, 13, 550, T.texte); Ajouter(1 + i, r, [this, i] { k = i; Choisir(); });
        }
    }
};
void BasculeSuivante(bool ar) {
    static BasculeV* s = nullptr; if (!s) { s = new BasculeV; s->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); }
    if (!s->visible) { FermerPanneaux(); s->Go(ar); return; } int n = (int)s->f.size(); if (n) s->k = (s->k + (ar ? n - 1 : 1)) % n; s->Redessiner();
}

// ── Photos pour les essais ──
void PhotosPanneaux(const wstring& d, int num) {
    Moniteur m = Moniteurs()[0]; (void)num;
    auto c = Unique<Controle>(); c->sons = { { L"Musique", L"", .7f, false, 0 }, { L"Navigateur", L"", .35f, false, 0 } }; c->md = { L"Titre du morceau", L"Artiste", L"", true, true };
    c->Poser(m.r.right, 372, c->Haut()); c->Photo(d + L"\\controle.png");
    g_avis = { { L"Discord", L"Nouveau message", L"On lance une partie ?", L"", L"21:04", 1 }, { L"Steam", L"Téléchargement terminé", L"Euro Truck Simulator 2", L"", L"20:51", 2 } };
    auto k = Unique<Calendrier>(); SYSTEMTIME t; GetLocalTime(&t); k->mois = t.wMonth; k->an = t.wYear; k->Poser(m.r.right, k->W0, k->H0 + k->HautAvis()); k->Photo(d + L"\\calendrier.png"); g_avis.clear();
    auto e = Unique<MenuP>(); e->e = { { "cadenas", L"Verrouiller", {} }, { "lune", L"Mettre en veille", {} }, { nullptr, L"", {} }, { "redemarrer", L"Redémarrer", {} }, { "alim", L"Arrêter", {}, true } }; e->ech = m.ech; e->Placer(0, 0, (int)((250 + 52) * m.ech), (int)((14 + 38 * 4 + 11 + 52) * m.ech)); e->Photo(d + L"\\petit.png");
}
