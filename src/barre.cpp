// La barre : trois îlots posés sur chaque écran.
#include "pochettes.h"
#include <shlobj.h>

struct Barre;
static vector<std::unique_ptr<Barre>> g_barres;
static double g_force = 0;                       // jusqu'à quand la barre reste devant un jeu
static bool g_accueil = false;                   // une icône du bureau est en l'air
vector<wstring> FichiersDans(IDataObject* d);

struct Bord : Surface {                          // fine bande au bas de l'écran, réveille la barre rangée
    Barre* b = nullptr;
    void Peindre(Toile& g) override { g.Plein(Boite(0, 0, L(), Ha()), 0, C(0, .01f)); }
    void Entre_() override;
};

struct DepotBarre : IDropTarget {                // la barre et sa bande de réveil reçoivent ensemble
    Barre* b = nullptr; ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    HRESULT __stdcall DragEnter(IDataObject*, DWORD, POINTL, DWORD*) override; HRESULT __stdcall DragOver(DWORD, POINTL, DWORD*) override; HRESULT __stdcall DragLeave() override; HRESULT __stdcall Drop(IDataObject*, DWORD, POINTL, DWORD*) override;
};

struct Barre : Surface {
    DepotBarre depot; vector<wstring> recus; bool porte = false; int trou = -1, porteJ = 0; float porteX = 0; double porteT = 0;      // fichiers tenus au-dessus, et la place qui s'ouvre pour eux
    ~Barre() override { if (h) RevokeDragDrop(h); if (bord.h) RevokeDragDrop(bord.h); }
    Moniteur m; bool pleinEcran = false, rangee = false; Bord bord;
    float glisse = 0;                            // 0 posée, 1 rangée
    int prisId = 0; float prisX = 0, prisD = 0, fixeX = 0; double fixeT = 0; bool tire = false, seul = false; wstring prisCle, fus; double fusDep = 0;   // app sur laquelle on s'arrête : elles formeront un dossier
    struct Casier { int id; wstring cle, gr; bool ep, poch; float x, c; }; vector<Casier> casiers; float iy = 0;
    double survolDepuis = 0; int survolId = 0;
    const wchar_t* Nom() override { return L"Barre Nacre"; }
    float Taille() const { return (float)R.taille; }

    void Poser(const Moniteur& mo) {
        m = mo; ech = m.ech;
        int h = (int)((Taille() + 20) * ech);
        Placer(m.r.left, m.r.bottom - h, m.r.right - m.r.left, h);
        if (!g_essai) {
            RECT t = m.r; if (!R.cacher) t.bottom -= (int)((Taille() + 10) * ech);
            if (!EqualRect(&t, &m.travail)) SystemParametersInfoW(SPI_SETWORKAREA, 0, &t, SPIF_SENDCHANGE);
        }
        bord.b = this; bord.ech = ech; bord.Placer(m.r.left, m.r.bottom - 2, W, 2);
    }
    bool Complete() const { return m.principal || R.autres == L"complete"; }

    void Peindre(Toile& g) override {
        float t = Taille(), w = L(), y = Ha() - t - 6 + (t + 14) * Anim(900001, rangee ? 1.f : 0.f, 16), ray = t * .36f;
        auto ilot = [&](Rf r) {
            g.Ombre(r, ray, 7, T.clair ? .10f : .26f);
            g.Plein(r, ray, T.fond); g.Contour(r, ray, T.trait);
        };
        if (porte || (g_accueil && !R.cacher)) g.Plein({ 0, Ha() - t - 12, w, Ha() }, 0, C(0, .01f));      // jusqu'au bord : on peut lâcher sans viser
        // ── Îlot de gauche : le symbole ──
        float bx = 8;
        if (Complete()) {
            Rf r = Boite(bx, y, t, t); ilot(r);
            float s = Sur(1);
            g.Plein(Boite(bx + 4, y + 4, t - 8, t - 8), ray - 3, Fondu(T.plein, s));
            g.Symbole(bx + t / 2, y + t / 2, t * (.46f + .05f * s), 1, s * .9f);
            Ajouter(1, r, [this] { MenuBasculer(); }, [this] { MenuSysteme(); });
        }
        // ── Îlot de droite : état et heure ──
        SYSTEMTIME st; GetLocalTime(&st);
        wstring he = R.secondes ? Format(L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond) : Format(L"%02d:%02d", st.wHour, st.wMinute);
        static const wchar_t* J[] = { L"dim.", L"lun.", L"mar.", L"mer.", L"jeu.", L"ven.", L"sam." };
        static const wchar_t* M[] = { L"janv.", L"févr.", L"mars", L"avr.", L"mai", L"juin", L"juil.", L"août", L"sept.", L"oct.", L"nov.", L"déc." };
        wstring da = Format(L"%s %d %s", J[st.wDayOfWeek], st.wDay, M[st.wMonth - 1]);
        float lh = g.Largeur(he, 14.5f, 600), ld = g.Largeur(da, 12.5f, 400), hw = lh + ld + 34;
        float dw = Complete() ? hw + 40 + 74 : hw, dx = w - 8 - dw;
        Rf d = Boite(dx, y, dw, t); ilot(d);
        float px = dx;
        auto touche = [&](int id, float lw, Fn a, Fn b = {}) {
            Rf z = Boite(px, y, lw, t); g.Plein(Boite(px + 4, y + 4, lw - 8, t - 8), ray - 3, Fondu(T.plein, Sur(id))); Ajouter(id, z, a, b); px += lw; return z;
        };
        if (Complete()) {
            float cx = px; touche(2, 40, [this, cx] { PlateauBasculer(Ecran(cx + 20, 0).x); });
            g.Icone("haut", cx + 20, y + t / 2, 17, T.doux);
            float vx = px; touche(3, 74, [this, vx] { VoletBasculer(Ecran(vx + 37, 0).x); });
            g.Icone(g_reseau == 0 ? "horsligne" : g_reseau == 2 ? "wifi" : "filaire", vx + 24, y + t / 2, 17, T.texte, 1.6f);
            float v = Volume(); g.Icone(Muet() || v < .005f ? "muet" : v < .5f ? "sonbas" : "son", vx + 50, y + t / 2, 17, T.texte, 1.6f);
        }
        float kx = px; touche(4, hw, [this, kx, hw] { CalendrierBasculer(Ecran(kx + hw / 2, 0).x); });
        g.Texte(he, Boite(kx + 14, y, lh + 2, t), 14.5f, 600, T.texte);
        g.Texte(da, Boite(kx + 14 + lh + 8, y, ld + 2, t), 12.5f, 400, T.doux);
        if (!g_avis.empty()) g.Nacre(Boite(kx + hw - 9, y + 9, 5, 5), 2.5f);

        // ── Îlot du centre : les apps ──
        auto gr = Groupes(Complete() ? nullptr : m.h); casiers.clear(); iy = y; if (trou > (int)gr.size()) trou = (int)gr.size(); auto rang = [&](size_t k) { return (float)k + (trou >= 0 && (int)k >= trou ? 1 : 0); };
        if (gr.empty() && trou < 0) return;
        float c = t - 2, libre = std::min(dx - 24 - (bx + t), (w - 2 * dw - 40)), n = (float)gr.size() + (trou >= 0 ? 1 : 0);
        if (c * n + 8 > libre) c = std::max(26.f, (libre - 8) / n);
        float aw = c * n + 8, ax = (w - aw) / 2; if (ax + aw > dx - 12) ax = dx - 12 - aw;
        ax = Anim(900002, ax, 18); aw = Anim(900003, aw, 18);
        ilot(Boite(ax, y, aw, t));
        float ic = std::min(t * .54f, c * .68f), x = ax + 4;
        auto peindre = [&](const Groupe& a, float x) {
            int id = 1000 + (int)(Empreinte(a.cle) % 100000000);
            float xa = Anim(id + 200000000, x - ax, 20) + ax;
            float tenu = Anim(id + 700000000, tire && prisId == id ? 1.f : 0.f, 18); if (tire && prisId == id) { xa = std::clamp(souris.x / ech - prisD - c / 2, ax + 2, ax + aw - c - 2); anims[id + 200000000] = xa - ax; }
            bool act = false; for (auto& f : a.fen) if (f.h == g_active) act = true;
            float s = Sur(id), k = Anim(id + 400000000, act ? 1.f : 0.f), ap = Anim(id + 600000000, appui == id ? 1.f : 0.f, 30);
            Rf z = Boite(xa, y, c, t);
            float unir = Anim(id + 900000000, tire && prisId == id && !fus.empty() ? 1.f : 0.f, 18); if (tenu > .01f) { float tenu_ = tenu * (1 - unir); Rf q = Boite(xa + 2, y + 4 - 2 * tenu, c - 4, t - 8); g.Ombre(q, ray - 3, 9 * tenu, .34f * tenu_); g.Plein(q, ray - 3, Fondu(T.carte, tenu_)); }
            g.Plein(Boite(xa + 2, y + 4 - 2 * tenu, c - 4, t - 8), ray - 3, Fondu(T.plein, std::max({ s, k * .9f, tenu }) * (1 - unir)));
            float i = ic * (1 + s * .07f - ap * .10f * (1 - tenu) + .10f * tenu - .52f * unir), cy = y + t / 2 - 1.5f - 2 * tenu, ff = Anim(-id, !fus.empty() && fus == a.id && Maintenant() - fusDep > .12 ? 1.f : 0.f, 18); if (!fus.empty() && fus == a.id && ff < .99f) bouge = true;
            if (ff > .01f) { float z = ic * (.8f + .42f * ff); Rf q = Boite(xa + c / 2 - z / 2, cy - z / 2, z, z); g.Plein(q, z * .29f, Fondu(T.plein, ff)); g.NacreContour(q, z * .29f, ff, 1.5f); if (a.membres.empty()) i *= 1 - .42f * ff; else i *= 1 + .1f * ff; }
            if (!a.membres.empty()) { float z = i * 1.16f; PeindrePochette(g, Boite(xa + c / 2 - z / 2, cy - z / 2, z, z), a.membres, a.teinte, false, 1, s); }
            else if (g.App(a.source, Boite(xa + c / 2 - i / 2, cy - i / 2, i, i))) {}
            else g.Icone("appli", xa + c / 2, cy, ic * .8f, T.doux);
            float o = Anim(id + 800000000, a.fen.empty() ? 0.f : 1.f) * (1 - unir);
            if (o > .01f) {
                float l = 4 + 12 * k, ly = y + t - 7.5f;
                if (a.clignote) g.Plein(Boite(xa + c / 2 - 8, ly, 16, 3), 1.5f, T.rouge);
                else if (k > .02f) { g.Plein(Boite(xa + c / 2 - l / 2, ly, l, 3), 1.5f, Fondu(T.doux, (1 - k) * o)); g.Nacre(Boite(xa + c / 2 - l / 2, ly, l, 3), 1.5f, k * o); }
                else g.Plein(Boite(xa + c / 2 - 2, ly, 4, 3), 1.5f, Fondu(T.doux, o));
            }
            Groupe q = a;
            Ajouter(id, z, [this, q] { if (tire) return; if (!q.membres.empty()) Dossier_(q.id); else Clic(q); }, [this, q, xa, c] { if (!q.membres.empty()) { RECT o = Tuile(q.id); ApercuFermer(true); PochetteMenu(q.id, Ecran(xa + c / 2, 0).x - (int)(120 * ech), m.r.bottom - (int)((Taille() + 14) * ech), o, true); } else MenuApp(q, Ecran(xa + c / 2, 0).x); }, [q] { if (!q.id.empty() && q.membres.empty()) LancerApp(q.id); });
            zones.back().glisse = [this, q, id](float mx, float) { Tirer(q, id, mx); };
            if (survol == id && survolId != id && !tire) {
                survolId = id; survolDepuis = Maintenant();
                int cx = Ecran(xa + c / 2, 0).x, ht = Ecran(0, y).y;
                Plus_tard(g_apercu ? 60 : 380, [this, q, id, cx, ht] { if (survol == id && !appui && !PanneauOuvert()) Apercu(q, cx, ht - (int)(10 * ech)); });
            }
        };
        for (auto& a : gr) casiers.push_back({ 1000 + (int)(Empreinte(a.cle) % 100000000), a.id, a.cle, a.epingle, !a.membres.empty(), ax + 4 + rang(casiers.size()) * c, c });
        propre_ = trou; float ouvre = Anim(900005, trou >= 0 ? 1.f : 0.f, 18), pr = Anim(900006, fus.empty() ? 1.f : 0.f, 18); if (trou >= 0) { if (ouvre < .05f) anims[900004] = (float)trou; float o = Anim(900004, (float)trou, 20), z = std::min(c - 6, t - 10) * (.7f + .3f * ouvre); Rf q = Boite(ax + 4 + o * c + c / 2 - z / 2, y + t / 2 - z / 2, z, z); g.Plein(q, z * .29f, Fondu(T.plein, ouvre * pr)); g.NacreContour(q, z * .29f, ouvre * pr, 1.5f); }
        size_t pris = gr.size(); for (size_t n = 0; n < gr.size(); n++) if (tire && casiers[n].id == prisId) pris = n; else peindre(gr[n], x + rang(n) * c);
        if (porte) { Porter(porteX); bouge = true; }
        if (pris < gr.size()) { Suivre(souris.x / ech); peindre(gr[pris], x + pris * c); bouge = true; }   // celle qu'on tient passe devant les autres
        if (survol < 1000) { if (survolId) ApercuFermer(); survolId = 0; }
    }
    static bool g_apercu;

    RECT Tuile(const wstring& cle) { float t = Taille(), i = t * .54f * 1.16f; for (auto& k : casiers) if (k.cle == cle) { POINT a = Ecran(k.x + k.c / 2 - i / 2, iy + t / 2 - 1.5f - i / 2), b = Ecran(k.x + k.c / 2 + i / 2, iy + t / 2 - 1.5f + i / 2); return { a.x, a.y, b.x, b.y }; } return { 0, 0, 0, 0 }; }
    void Dossier_(const wstring& cle) { RECT o = Tuile(cle); if (o.right > o.left) { survolId = 0; PochetteOuvrir(cle, o, true); } }
    void Fusion(const wstring& f) { if (f != fus) { fus = f; fusDep = Maintenant(); } Redessiner(); }
    bool Armee() const { return !fus.empty() && Maintenant() - fusDep > .2; }
    // app épinglée dont on survole le milieu, et place où l'on tomberait sinon
    int Viser_(float mx, const wstring& sauf, wstring& f) { int place = 0; f.clear(); for (auto& k : casiers) if (k.ep && k.cle != sauf) { float cx = k.x + k.c / 2; if (fabsf(mx - cx) < k.c * .26f) f = k.cle; if (cx < mx) place++; } return place; }
    void Clic(const Groupe& q) {
        ApercuFermer(true);
        if (q.fen.empty()) { LancerApp(q.id); return; }
        if (q.fen.size() == 1) { Basculer(q.fen[0].h); return; }
        // plusieurs fenêtres : on passe à la suivante
        size_t k = 0; bool dedans = false;
        for (size_t i = 0; i < q.fen.size(); i++) if (q.fen[i].h == g_active) { k = i; dedans = true; }
        Activer(q.fen[dedans ? (k + 1) % q.fen.size() : 0].h);
    }
    // Une icône tenue suit la souris et les autres s'écartent. Immobile sur une voisine épinglée, elle propose un dossier.
    void Tirer(const Groupe& q, int id, float mx) {
        if (prisId != id) { prisId = id; prisX = mx; prisCle = q.cle; seul = q.id.empty() || !q.membres.empty(); prisD = 0; for (auto& k : casiers) if (k.id == id) prisD = mx - k.x - k.c / 2; tire = false; }
        if (tire || fabsf(mx - prisX) < 5) return;
        tire = true; fixeX = mx; fixeT = Maintenant(); ApercuFermer(true);
    }
    void Suivre(float mx, bool fin = false) {
        int i = -1, n = (int)casiers.size(); for (int k = 0; k < n; k++) if (casiers[k].gr == prisCle) i = k; if (i < 0) return;
        if (fabsf(mx - fixeX) > 4) { fixeX = mx; fixeT = Maintenant(); } float cx = mx - prisD, c = casiers[i].c, marge = fin ? 0 : c * .24f; auto mil = [&](int k) { return casiers[k].x + c / 2; };
        int but = i; while (but + 1 < n && cx > mil(but + 1) + marge) but++; while (but > 0 && cx < mil(but - 1) - marge) but--;
        if (but != i) { GroupeDeplacer(prisCle, casiers[but].gr, but > i); if (!fus.empty()) Fusion(L""); for (auto& b : g_barres) if (b.get() != this) b->Redessiner(); return; }
        wstring f; if (!seul && Maintenant() - fixeT > .4) for (int k = 0; k < n; k++) if (k != i && casiers[k].ep && fabsf(cx - mil(k)) <= marge) f = casiers[k].cle; if (!fin && f != fus) Fusion(f);
    }
    // Des fichiers tenus au-dessus : les icônes s'écartent, ou l'une d'elles propose un dossier si on reste dessus
    void Porter(float mx) {
        int n = (int)casiers.size(); if (fabsf(mx - porteX) > 4) { porteX = mx; porteT = Maintenant(); } if (trou >= 0 && propre_ != trou) return;
        float c = n ? casiers[0].c : 0, marge = c * .24f; auto mil = [&](int k) { return casiers[k].x + c / 2; }; int but = std::max(trou, 0);
        if (trou < 0) { while (but < n && mil(but) < mx) but++; } else { while (but < n && mx > mil(but) + marge) but++; while (but > 0 && mx < mil(but - 1) - marge) but--; }
        if (but != trou) { trou = but; if (!fus.empty()) Fusion(L""); Redessiner(); return; }
        wstring f; if (Maintenant() - porteT > .4) for (auto& k : casiers) if (k.ep && fabsf(mx - k.x - c / 2) <= marge) f = k.cle; if (f != fus) Fusion(f);
    }
    int propre_ = -1;                            // la place ouverte au dernier dessin
    void Recevoir(bool oui) { porte = oui; porteJ++; if (!oui) { trou = -1; recus.clear(); if (!fus.empty()) Fusion(L""); } else ApercuFermer(true); Etat(); Redessiner(); if (!oui && R.cacher) Plus_tard(700, [this] { Etat(); }); }
    void Garder_() {                             // lâchés : chacun prend sa place, dans l'ordre où on les tenait
        vector<wstring> ids; for (auto& f : recus) if (wstring i = EpingleDe(f); !i.empty() && std::find(ids.begin(), ids.end(), i) == ids.end()) ids.push_back(i); if (ids.empty()) return;
        if (Armee()) { wstring f = fus; PochetteReunir(L'm', f, ids); PochettesEcrire(); }
        else {
            int n = (int)casiers.size(), k = std::clamp(trou, 0, n), place = 0; for (int i = 0; i < k; i++) if (casiers[i].ep) place++; wstring gauche = k > 0 ? casiers[k - 1].gr : L"", droite = k < n ? casiers[k].gr : L"";
            for (auto& i : ids) { auto a = AppParId(i); wstring cle = L"app:" + (a ? a->id : i); if (cle == gauche && k > 1) gauche = casiers[k - 2].gr; EpinglerA(i, L"", place); place = (int)(std::find(R.epingles.begin(), R.epingles.end(), i) - R.epingles.begin()) + 1; ClesOublier(); FenetresRelire(); if (!gauche.empty() && gauche != cle) GroupeDeplacer(cle, gauche, true); else if (!droite.empty() && droite != cle) GroupeDeplacer(cle, droite, false); gauche = cle; }
        }
        ClesOublier(); FenetresRelire(); R.Ecrire(); for (auto& i : ids) Journal(L"épinglé en glissant : %s", i.c_str());
    }
    void Epingler(const wstring& id, bool oui) {
        if (!oui) Desepingler(id); else if (!Epinglee(id)) EpinglerIci(id);
        BarresRedessiner();
    }
    void MenuApp(const Groupe& q, int cx) {
        ApercuFermer(true); vector<Entree> e;
        if (!q.id.empty()) e.push_back({ "plus", q.fen.empty() ? L"Ouvrir" : L"Nouvelle fenêtre", [q] { LancerApp(q.id); } });
        if (!q.id.empty()) e.push_back({ "epingle", q.epingle ? L"Détacher de la barre" : L"Garder dans la barre", [this, q] { Epingler(q.id, !q.epingle); } });
        wstring exe; if (!q.fen.empty()) { DWORD p; GetWindowThreadProcessId(q.fen[0].h, &p); exe = CheminDuProcessus(p); }
        if (!exe.empty() && Bas(exe).find(L"applicationframehost") == wstring::npos) e.push_back({ "dossier", L"Emplacement du fichier", [exe] { Outil(L"--montrer \"" + exe + L"\""); } }); else if (!q.id.empty()) e.push_back({ "dossier", L"Emplacement du fichier", [c = CibleApp(q.id)] { Outil(L"--emplacement \"" + c + L"\""); } });
        if (!q.id.empty()) { e.push_back({ "lien", L"Créer un raccourci sur le bureau", [c = CibleApp(q.id)] { Outil(L"--raccourci \"" + c + L"\""); } }); POINT s; GetCursorPos(&s); e.push_back({ "grille", L"Toutes les options", [c = CibleApp(q.id), s, ep = q.epingle] { MenuComplet({ c }, s, ep ? L"m1" : L"m0"); } }); }
        if (!q.fen.empty()) {
            e.push_back({ nullptr, L"", {} });
            e.push_back({ "croix", q.fen.size() > 1 ? L"Tout fermer" : L"Fermer", [q] { for (auto& f : q.fen) PostMessageW(f.h, WM_SYSCOMMAND, SC_CLOSE, 0); }, true });
        }
        MenuPetit(cx - (int)(120 * ech), m.r.bottom - (int)((Taille() + 14) * ech), e);
    }
    void MenuSysteme() {
        int y = m.r.bottom - (int)((Taille() + 14) * ech);
        MenuPetit(m.r.left + (int)(8 * ech), y, {
            { "taches", L"Tâches", [] { Ouvrir(L"taskmgr.exe"); } },
            { "terminal", L"Terminal", [] { Ouvrir(L"wt.exe"); } },
            { "dossier", L"Fichiers", [] { Ouvrir(L"explorer.exe"); } },
            { "ecran", L"Paramètres de Windows", [] { Ouvrir(L"ms-settings:"); } },
            { nullptr, L"", {} },
            { "reglages", L"Réglages de Nacre", [] { Outil(L"--reglages"); } },
        });
    }
    void Message_Relache() { if (tire) { if (Armee()) { wstring q; for (auto& k : casiers) if (k.id == prisId) q = k.cle; if (!q.empty()) { PochetteReunir(L'm', fus, { q }); PochettesChange(); } } else Suivre(souris.x / ech, true); fus.clear(); R.Ecrire(); Plus_tard(30, [this] { tire = false; prisId = 0; BarresRedessiner(); }); } else prisId = 0; }
    LRESULT Message(UINT ms, WPARAM w, LPARAM, bool& fait) override { if (ms == WM_LBUTTONUP) Message_Relache(); if (ms == WM_APP + 8) { fait = true; if (w >= casiers.size()) return 0; POINT p = Ecran(casiers[w].x + casiers[w].c / 2, iy + Taille() / 2); return MAKELRESULT(p.x, p.y); } return 0; }   // WM_APP + 8 : milieu d'une icône, pour les essais
    void Molette(float d) override { if (survol == 3) { VolumeMettre(std::clamp(Volume() + d * .02f, 0.f, 1.f)); BarresRedessiner(); } }
    void Sorti() override { if (R.cacher) Plus_tard(650, [this] { Etat(); }); ApercuFermer(); survolId = 0; }

    void Etat() {                                // devant, derrière ou rangée
        bool force = Maintenant() < g_force || PanneauOuvert() || porte;
        pleinEcran = PleinEcran(m.h) || (R.cacher && JeuDevant(m.h));      // un jeu fenêtré compte aussi : la souris au bord n'y réveille pas la barre
        bool cache = pleinEcran && !force;
        POINT p; GetCursorPos(&p); RECT z{ X, Y, X + W, Y + H };
        bool dessus = PtInRect(&z, p) && !rangee;
        bool r = R.cacher && !force && !dessus;
        if (r != rangee) { rangee = r; Redessiner(); }
        if (cache == visible) { if (cache) Cacher(false); else { visible = true; alpha = 1; decal = 0; Rendre(); ShowWindow(h, SW_SHOWNOACTIVATE); } }
        if (!cache && !ArretLa() && !FantomeLa()) SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        bool veille = R.cacher && !pleinEcran;
        if (veille != bord.visible) { if (veille) { bord.visible = true; bord.Rendre(); ShowWindow(bord.h, SW_SHOWNOACTIVATE); } else bord.Cacher(false); }
    }
};
bool Barre::g_apercu = false;
static DWORD Accepte(Barre* b, DWORD ok) { return b->recus.empty() ? DROPEFFECT_NONE : (ok & DROPEFFECT_LINK) ? DROPEFFECT_LINK : ok & DROPEFFECT_COPY; }      // jamais « déplacer » : l'original reste à sa place
HRESULT DepotBarre::DragEnter(IDataObject* d, DWORD, POINTL p, DWORD* e) {
    if (!b->porte) { b->recus = FichiersDans(d); if (Accepte(b, *e)) { b->porteX = (p.x - b->X) / b->ech; b->porteT = Maintenant(); b->Recevoir(true); } else b->recus.clear(); } else b->porteJ++;
    return DragOver(0, p, e);
}
HRESULT DepotBarre::DragOver(DWORD, POINTL p, DWORD* e) { *e = Accepte(b, *e); if (b->porte) b->Porter((p.x - b->X) / b->ech); return S_OK; }
HRESULT DepotBarre::DragLeave() { int j = b->porteJ; Plus_tard(70, [q = b, j] { for (auto& x : g_barres) if (x.get() == q && q->porte && q->porteJ == j) q->Recevoir(false); }); return S_OK; }      // de la bande à la barre, on ne sort pas vraiment
HRESULT DepotBarre::Drop(IDataObject*, DWORD, POINTL p, DWORD* e) { DragOver(0, p, e); if (b->porte) { b->Garder_(); b->Recevoir(false); BarresRedessiner(); } return S_OK; }
void BarreAccueil(bool oui) { g_accueil = oui; for (auto& b : g_barres) b->Redessiner(); }
void Bord::Entre_() { if (JeuDevant(b->m.h)) { b->Etat(); return; } b->rangee = false; b->Redessiner(); b->visible = true; Plus_tard(900, [q = b] { q->Etat(); }); }

void ApercuEtat(bool ouvert) { Barre::g_apercu = ouvert; }
void BarresRefaire() {
    ApercuFermer(true);                          // sinon il survit à la barre qui l'a ouvert et l'empêche de se ranger
    g_barres.clear();
    for (auto& m : Moniteurs()) {
        if (!m.principal && R.autres == L"aucune") {
            if (!g_essai && !EqualRect(&m.r, &m.travail)) SystemParametersInfoW(SPI_SETWORKAREA, 0, &m.r, SPIF_SENDCHANGE);
            continue;
        }
        auto b = std::make_unique<Barre>();
        b->Creer(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW); b->bord.Creer(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW); b->depot.b = b.get(); RegisterDragDrop(b->h, &b->depot); RegisterDragDrop(b->bord.h, &b->depot);
        b->Poser(m); b->Etat(); g_barres.push_back(std::move(b));
    }
}
void BarresZone(bool muet) { if (!g_essai) for (auto& m : Moniteurs()) { RECT t = m.r; if (!R.cacher && (m.principal || R.autres != L"aucune")) t.bottom -= (int)((R.taille + 10) * m.ech); if (!EqualRect(&t, &m.travail)) SystemParametersInfoW(SPI_SETWORKAREA, 0, &t, muet ? 0 : SPIF_SENDCHANGE); } }
void BarreDebut() { BarresRefaire(); }
void BarresRedessiner() { for (auto& b : g_barres) { b->Etat(); b->Redessiner(); } }
void BarreMontrer(bool) { g_force = Maintenant() + 1.2; for (auto& b : g_barres) b->Etat(); Plus_tard(1300, [] { for (auto& b : g_barres) b->Etat(); }); }
RECT AncreMenu(const Moniteur& m) { RECT r = m.r; r.bottom -= (int)((R.taille + 12) * m.ech); return r; }
bool PhotoBarre(const wstring& c) { return !g_barres.empty() && g_barres[0]->Photo(c); }
void BarrePochette(const wstring& cle) { for (auto& b : g_barres) if (b->visible && b->Complete()) { b->Dossier_(cle); return; } }
static Barre* BarreSous(POINT p, float& x) { for (auto& b : g_barres) if (b->visible && !b->casiers.empty() && p.x >= b->X && p.x < b->X + b->W && p.y >= b->Y && p.y < b->Y + b->H) { x = (p.x - b->X) / b->ech; if (x > b->casiers[0].x - 30 && x < b->casiers.back().x + b->casiers.back().c + 30) return b.get(); } return nullptr; }
void BarreViser(POINT p) { float x; auto b = BarreSous(p, x); wstring f; if (b) b->Viser_(x, L"", f); for (auto& o : g_barres) if (o.get() == b) o->Fusion(f); else if (!o->fus.empty()) o->Fusion(L""); }
bool BarreDeposer(POINT p, const wstring& id, const wstring& de) {
    float x; auto b = BarreSous(p, x); wstring f; int place = 0; bool arme = false; if (b) { place = b->Viser_(x, L"", f); arme = f == b->fus && b->Armee(); } for (auto& o : g_barres) o->Fusion(L""); if (!b) return false;
    if (arme && f != id && f != de) PochetteReunir(L'm', f, { id }); else if (f != de || de.empty()) EpinglerA(id, de, place); return true;
}
// Des fichiers lâchés sur la barre, sans souris : chaque étape est photographiée, l'ordre final écrit dans le journal
void PhotosGlisser(const wstring& d, const vector<wstring>& fichiers) {
    HRESULT DonneesDe(const vector<PIDLIST_ABSOLUTE>&, IDataObject**); if (g_barres.empty()) return; auto& b = *g_barres[0]; int no = 0;
    auto tours = [&](int ms) { double f = Maintenant() + ms / 1000.; while (Maintenant() < f) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } };
    auto ordre = [&](const wchar_t* t) { b.Rendre(); wstring s; for (auto& k : b.casiers) { auto a = AppParId(k.cle); s += (k.ep ? L" *" : L" ") + (a ? a->nom : NomDe(k.gr)); } Journal(L"%s :%s", t, s.c_str()); };
    auto photo = [&](const wchar_t* n) { b.PhotoTelle(d + Format(L"\\%d-%s.png", no, n)); }; tours(2500); ordre(L"départ"); Journal(L"rangée : %d", b.rangee);
    for (auto& f : fichiers) {
        no++; auto c = Couper(f, L'='); if (c.size() < 3) continue; vector<PIDLIST_ABSOLUTE> v; for (auto& x : Couper(c[0], L'+')) if (auto p = ILCreateFromPathW(x.c_str())) v.push_back(p); ComPtr<IDataObject> o; if (v.empty() || FAILED(DonneesDe(v, &o))) { Journal(L"%s : illisible", c[0].c_str()); continue; }
        int cas = _wtoi(c[1].c_str()); bool reste = c[2] == L"dossier", part = c[2] == L"part"; auto pt = [&](float x, int y) { return POINTL{ b.X + (LONG)(x * b.ech), y }; }; DWORD e = 7; float x = b.L() / 2; int bas = b.Y + b.H - 1;
        b.depot.DragEnter(o.Get(), 1, pt(x, bas), &e); Journal(L"%s : effet %u, porte %d, rangée %d", NomDe(c[0]).c_str(), e, b.porte, b.rangee); tours(350); photo(L"reveil"); b.depot.DragLeave(); e = 7; b.depot.DragEnter(o.Get(), 1, pt(x, bas - 20), &e); tours(200);
        for (int i = 0; i < 40; i++) { if (b.casiers.empty()) break; auto& k = b.casiers[std::min<size_t>(cas, b.casiers.size() - 1)]; float vers = k.x + (reste ? k.c * .5f : cas >= (int)b.casiers.size() ? k.c * 1.4f : -k.c * .1f); x += std::clamp(vers - x, -14.f, 14.f); e = 7; b.depot.DragOver(1, pt(x, bas - 20), &e); tours(16); }
        tours(700); photo(L"tenu"); Journal(L"place %d, dossier « %s »", b.trou, b.fus.c_str()); if (part) { b.depot.DragLeave(); tours(900); ordre(L"reparti"); Journal(L"rangée : %d", b.rangee); continue; }
        e = 7; b.depot.Drop(o.Get(), 0, pt(x, bas - 20), &e); Journal(L"lâché : effet %u", e); tours(1200); photo(L"pose"); ordre(L"après");
    }
    tours(900); Journal(L"rangée : %d", b.rangee);
}
// Une icône tenue puis déplacée, sans souris : l'ordre est écrit dans le journal
void PhotosTirer(const wstring& d) {
    if (g_barres.empty()) return; auto& b = *g_barres[0]; R.epingles.clear(); for (auto& a : g_apps) if (R.epingles.size() < 5 && a.id.find(L'!') == wstring::npos) R.epingles.push_back(a.id); for (int i = 0; i < 80; i++) { b.Rendre(); MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(40); } b.Photo(d + L"\\barre-0.png"); auto ordre = [&](const wchar_t* t) { wstring s; for (auto& k : b.casiers) s += (k.ep ? L" *" : L" ") + NomDe(k.gr); Journal(L"%s :%s", t, s.c_str()); }; ordre(L"avant"); if (b.casiers.size() < 4) return;
    auto aller = [&](int de, float vers, const wchar_t* f) { auto k = b.casiers[de]; auto z = std::find_if(b.zones.begin(), b.zones.end(), [&](auto& z) { return z.id == k.id; }); auto g = z->glisse; float x0 = k.x + k.c / 2; for (int i = 0; i <= 30; i++) { float x = x0 + (vers - x0) * i / 30; b.souris = { (LONG)(x * b.ech), (LONG)(30 * b.ech) }; b.appui = b.survol = k.id; g(x, 30); b.dernier = Maintenant() - .016; b.Rendre(); } if (f) b.PhotoTelle(d + f); b.appui = 0; b.Message_Relache(); b.tire = false; b.prisId = 0; b.survol = 0; b.Photo(d + L"\\barre-fin.png"); };
    int n = (int)b.casiers.size(); aller(0, b.casiers[2].x + b.casiers[2].c / 2 + 6, L"\\barre-tenue.png"); ordre(L"première vers la troisième"); aller(n - 1, b.casiers[1].x + b.casiers[1].c / 2, nullptr); ordre(L"dernière vers la deuxième"); aller(1, b.casiers[0].x + b.casiers[0].c / 2 - 2, nullptr); ordre(L"deuxième vers la première");
    { auto k = b.casiers[0]; auto c = b.casiers[1]; auto z = std::find_if(b.zones.begin(), b.zones.end(), [&](auto& z) { return z.id == k.id; }); auto g = z->glisse; for (int i = 0; i <= 90; i++) { float x = k.x + k.c / 2 + (c.x - k.x) * std::min(1.f, i / 30.f); b.souris = { (LONG)(x * b.ech), (LONG)(30 * b.ech) }; b.appui = b.survol = k.id; g(x, 30); b.dernier = Maintenant() - .016; b.Rendre(); Sleep(12); } b.PhotoTelle(d + L"\\barre-dossier.png"); Journal(L"dossier proposé : %s, prêt : %d", b.fus.c_str(), b.Armee()); }
}
