// Les fenêtres de Nacre : installateur, mise à jour, retrait, réglages.
#include "fenetre.h"
#include "habits.h"
#include <psapi.h>
#include <shlobj.h>
void EffacerNacre(bool); void PhotosReglages(const wstring&);
static int Boucle() { MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } return (int)m.wParam; }

// ── Installateur ──
struct Installeur : Fenetre {
    int mode = 0, page = 0; double t0 = Maintenant(), pageT = Maintenant(); float vis = 0; bool effacer = false, vivant = true; wstring etat = L"Préparation", erreur, jeu; ComPtr<ID2D1Bitmap> vitrine; bool bascule = false, habiller = true, demande = false; std::atomic<float> but{ 0 };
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
    void Coeur_() { if (demande || !habiller || CoeurLa() || !Env(L"NACRE_POSE").empty()) return; demande = true; CoeurDemander(true, h); }   // refuser n'empêche rien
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
            if (mode == 0 && !CoeurLa()) { Rf r = Boite(x, p.bottom - 52 - 112 - 68, w, 54); g.Plein(r, 16, T.carte); g.Plein(r, 16, Fondu(T.plein, Sur(22))); g.Contour(r, 16, T.trait); g.Texte(L"Police et icônes dans tout Windows", Boite(x + 18, r.top, w - 90, 54), 14, 550, T.texte); Inter(g, 22, x + w - 64, r.top + 14, habiller, {}); Ajouter(22, r, [this] { habiller = !habiller; Redessiner(); }); }
            if (jeu.empty()) { Bouton(g, 20, { x, p.bottom - 52 - 112, x + w, p.bottom - 52 - 62 }, bascule ? L"Un instant" : L"Passer à Nacre", [this] { if (bascule) return; bascule = true; Redessiner(); std::thread([this] { Coeur_(); bool ok = BasculerVersNacre(); if (ok) PostMessageW(h, WM_CLOSE, 0, 0); else PostMessageW(h, WM_APP + 31, 0, (LPARAM) new wstring(L"Windows n'a pas laissé la place. Nacre s'ouvrira à la prochaine ouverture de session.")); }).detach(); }); Bouton(g, 21, { x, p.bottom - 52 - 50, x + w, p.bottom - 52 }, L"Plus tard", [this] { Coeur_(); Cacher(); }, 1); } else Bouton(g, 21, { x, p.bottom - 52 - 50, x + w, p.bottom - 52 }, L"Fermer", [this] { Coeur_(); Cacher(); });
        } else if (page == 3) {
            Titre(g, x, y, w, L"DÉSINSTALLATION", L"Revenir à Windows ?", L"L'interface de Windows reprend sa place et Nacre est effacé."); y += 34; Rf r = Boite(x, y, w, 56); g.Plein(r, 16, T.carte); g.Plein(r, 16, Fondu(T.plein, Sur(30))); g.Contour(r, 16, T.trait); g.Texte(L"Effacer aussi mes réglages", Boite(x + 18, y, w - 90, 56), 14, 550, T.texte); Inter(g, 30, x + w - 64, y + 15, effacer, {}); Ajouter(30, r, [this] { effacer = !effacer; Redessiner(); });
            float c = (w - 14) / 2; Bouton(g, 31, { x, p.bottom - 102, x + c, p.bottom - 52 }, L"Garder Nacre", [this] { Cacher(); }, 1); Bouton(g, 32, { x + c + 14, p.bottom - 102, x + w, p.bottom - 52 }, L"Désinstaller", [this] { EffacerNacre(effacer); Cacher(); }, 2);
        } else { Titre(g, x, y, w, L"UN PROBLÈME EST SURVENU", L"Rien n'est cassé", erreur); Bouton(g, 40, { x, p.bottom - 102, x + w, p.bottom - 52 }, L"Fermer", [this] { Cacher(); }, 1); }
        if (page != 1) Croix(g, p); if (e < 1) bouge = true;
    }
};
int FenetrePose(int mode) { static Installeur i; i.mode = mode; i.Preparer(); i.Creer(WS_EX_APPWINDOW); i.Centrer(880, 580); i.Montrer(!g_essai); if (mode == 1) i.Travail(); return Boucle(); }

int PhotosPose(const wstring& d) {
    { Installeur i; i.vivant = false; i.Preparer(); i.Centrer(880, 580); i.pageT -= 9; i.Photo(d + L"\\pose-0.png"); i.page = 1; i.but = .64f; i.etat = L"Préparation des icônes"; i.Photo(d + L"\\pose-1.png"); i.page = 2; i.Photo(d + L"\\pose-2.png"); i.page = 3; i.Photo(d + L"\\pose-3.png"); }
    PhotosReglages(d); return 0;
}
