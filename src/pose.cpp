// Les fenêtres de Nacre : installateur, mise à jour, retrait, réglages.
#include "pose.h"
#include <psapi.h>
#include <shlobj.h>
void EffacerNacre(bool);
static constexpr float MG = 34;

struct Fenetre : Surface {
    bool finie = false; Fenetre() { topmost = false; } void Ferme() override { finie = true; Plus(); } static void Plus() { SetTimer(nullptr, 0, 220, [](HWND, UINT, UINT_PTR, DWORD) { PostQuitMessage(0); }); }
    bool Deplacable(float, float y) override { return y < MG + 60; }
    void Centrer(float w, float h) { auto m = Moniteurs()[0]; if (g_ecran < 0) { POINT p; GetCursorPos(&p); m = MoniteurDe(p); } ech = m.ech; int lw = (int)((w + 2 * MG) * ech), lh = (int)((h + 2 * MG) * ech); Placer((m.r.left + m.r.right - lw) / 2, (m.r.top + m.r.bottom - lh) / 2, lw, lh); }
    Rf Cadre() const { return { MG, MG, L() - MG, Ha() - MG }; }
    void Bouton(Toile& g, int id, Rf r, const wstring& t, Fn f, int style = 0, const char* ic = nullptr) {   // 0 nacre, 1 discret, 2 rouge
        float s = Sur(id), a = Anim(id + 5000, appui == id ? 1.f : 0.f, 30), d = a * 1.5f; Rf q{ r.left + d, r.top + d, r.right - d, r.bottom - d }; float ray = 15; Coul c = T.texte;
        if (style == 0) { g.Ombre(q, ray, 12 + 6 * s, .28f); g.Nacre(q, ray); g.Plein(q, ray, C(0xFFFFFF, .22f * s)); c = T.surAccent; } else if (style == 2) { g.Plein(q, ray, Entre(T.rouge, C(0xFFFFFF), .12f * s)); c = C(0xFFFFFF); if (!T.clair) c = C(0x1A0C0E); } else { g.Plein(q, ray, T.carte); g.Plein(q, ray, Fondu(T.plein, s)); g.Contour(q, ray, T.trait); }
        float w = g.Largeur(t, 14.5f, 650); if (ic) { float x = (q.left + q.right - w - 28) / 2; g.Icone(ic, x + 9, (q.top + q.bottom) / 2, 18, c, 2); g.Texte(t, { x + 28, q.top, q.right, q.bottom }, 14.5f, 650, c); } else g.Texte(t, q, 14.5f, 650, c, Centre); Ajouter(id, r, f);
    }
    void Inter(Toile& g, int id, float x, float y, bool on, Fn f) { float k = Anim(id + 5000, on ? 1.f : 0.f, 18); Rf r = Boite(x, y, 46, 26); g.Plein(r, 13, T.appui); if (k > .01f) g.Nacre(r, 13, k); float cx = x + 13 + 20 * k; g.Ombre({ cx - 9, y + 4, cx + 9, y + 22 }, 9, 4, .3f); g.Plein({ cx - 9, y + 4, cx + 9, y + 22 }, 9, C(0xFFFFFF)); (void)f; }
    void Croix(Toile& g, Rf p) { Rf r = Boite(p.right - 50, p.top + 14, 36, 36); float s = Sur(9001); g.Plein(r, 12, Fondu(T.plein, s)); g.Icone("croix", r.left + 18, r.top + 18, 15, T.doux, 2.1f); Ajouter(9001, r, [this] { Cacher(); }); }
    void Touche(UINT k) override { if (k == VK_F4) Cacher(); }
};
static int Boucle() { MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } return (int)m.wParam; }

// ── Installateur ──
struct Installeur : Fenetre {
    int mode = 0, page = 0; double t0 = Maintenant(), pageT = Maintenant(); float vis = 0; bool effacer = false, vivant = true; wstring etat = L"Préparation", erreur, jeu; ComPtr<ID2D1Bitmap> vitrine; bool bascule = false; std::atomic<float> but{ 0 };
    const wchar_t* Nom() override { return L"Installation de Nacre"; }
    void Aller(int p) { page = p; pageT = Maintenant(); for (auto i = anims.begin(); i != anims.end();) i = i->first < 9000 ? anims.erase(i) : std::next(i); Redessiner(); }
    void Preparer() { vector<uint32_t> px(760 * 900); FondNacre(T.clair ? L"perle" : L"abysse", 760, 900, px.data()); vitrine = BitmapDe(px.data(), 760, 900); if (mode == 2) page = 3; if (mode == 1) page = 1; }
    void Travail() {
        SetTimer(h, 21, 100, nullptr); std::thread([this] {
            CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); auto pas = [&](float p, const wchar_t* t) { wstring s = t; but = p; PostMessageW(h, WM_APP + 30, 0, (LPARAM) new wstring(s)); Sleep(260); };
            auto suivre = [&](const wstring& a, float de, float a2) { HANDLE p = Lancer(a); if (!p) return; float k = de; while (WaitForSingleObject(p, 120) == WAIT_TIMEOUT) { k += (a2 - k) * .06f; but = k; } CloseHandle(p); but = a2; };
            pas(.06f, L"Copie de Nacre"); wstring e = PoserFichiers(); if (!e.empty()) { PostMessageW(h, WM_APP + 31, 0, (LPARAM) new wstring(e)); return; }
            if (mode == 0) {
                pas(.15f, L"Recherche de tes apps"); suivre(L"--catalogue", .15f, .34f); Epingles(); R.Ecrire(); pas(.36f, L"Préparation des icônes"); wstring l; for (auto& c : Couper(Utf16(LireFichier(Donnees() + L"\\catalogue.txt")), L'\n')) { auto x = Couper(c, L'\t'); if (x.size() > 2) l += L"app:" + x[1] + L"\n"; } wstring f = Donnees() + L"\\icones\\pose.txt"; EcrireFichier(f, Utf8(l)); suivre(L"--icones \"" + f + L"\"", .36f, .70f);
                pas(.72f, L"Polissage du fond"); std::map<std::pair<int, int>, bool> fait; for (auto& m : Moniteurs()) { int w = m.r.right - m.r.left, ht = m.r.bottom - m.r.top; if (R.fond == L"windows" || fait[{ w, ht }]) continue; fait[{ w, ht }] = true; wstring s = Donnees() + Format(L"\\fonds\\%016llx-%dx%d.bgra", Empreinte(R.fond), w, ht); if (!Existe(s)) suivre(L"--fond \"" + R.fond + L"\"" + Format(L" %d %d ", w, ht) + L"\"" + s + L"\"", but, .92f); }
                pas(.95f, L"Remplacement de l'interface de Windows"); if (Env(L"NACRE_POSE").empty()) PoserShell(true);
            } else { wstring av = RegLire(HKEY_CURRENT_USER, CLE_NACRE, L"Version"); pas(.6f, L"Relance de l'interface"); if (EnMarche()) { ArreterInterface(SORTIE_RELANCE); for (int i = 0; i < 80 && !EnMarche(); i++) Sleep(100); } }
            if (Env(L"NACRE_POSE").empty()) RegEcrire(HKEY_CURRENT_USER, CLE_NACRE, L"Version", NACRE_VERSION); pas(1, L"Terminé"); Sleep(450); PostMessageW(h, WM_APP + 32, 0, 0); CoUninitialize();
        }).detach();
    }
    static void Epingles() {                        // reprend les épingles de la barre de Windows
        if (!R.epingles.empty()) return; vector<vector<wstring>> c; for (auto& l : Couper(Utf16(LireFichier(Donnees() + L"\\catalogue.txt")), L'\n')) { auto x = Couper(l, L'\t'); if (x.size() > 2) c.push_back(x); } auto mettre = [&](const wstring& n) { for (auto& x : c) if (!_wcsicmp(x[0].c_str(), n.c_str())) { if (std::find(R.epingles.begin(), R.epingles.end(), x[1]) == R.epingles.end()) R.epingles.push_back(x[1]); return true; } return false; };
        wstring d = Env(L"APPDATA") + L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar"; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*.lnk").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { wstring n = f.cFileName; n.resize(n.size() - 4); mettre(n); } while (FindNextFileW(h, &f) && R.epingles.size() < 12); FindClose(h); }
        if (R.epingles.size() < 3) for (auto n : { L"Explorateur de fichiers", L"File Explorer", L"Google Chrome", L"Microsoft Edge", L"Terminal", L"Steam", L"Discord", L"Spotify", L"Paramètres", L"Settings" }) if (R.epingles.size() < 8) mettre(n);
    }
    LRESULT Message(UINT m, WPARAM w, LPARAM l, bool& f) override {
        if (m == WM_APP + 30 || m == WM_APP + 31) { auto s = (wstring*)l; if (m == WM_APP + 30) etat = *s; else { erreur = *s; Aller(4); } delete s; f = true; Redessiner(); } else if (m == WM_APP + 32) { f = true; if (mode == 1) Cacher(); else { jeu = JeuEnCours(); Aller(2); } } else if (m == WM_TIMER && w == 21) { f = true; if (page != 1) KillTimer(h, 21); } return 0;
    }
    void Vitrine(Toile& g, Rf p) {
        float t = (float)(Maintenant() - t0); Rf v{ p.left, p.top, p.left + 350, p.bottom }; ComPtr<ID2D1Factory> f; g.rt->GetFactory(&f); ComPtr<ID2D1RoundedRectangleGeometry> geo; f->CreateRoundedRectangleGeometry({ { p.left, p.top, p.left + 400, p.bottom }, 26, 26 }, &geo); ComPtr<ID2D1Layer> la; g.rt->CreateLayer(&la); g.Decouper(v); g.rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), geo.Get()), la.Get());
        float dx = sinf(t * .17f) * 90 - 190, dy = cosf(t * .13f) * 90 - 160; g.Image(vitrine.Get(), Boite(p.left + dx, p.top + dy, 760, 900)); Coul n = T.clair ? C(0xFFFFFF) : C(0x05070C); g.Plein(v, 0, Fondu(n, .16f)); g.rt->PopLayer(); g.FinDecouper();
        float cx = (v.left + v.right) / 2, cy = p.top + 210 + sinf(t * 1.1f) * 5; g.Halo(cx, cy, 150, Fondu(T.acc[1], T.clair ? .5f : .28f)); g.Symbole(cx, cy, 118, 1, t * .35f); g.Texte(L"Nacre", { v.left, cy + 84, v.right, cy + 140 }, 40, 650, T.texte, Centre); g.Texte(L"Windows, réécrit.", { v.left, cy + 138, v.right, cy + 166 }, 15, 400, Entre(T.doux, T.texte, .45f), Centre); g.Texte(wstring(L"Version ") + NACRE_VERSION, { v.left, p.bottom - 48, v.right, p.bottom - 22 }, 12, 500, T.doux, Centre);
        for (int i = 0; i < 26; i++) { float a = .5f + .5f * sinf(t * (.6f + i % 5 * .23f) + i * 1.7f), x = v.left + fmodf(i * 97.3f, 340) + 5, y = p.top + fmodf(i * 151.7f, p.bottom - p.top - 20) + 10, r = .7f + i % 3 * .45f; g.Plein({ x - r, y - r, x + r, y + r }, r, Fondu(T.acc[i % 4], .12f + .55f * a)); } bouge = vivant;
    }
    void Titre(Toile& g, float x, float& y, float w, const wchar_t* sur, const wstring& t, const wstring& s) { g.Texte(sur, { x, y, x + w, y + 20 }, 11.5f, 700, (T.clair ? T.doux : T.acc[1])); g.Texte(t, { x - 1, y + 22, x + w, y + 66 }, 29, 650, T.texte); y += 72; if (!s.empty()) { float ht = g.Hauteur(s, 14.5f, 400, w); g.Texte(s, { x, y, x + w, y + ht + 4 }, 14.5f, 400, T.doux, Gauche, true); y += ht; } }
    void Peindre(Toile& g) override {
        Rf p = Cadre(); g.Ombre(p, 26, 30, T.clair ? .22f : .5f); g.Plein(p, 26, T.fond); Vitrine(g, p); g.Contour(p, 26, T.trait);
        float e = 1 - powf(1 - std::min(1.f, (float)(Maintenant() - pageT) / .42f), 3), x = p.left + 350 + 52 + 18 * (1 - e), w = p.right - 52 - (p.left + 350 + 52), y = p.top + 62;
        if (page == 0) {
            Titre(g, x, y, w, L"INSTALLATION", EstShell() ? L"Mettre à jour Nacre" : L"Bienvenue dans Nacre", L"Une interface neuve à la place de celle de Windows."); y += 30;
            struct { const char* i; const wchar_t *a, *b; } l[] = { { "grille", L"Tout est redessiné", L"Barre, menu, bureau, notifications, Alt+Tab." }, { "taches", L"Bien plus légère", L"Un seul programme natif, sans carte graphique." }, { "retour", L"Réversible", L"Windows revient en un clic, à tout moment." } };
            for (auto& q : l) { g.Plein(Boite(x, y, 44, 44), 14, T.carte); g.Contour(Boite(x, y, 44, 44), 14, T.trait); g.Icone(q.i, x + 22, y + 22, 20, (T.clair ? T.doux : T.acc[1])); g.Texte(q.a, Boite(x + 60, y, w - 60, 23), 14.5f, 600, T.texte); g.Texte(q.b, Boite(x + 60, y + 22, w - 60, 22), 13, 400, T.doux); y += 60; } y += 10;
            auto choix = [&](int id, float cx, float lw, const wchar_t* t, bool on, Fn f) { Rf r = Boite(cx, y, lw, 42); float k = Anim(id + 5000, on ? 1.f : 0.f); g.Plein(r, 14, T.carte); g.Plein(r, 14, Fondu(T.plein, Sur(id))); g.Contour(r, 14, T.trait); if (k > .01f) g.NacreContour(r, 14, k, 1.8f); g.Texte(t, r, 13.5f, 600, Entre(T.doux, T.texte, k), Centre); Ajouter(id, r, f); };
            float c = (w - 24) / 3; auto th = [this](const wchar_t* n, const wchar_t* f) { R.theme = n; if (R.fond.rfind(L"nacre:", 0) == 0) R.fond = f; T.Charger(); Preparer(); Redessiner(); }; choix(1, x, c, L"Nuit", R.theme != L"perle", [th] { th(L"nuit", L"nacre:abysse"); }); choix(2, x + c + 12, c, L"Perle", R.theme == L"perle", [th] { th(L"perle", L"nacre:perle"); }); choix(3, x + 2 * c + 24, c, L"Mon fond", R.fond == L"windows", [this] { R.fond = R.fond == L"windows" ? (R.theme == L"perle" ? L"nacre:perle" : L"nacre:abysse") : L"windows"; Redessiner(); });
            Bouton(g, 10, { x, p.bottom - 52 - 50, x + w, p.bottom - 52 }, EstShell() ? L"Mettre à jour" : L"Installer Nacre", [this] { Aller(1); Travail(); });
        } else if (page == 1) {
            Titre(g, x, y, w, mode == 1 ? L"MISE À JOUR" : L"INSTALLATION EN COURS", mode == 1 ? wstring(L"Nacre ") + NACRE_VERSION : L"Mise en place", L""); vis += (but - vis) * (1 - expf(-7 * (float)dt)); y += 64; wstring n = Format(L"%d", (int)roundf(vis * 100)); g.Texte(n, Boite(x - 4, y, w, 92), 84, 650, T.texte); g.Texte(L"%", Boite(x + 4 + g.Largeur(n, 84, 650), y + 34, 60, 50), 30, 400, T.doux); y += 116;
            g.Plein(Boite(x, y, w, 10), 5, T.plein); if (vis > .01f) { Rf b = Boite(x, y, std::max(10.f, w * vis), 10); g.Ombre(b, 5, 10, .2f); g.Nacre(b, 5); g.Decouper(b); float sx = x + fmodf((float)(Maintenant() - t0) * 260, w + 160) - 80; g.Halo(sx, y + 5, 70, C(0xFFFFFF, .55f)); g.FinDecouper(); } g.Texte(etat, Boite(x, y + 24, w, 26), 14, 500, T.doux); bouge = vivant;
        } else if (page == 2) {
            float k = std::min(1.f, (float)(Maintenant() - pageT) / .5f), z = 1 + 2.2f * powf(k - 1, 3) + 1.2f * powf(k - 1, 2); g.Halo(x + 42, y + 42, 90, Fondu(T.acc[2], .35f)); g.Nacre({ x + 42 - 34 * z, y + 42 - 34 * z, x + 42 + 34 * z, y + 42 + 34 * z }, 34 * z); g.Icone("verif", x + 42, y + 43, 38 * z, T.surAccent, 2.6f); y += 118;
            Titre(g, x, y, w, L"TERMINÉ", L"Nacre est prêt", !jeu.empty() ? L"Un jeu est ouvert. Nacre prendra la place de Windows à ta prochaine ouverture de session." : L"Passe à Nacre tout de suite, sans fermer tes apps, ou à ta prochaine ouverture de session.");
            if (jeu.empty()) { Bouton(g, 20, { x, p.bottom - 52 - 112, x + w, p.bottom - 52 - 62 }, bascule ? L"Un instant" : L"Passer à Nacre", [this] { if (bascule) return; bascule = true; Redessiner(); std::thread([this] { bool ok = BasculerVersNacre(); if (ok) PostMessageW(h, WM_CLOSE, 0, 0); else PostMessageW(h, WM_APP + 31, 0, (LPARAM) new wstring(L"Windows n'a pas laissé la place. Nacre s'ouvrira à la prochaine ouverture de session.")); }).detach(); }); Bouton(g, 21, { x, p.bottom - 52 - 50, x + w, p.bottom - 52 }, L"Plus tard", [this] { Cacher(); }, 1); } else Bouton(g, 21, { x, p.bottom - 52 - 50, x + w, p.bottom - 52 }, L"Fermer", [this] { Cacher(); });
        } else if (page == 3) {
            Titre(g, x, y, w, L"DÉSINSTALLATION", L"Revenir à Windows ?", L"L'interface de Windows reprend sa place et Nacre est effacé."); y += 34; Rf r = Boite(x, y, w, 56); g.Plein(r, 16, T.carte); g.Plein(r, 16, Fondu(T.plein, Sur(30))); g.Contour(r, 16, T.trait); g.Texte(L"Effacer aussi mes réglages", Boite(x + 18, y, w - 90, 56), 14, 550, T.texte); Inter(g, 30, x + w - 64, y + 15, effacer, {}); Ajouter(30, r, [this] { effacer = !effacer; Redessiner(); });
            float c = (w - 14) / 2; Bouton(g, 31, { x, p.bottom - 102, x + c, p.bottom - 52 }, L"Garder Nacre", [this] { Cacher(); }, 1); Bouton(g, 32, { x + c + 14, p.bottom - 102, x + w, p.bottom - 52 }, L"Désinstaller", [this] { EffacerNacre(effacer); Cacher(); }, 2);
        } else { Titre(g, x, y, w, L"UN PROBLÈME EST SURVENU", L"Rien n'est cassé", erreur); Bouton(g, 40, { x, p.bottom - 102, x + w, p.bottom - 52 }, L"Fermer", [this] { Cacher(); }, 1); }
        if (page != 1) Croix(g, p); if (e < 1) bouge = true;
    }
};
int FenetrePose(int mode) { static Installeur i; i.mode = mode; i.Preparer(); i.Creer(WS_EX_APPWINDOW); i.Centrer(880, 580); i.Montrer(!g_essai); if (mode == 1) i.Travail(); return Boucle(); }

// ── Réglages ──
static void Prevenir() { if (HWND n = FindWindowW(L"Nacre.Noyau", nullptr)) PostMessageW(n, WM_APP + 21, 0, 0); }
struct Reglage : Fenetre {
    int page = 0; ComPtr<ID2D1Bitmap> fonds[6]; std::wstring info; bool cherche = false; const wchar_t* Nom() override { return L"Réglages de Nacre"; }
    static constexpr const wchar_t* NOMS[6] = { L"abysse", L"perle", L"aurore", L"lagon", L"encre", L"braise" }; static constexpr const wchar_t* BEAUX[6] = { L"Abysse", L"Perle", L"Aurore", L"Lagon", L"Encre", L"Braise" };
    void Preparer() { for (int i = 0; i < 6; i++) { vector<uint32_t> px(320 * 180); FondNacre(NOMS[i], 320, 180, px.data()); fonds[i] = BitmapDe(px.data(), 320, 180); } }
    void Change() { R.Ecrire(); T.Charger(); Prevenir(); Redessiner(); }
    float Ligne(Toile& g, float x, float y, float w, const wchar_t* t) { Rf r = Boite(x, y, w, 60); g.Plein(r, 17, T.carte); g.Contour(r, 17, T.trait); g.Texte(t, Boite(x + 20, y, w - 200, 60), 14.5f, 550, T.texte); return y + 70; }
    float Oui(Toile& g, int id, float x, float y, float w, const wchar_t* t, bool& v) { float n = Ligne(g, x, y, w, t); g.Plein(Boite(x, y, w, 60), 17, Fondu(T.plein, Sur(id) * .6f)); Inter(g, id, x + w - 66, y + 17, v, {}); bool* p = &v; Ajouter(id, Boite(x, y, w, 60), [this, p] { *p = !*p; Change(); }); return n; }
    float Segment(Toile& g, int id, float x, float y, float w, const wchar_t* t, vector<const wchar_t*> o, int v, std::function<void(int)> f) {
        float n = Ligne(g, x, y, w, t), lw = 92, tot = lw * o.size() + 6, sx = x + w - tot - 14; g.Plein(Boite(sx, y + 11, tot, 38), 13, T.plein); float k = Anim(id + 5000, (float)v, 18); g.Nacre(Boite(sx + 3 + k * lw, y + 14, lw, 32), 10.5f);
        for (int i = 0; i < (int)o.size(); i++) { Rf r = Boite(sx + 3 + i * lw, y + 14, lw, 32); g.Texte(o[i], r, 13, 600, Entre(T.surAccent, Entre(T.doux, T.texte, Sur(id + i)), std::min(1.f, fabsf(k - i))), Centre); Ajouter(id + i, r, [f, i] { f(i); }); } return n;
    }
    void Peindre(Toile& g) override {
        Rf p = Cadre(); g.Ombre(p, 26, 30, T.clair ? .22f : .5f); g.Plein(p, 26, T.fond); g.Contour(p, 26, T.trait); float bx = p.left + 18, y = p.top + 24; g.Symbole(bx + 24, y + 16, 30); g.Texte(L"Nacre", Boite(bx + 50, y - 2, 140, 36), 19, 650, T.texte); y += 62;
        struct { const char* i; const wchar_t* t; } m[] = { { "soleil", L"Apparence" }, { "fenetre", L"Barre" }, { "image", L"Fond d'écran" }, { "ecran", L"Système" }, { "info", L"À propos" } }; float py = Anim(1, (float)page, 20); g.Plein(Boite(bx, y + py * 48, 186, 44), 14, T.plein); g.Nacre(Boite(bx, y + py * 48 + 13, 3, 18), 1.5f);
        for (int i = 0; i < 5; i++) { Rf r = Boite(bx, y + i * 48, 186, 44); g.Plein(r, 14, Fondu(T.plein, Sur(10 + i) * .6f)); Coul c = i == page ? T.texte : T.doux; g.Icone(m[i].i, bx + 25, y + i * 48 + 22, 18, c); g.Texte(m[i].t, Boite(bx + 48, y + i * 48, 130, 44), 14, 600, c); Ajouter(10 + i, r, [this, i] { page = i; Redessiner(); }); }
        float x = p.left + 246, w = p.right - 30 - x; g.Texte(m[page].t, { x, p.top + 24, x + w, p.top + 62 }, 25, 650, T.texte); y = p.top + 88;
        if (page == 0) {
            float c = (w - 14) / 2; const wchar_t* th[] = { L"nuit", L"perle" }; const wchar_t* tn[] = { L"Nuit", L"Perle" }; for (int i = 0; i < 2; i++) { Rf r = Boite(x + i * (c + 14), y, c, 190); bool on = (R.theme == L"perle") == (i == 1); unsigned f = i ? 0xF7F5F4 : 0x0C0E13; ComPtr<ID2D1Bitmap>& b = fonds[i]; g.Plein(r, 19, T.carte); g.Decouper({ r.left + 8, r.top + 8, r.right - 8, r.top + 142 }); float iw = c - 16; g.Image(b.Get(), Boite(r.left + 8, r.top + 8, iw, iw * 9 / 16)); g.Plein(Boite(r.left + c / 2 - 62, r.top + 112, 124, 20), 8, C(f)); for (int k = 0; k < 5; k++) g.Plein(Boite(r.left + c / 2 - 45 + k * 20, r.top + 117, 10, 10), 3.5f, T.acc[k % 4]); g.Plein(Boite(r.left + c / 2 - 62, r.top + 32, 124, 72), 10, C(f)); g.FinDecouper(); g.Contour(r, 19, T.trait); float k = Anim(520 + i, on ? 1.f : 0.f); if (k > .01f) g.NacreContour(r, 19, k, 2); g.Texte(tn[i], { r.left, r.top + 146, r.right, r.bottom - 4 }, 14, 600, T.texte, Centre); wstring n = th[i]; Ajouter(20 + i, r, [this, n] { R.theme = n; Change(); }); } y += 206;
            static const wchar_t* an[] = { L"nacre", L"corail", L"menthe", L"ciel", L"citron", L"craie" }; Ligne(g, x, y, w, L"Reflet"); wstring av = R.accent; for (int i = 0; i < 6; i++) { float cx = x + w - 34 - (5 - i) * 44; R.accent = an[i]; T.Charger(); float s = Sur(30 + i); g.Nacre({ cx - 13 - s, y + 17 - s, cx + 13 + s, y + 43 + s }, 14 + s); if (av == an[i]) g.NacreContour({ cx - 18, y + 12, cx + 18, y + 48 }, 18, 1, 2); wstring n = an[i]; Ajouter(30 + i, Boite(cx - 20, y + 8, 40, 44), [this, n] { R.accent = n; Change(); }); } R.accent = av; T.Charger();
        } else if (page == 1) {
            y = Segment(g, 40, x, y, w, L"Taille", { L"Fine", L"Normale", L"Grande" }, R.taille < 45 ? 0 : R.taille < 52 ? 1 : 2, [this](int i) { R.taille = i == 0 ? 42 : i == 1 ? 48 : 56; Change(); }); y = Segment(g, 50, x, y, w, L"Autres écrans", { L"Complète", L"Simple", L"Aucune" }, R.autres == L"simple" ? 1 : R.autres == L"aucune" ? 2 : 0, [this](int i) { R.autres = i == 0 ? L"complete" : i == 1 ? L"simple" : L"aucune"; Change(); }); y = Oui(g, 60, x, y, w, L"Masquage automatique", R.cacher); y = Oui(g, 61, x, y, w, L"Afficher les secondes", R.secondes);
        } else if (page == 2) {
            float c = (w - 28) / 3, ht = c * 9 / 16; for (int i = 0; i < 6; i++) { Rf r = Boite(x + (i % 3) * (c + 14), y + (i / 3) * (ht + 44), c, ht); wstring n = wstring(L"nacre:") + NOMS[i]; bool on = R.fond == n; float s = Sur(70 + i); ComPtr<ID2D1BitmapBrush> b; g.rt->CreateBitmapBrush(fonds[i].Get(), &b); b->SetTransform(D2D1::Matrix3x2F::Scale(c / 320, ht / 180) * D2D1::Matrix3x2F::Translation(r.left, r.top)); g.rt->FillRoundedRectangle({ r, 15, 15 }, b.Get()); g.Plein(r, 15, C(0xFFFFFF, .08f * s)); g.Contour(r, 15, T.trait); float k = Anim(570 + i, on ? 1.f : 0.f); if (k > .01f) g.NacreContour({ r.left - 3, r.top - 3, r.right + 3, r.bottom + 3 }, 18, k, 2); g.Texte(BEAUX[i], { r.left + 2, r.bottom + 6, r.right, r.bottom + 30 }, 13, 600, on ? T.texte : T.doux); Ajouter(70 + i, r, [this, n] { R.fond = n; Change(); }); } y += 2 * (ht + 44) + 6;
            float d = (w - 14) / 2; Bouton(g, 80, Boite(x, y, d, 48), L"Choisir une image", [this] { Image(); }, 1, "image"); Bouton(g, 81, Boite(x + d + 14, y, d, 48), L"Fond de Windows", [this] { R.fond = L"windows"; Change(); }, 1, "ecran");
        } else if (page == 3) {
            y = Oui(g, 90, x, y, w, L"Notifications", R.avis); y = Oui(g, 91, x, y, w, L"Icônes du bureau", R.icones); y = Oui(g, 92, x, y, w, L"Mises à jour automatiques", R.maj); float d = (w - 14) / 2; y += 8; Bouton(g, 93, Boite(x, y, d, 48), L"Relancer Nacre", [] { ArreterInterface(SORTIE_RELANCE); }, 1, "redemarrer"); Bouton(g, 94, Boite(x + d + 14, y, d, 48), L"Interface de Windows", [this] { if (JeuEnCours().empty()) { Outil(L"--windows"); Cacher(); } }, 1, "retour");
            wstring s = EstShell() ? L"Nacre ouvre ta session" : L"Windows ouvre ta session"; y += 62; float n = Ligne(g, x, y, w, L"Ouvrir ma session avec Nacre"); (void)n; g.Plein(Boite(x, y, w, 60), 17, Fondu(T.plein, Sur(95) * .6f)); Inter(g, 95, x + w - 66, y + 17, EstShell(), {}); Ajouter(95, Boite(x, y, w, 60), [this] { PoserShell(!EstShell()); Redessiner(); });
        } else {
            g.Halo(x + w / 2, y + 90, 150, Fondu(T.acc[1], .22f)); g.Symbole(x + w / 2, y + 86, 104, 1, .4f); g.Texte(wstring(L"Nacre ") + NACRE_VERSION, { x, y + 156, x + w, y + 194 }, 23, 650, T.texte, Centre); SIZE_T mo = 0; if (HWND n = FindWindowW(L"Nacre.Noyau", nullptr)) { DWORD pid; GetWindowThreadProcessId(n, &pid); if (HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { PROCESS_MEMORY_COUNTERS_EX c{ sizeof c }; GetProcessMemoryInfo(q, (PROCESS_MEMORY_COUNTERS*)&c, sizeof c); mo = c.PrivateUsage; CloseHandle(q); } } if (mo) g.Texte(Format(L"%.0f Mo de mémoire", mo / 1048576.), { x, y + 194, x + w, y + 220 }, 14, 500, T.doux, Centre);
            Bouton(g, 99, Boite(x + w / 2 - 140, y + 246, 280, 50), cherche ? L"Recherche" : info.empty() ? L"Chercher une mise à jour" : info, [this] { if (cherche) return; if (info.rfind(L"Installer", 0) == 0) { Outil(L"--maj-poser"); Cacher(); return; } cherche = true; Redessiner(); std::thread([this] { int r = MajChercher(true); info = r == 0 ? L"Installer la mise à jour" : r == 1 ? L"Nacre est à jour" : L"GitHub ne répond pas"; cherche = false; PostMessageW(h, WM_APP + 40, 0, 0); }).detach(); }, 1, "maj");
        }
        Croix(g, p);
    }
    LRESULT Message(UINT m, WPARAM, LPARAM, bool& f) override { if (m == WM_APP + 40) { f = true; Redessiner(); } return 0; }
    void Image() { ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return; COMDLG_FILTERSPEC f{ L"Images", L"*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.heic" }; d->SetFileTypes(1, &f); ComPtr<IShellItem> i; PWSTR p = nullptr; if (SUCCEEDED(d->Show(h)) && SUCCEEDED(d->GetResult(&i)) && SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) { R.fond = p; CoTaskMemFree(p); Change(); } }
};
int FenetreReglages(const wstring& pg) { static Reglage r; r.page = pg == L"fond" ? 2 : 0; r.Preparer(); r.Creer(WS_EX_APPWINDOW); r.Centrer(860, 580); r.Montrer(!g_essai); return Boucle(); }

int PhotosPose(const wstring& d) {
    { Installeur i; i.vivant = false; i.Preparer(); i.Centrer(880, 580); i.pageT -= 9; i.Photo(d + L"\\pose-0.png"); i.page = 1; i.but = .64f; i.etat = L"Préparation des icônes"; i.Photo(d + L"\\pose-1.png"); i.page = 2; i.Photo(d + L"\\pose-2.png"); i.page = 3; i.Photo(d + L"\\pose-3.png"); }
    { Reglage r; r.Preparer(); r.Centrer(860, 580); for (int k = 0; k < 5; k++) { r.page = k; r.Photo(d + Format(L"\\reglages-%d.png", k)); } } return 0;
}
