// Le menu : recherche, apps épinglées, toutes les apps, calcul et commandes.
#include "pochettes.h"
#include "ile.h"

// ── Calculatrice de la recherche ──
struct Calcul {
    const wchar_t* p; bool ok = true;
    void sp() { while (*p == L' ') p++; }
    double fact() {
        sp();
        if (*p == L'(') { p++; double v = som(); sp(); if (*p == L')') p++; else ok = false; return v; }
        if (*p == L'-') { p++; return -fact(); }
        wstring n; while (iswdigit(*p) || *p == L'.' || *p == L',') { n += *p == L',' ? L'.' : *p; p++; }
        if (n.empty()) { ok = false; return 0; }
        double v = _wtof(n.c_str()); sp(); if (*p == L'%') { p++; v /= 100; }
        return v;
    }
    double puis() { double v = fact(); sp(); if (*p == L'^') { p++; v = pow(v, puis()); } return v; }
    double prod() { double v = puis(); for (;;) { sp(); if (*p == L'*' || *p == L'x' || *p == L'×') { p++; v *= puis(); } else if (*p == L'/' || *p == L':') { p++; double d = puis(); if (d == 0) ok = false; else v /= d; } else return v; } }
    double som() { double v = prod(); for (;;) { sp(); if (*p == L'+') { p++; v += prod(); } else if (*p == L'-') { p++; v -= prod(); } else return v; } }
};
static bool Calculer(const wstring& s, wstring& r) {
    if (s.find_first_of(L"+-*/x×:^%") == wstring::npos || s.find_first_of(L"0123456789") == wstring::npos) return false;
    Calcul c{ s.c_str() }; double v = c.som(); c.sp();
    if (!c.ok || *c.p) return false;
    r = Format(L"%.10g", v); for (auto& x : r) if (x == L'.') x = L',';
    return true;
}

struct Resultat { const char* icone; wstring source, nom, note; Fn action, droit; };

struct Menu : Surface {
    Moniteur m; wstring texte; int choix = 0; float defil = 0, cible = 0, haut = 0; vector<Resultat> res; bool toutSel = false;
    // glisser une app : ranger, former un dossier, ou poser dans la barre
    struct { wstring cle, fus; bool ep = false, tire = false, mien = false; float x = 0, y = 0; double dep = 0; } pr; vector<std::pair<wstring, Rf>> ep_; float gx = 0, gy = 0, gc = 0, hautZ = 0, basZ = 0;
    static constexpr float LARG = 640, HAUT = 660, MG = 26;
    const wchar_t* Nom() override { return L"Menu Nacre"; }

    void Ouvrir_(const wstring& t) {
        POINT p; GetCursorPos(&p); m = MoniteurDe(p); ech = m.ech;
        texte = t; choix = 0; defil = cible = 0; toutSel = false; anims.clear(); Chercher();
        RECT a = AncreMenu(m); float ht = std::min(HAUT, (a.bottom - a.top) / ech - 20);
        int w = (int)((LARG + 2 * MG) * ech), hh = (int)((ht + 2 * MG) * ech);
        Placer(m.r.left + (int)((8 - MG) * ech), a.bottom - hh + (int)((MG - 4) * ech), w, hh);
        Montrer(!g_essai);
    }
    void Perdu() override {                      // un petit menu de Nacre par-dessus ne ferme pas celui-ci
        Plus_tard(40, [this] {
            if (!visible || active) return; if (MenuDehors()) { Plus_tard(110, [this] { Perdu(); }); return; }
            DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p);
            if (p != GetCurrentProcessId()) Cacher();
        });
    }
    void Ferme() override { res.clear(); if (pr.tire) FantomeCacher(); pr = {}; }

    void Chercher() {
        res.clear(); if (texte.empty()) return;
        wstring q = SansAccent(texte), c;
        if (q[0] == L'>') {
            wstring cmd = texte.substr(1); while (!cmd.empty() && cmd[0] == L' ') cmd.erase(0, 1);
            if (!cmd.empty()) res.push_back({ "terminal", L"", cmd, L"Exécuter", [cmd] { Outil(L"--executer " + cmd); } });
            return;
        }
        if (Calculer(q, c)) res.push_back({ "calcul", L"", c, L"Copier le résultat", [c] {
            if (OpenClipboard(g_noyau)) { EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (c.size() + 1) * 2); memcpy(GlobalLock(g), c.c_str(), (c.size() + 1) * 2); GlobalUnlock(g); SetClipboardData(CF_UNICODETEXT, g); CloseClipboard(); } } });
        if (q.size() > 3 && (q.rfind(L"minu", 0) == 0 || q.rfind(L"timer", 0) == 0)) {   // « minuteur 12 », « minuteur 1h30 », « minuteur 45 s »
            int n = 0, tot = 0; bool chiffre = false, h = false; for (size_t i = 0; i < q.size(); i++) { if (iswdigit(q[i])) { n = std::min(n * 10 + (q[i] - L'0'), 86400); chiffre = true; } else if (chiffre && q[i] == L'h') { tot += n * 3600; n = 0; chiffre = false; h = true; } else if (chiffre && q[i] == L's') { tot += n; n = 0; chiffre = false; } else if (chiffre && q[i] == L'm') { tot += n * 60; n = 0; chiffre = false; } } if (chiffre) tot += n * 60; (void)h;
            vector<int> v; if (tot) v = { std::min(tot, 86400) }; else v = { 300, 600, 1800 }; for (int s : v) res.push_back({ "horloge", L"", L"Minuteur " + DureeTexte(s), L"", [s] { MinuteurAjouter(s); } });
        }
        if (q.size() > 3 && wstring(L"chronometre").rfind(q, 0) == 0) res.push_back({ "horloge", L"", ChronoLa() ? L"Arrêter le chronomètre" : L"Chronomètre", L"", [] { ChronoBasculer(); } });
        vector<std::pair<int, const App*>> t;
        for (auto& a : g_apps) {
            size_t p = a.cherche.find(q); int n = -1;
            if (p == 0) n = 0; else if (p != wstring::npos) n = a.cherche[p - 1] == L' ' ? 1 : 3;
            else { wstring ini; for (size_t i = 0; i < a.cherche.size(); i++) if (!i || a.cherche[i - 1] == L' ') ini += a.cherche[i]; if (q.size() > 1 && ini.find(q) == 0) n = 2; }
            if (n >= 0) t.push_back({ n * 1000 + (int)a.nom.size(), &a });
        }
        std::sort(t.begin(), t.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < t.size() && i < 7; i++) { wstring id = t[i].second->id; res.push_back({ nullptr, t[i].second->Source(), t[i].second->nom, L"", [id] { LancerApp(id); }, [this, id] { MenuDe(id); } }); }
        static const struct { const wchar_t *mots, *nom; const char* ic; int a; } sys[] = {
            { L"arreter eteindre", L"Arrêter le PC", "alim", 4 }, { L"redemarrer", L"Redémarrer", "redemarrer", 3 },
            { L"veille", L"Mettre en veille", "lune", 1 }, { L"verrouiller", L"Verrouiller", "cadenas", 0 }, { L"deconnecter", L"Fermer la session", "sortie", 2 } };
        for (auto& s : sys) if (q.size() > 2) for (auto& w : Couper(s.mots, L' ')) if (w.find(q) == 0) { int a = s.a; res.push_back({ s.ic, L"", s.nom, L"", [a] { Alim(a); } }); }
        if (texte.find(L'\\') != wstring::npos && Existe(texte)) { wstring f = texte; res.insert(res.begin(), { "dossier", L"", f, L"Ouvrir", [f] { Ouvrir(f); } }); }
        wstring w = texte; res.push_back({ "web", L"", w, L"Chercher sur le web", [w] {
            std::string u; char b[4]; for (unsigned char ch : Utf8(w)) if (isalnum(ch)) u += ch; else { sprintf_s(b, "%%%02X", ch); u += b; }
            Ouvrir(L"https://www.google.com/search?q=" + Utf16(u)); } });
    }
    void MenuDe(const wstring& id) {
        POINT p; GetCursorPos(&p); bool la = Epinglee(id); wstring c = CibleApp(id); if (R.options) { MenuComplet({ c }, p, la ? L"m1" : L"m0"); return; }
        MenuPetit(p.x, p.y, {
            { "lecture", L"Ouvrir", [id] { LancerApp(id); FermerPanneaux(); } },
            { "cadenas", L"Ouvrir en administrateur", [id] { FermerPanneaux(); Outil(L"--admin \"shell:AppsFolder\\" + id + L"\""); } },
            { "epingle", la ? L"Détacher" : L"Épingler", [id, la, this] { if (la) Desepingler(id); else { R.epingles.push_back(id); R.Ecrire(); } BarresRedessiner(); Redessiner(); } }, { nullptr, L"", {} },
            { "dossier", L"Emplacement du fichier", [c] { FermerPanneaux(); Outil(L"--emplacement \"" + c + L"\""); } }, { "lien", L"Créer un raccourci sur le bureau", [c] { Outil(L"--raccourci \"" + c + L"\""); } }, { "grille", L"Toutes les options", [c, p, la] { MenuComplet({ c }, p, la ? L"m1" : L"m0"); } },
        });
    }
    void Faire(Fn f) { Cacher(); if (f) f(); }

    bool Arme() const { return !pr.fus.empty() && Maintenant() - pr.dep > .2; }
    int Place(float x, float y, wstring& f) { f.clear(); if (ep_.empty() || y < std::max(hautZ, gy - 20) || y > std::min(basZ, gy + ((ep_.size() + 5) / 6) * 94 + 10)) return -1; int c = std::clamp((int)((x - gx) / gc), 0, 5), l = std::max(0, (int)((y - gy) / 94)), i = std::min(l * 6 + c, (int)ep_.size() - 1); auto& k = ep_[i]; if (k.first != pr.cle && fabsf(x - (gx + (i % 6 + .5f) * gc)) < 22 && fabsf(y - (gy + (i / 6) * 94 + 32)) < 22) f = k.first; return i; }
    void Tirer(const wstring& c, bool ep, float x, float y) {
        if (pr.cle != c) { pr = {}; pr.cle = c; pr.ep = ep; pr.x = x; pr.y = y; return; } if (!pr.tire && hypotf(x - pr.x, y - pr.y) < 8) return;
        if (!pr.tire) { pr.tire = true; FantomeMontrer({ EstPochette(c) ? c : L"app:" + c }, 1); } FantomeSuivre(); wstring f; int i = Place(x, y, f); if (EstPochette(c)) f.clear(); if (f != pr.fus) { pr.fus = f; pr.dep = Maintenant(); }
        POINT s; GetCursorPos(&s); if (!EstPochette(c)) BarreViser(s); if (!f.empty() || i < 0 || !pr.ep) return;
        // on range en direct ; les épinglées introuvables gardent leur place
        auto a = std::find(R.epingles.begin(), R.epingles.end(), c), b = std::find(R.epingles.begin(), R.epingles.end(), ep_[i].first); if (a == R.epingles.end() || b == R.epingles.end() || a == b) return; int o = (int)(b - R.epingles.begin()); wstring e = *a; R.epingles.erase(a); R.epingles.insert(R.epingles.begin() + o, e); BarresRedessiner();
    }
    void Relache() {
        if (!pr.tire) { pr = {}; return; } FantomeCacher(); POINT s; GetCursorPos(&s); wstring c = pr.cle; float x = (s.x - X) / ech, y = (s.y - Y) / ech; bool po = EstPochette(c), dans = x > MG && x < L() - MG && y > MG && y < Ha() - MG; if (po || dans || !BarreDeposer(s, c, L"")) { if (!po) MenuDeposer(s, c, L""); BarreViser({ -30000, -30000 }); } R.Ecrire(); PochettesChange(); Plus_tard(30, [this] { pr = {}; Redessiner(); });
    }
    bool Deposer(POINT s, const wstring& c, const wstring& de) {
        if (!visible) return false; wstring f; float x = (s.x - X) / ech, y = (s.y - Y) / ech; int i = x > MG && x < L() - MG ? Place(x, y, f) : -1; if (i < 0) return false; bool arme = !f.empty() && f != de && (Arme() ? pr.fus == f : !de.empty()); wstring ici = ep_[i].first;
        if (arme && f != c) PochetteReunir(L'm', f, { c }); else if (!pr.ep && f != de) EpinglerA(c, de, (int)(std::find(R.epingles.begin(), R.epingles.end(), ici) - R.epingles.begin())); return true;
    }
    LRESULT Message(UINT ms, WPARAM, LPARAM, bool&) override { if (ms == WM_LBUTTONUP) Relache(); return 0; }

    void Case(Toile& g, int id, Rf r, const App& a, bool ep) {
        float s = Sur(id), cx = (r.left + r.right) / 2, ff = ep ? Anim(-id, pr.tire && pr.fus == a.id && Maintenant() - pr.dep > .12 ? 1.f : 0.f, 18) : 0, i = 38 * (1 + .06f * s) * (1 - .45f * ff), al = pr.tire && pr.ep == ep && pr.cle == a.id ? .22f : 1; if (pr.tire && pr.fus == a.id) bouge = true;
        g.Plein({ r.left + 3, r.top + 2, r.right - 3, r.bottom - 2 }, 14, Fondu(T.plein, pr.tire ? 0 : s)); if (ff > .01f) { float z = 38 * (.8f + .42f * ff); Rf q = Boite(cx - z / 2, r.top + 32 - z / 2, z, z); g.Plein(q, z * .29f, Fondu(T.plein, ff)); g.NacreContour(q, z * .29f, ff, 1.5f); }
        if (g.App(a.Source(), Boite(cx - i / 2, r.top + 32 - i / 2, i, i), al)) {} else g.Icone("appli", cx, r.top + 32, 28, T.doux);
        g.Texte(a.nom, { r.left + 6, r.top + 57, r.right - 6, r.top + 90 }, 12.f, 400, Fondu(T.texte, al), Centre, true);
        wstring n = a.id; Ajouter(id, r, [this, n] { if (!pr.tire) Faire([n] { LancerApp(n); }); }, [this, n] { MenuDe(n); }); zones.back().glisse = [this, n, ep](float x, float y) { Tirer(n, ep, x, y); };
    }
    void CasePoch(Toile& g, int id, Rf r, const Pochette& p) {
        float s = Sur(id), cx = (r.left + r.right) / 2; wstring k = p.Cle(); float ff = Anim(-id, pr.tire && pr.fus == k ? 1.f : 0.f, 18), i = 44 * (1 + .05f * s + .1f * ff), al = pr.tire && pr.cle == k ? .22f : 1; g.Plein({ r.left + 3, r.top + 2, r.right - 3, r.bottom - 2 }, 14, Fondu(T.plein, pr.tire ? 0 : s)); Rf q = Boite(cx - i / 2, r.top + 32 - i / 2, i, i);
        PeindrePochette(g, q, PochetteSources(p), p.teinte, false, al, s); if (ff > .01f) g.NacreContour(q, i * .29f, ff, 1.6f); g.Texte(p.nom, { r.left + 6, r.top + 57, r.right - 6, r.top + 90 }, 12.f, 600, Fondu(T.texte, al), Centre, true); POINT a = Ecran(q.left, q.top), b = Ecran(q.right, q.bottom); RECT o{ a.x, a.y, b.x, b.y };
        Ajouter(id, r, [this, k, o] { if (!pr.tire) PochetteOuvrir(k, o, false); }, [k, o] { POINT c; GetCursorPos(&c); PochetteMenu(k, c.x, c.y, o, false); }); zones.back().glisse = [this, k](float x, float y) { Tirer(k, true, x, y); };
    }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 24);
        float x = p.left + 22, w = p.right - p.left - 44, y = p.top + 20;
        // recherche
        Rf q = Boite(x, y, w, 50); g.Plein(q, 17, T.carte); g.Contour(q, 17, T.trait);
        g.Icone("chercher", x + 26, y + 25, 19, T.doux);
        if (texte.empty()) g.Texte(L"Rechercher", { x + 50, y, x + w - 20, y + 50 }, 15.5f, 400, T.doux);
        else {
            float lt = g.Largeur(texte, 15.5f, 500);
            if (toutSel) g.Plein(Boite(x + 48, y + 13, std::min(lt, w - 80) + 4, 24), 6, Fondu(T.acc[1], .35f));
            g.Texte(texte, { x + 50, y, x + w - 20, y + 50 }, 15.5f, 500, T.texte);
            g.Nacre(Boite(x + 51 + std::min(lt, w - 76), y + 15, 2, 20), 1);
        }
        y += 66;
        float bas = p.bottom - 66;
        Rf zone{ p.left, y, p.right, bas }; g.Decouper(zone);
        cible = std::clamp(cible, 0.f, std::max(0.f, haut - (bas - y) + 8)); defil = Anim(1, cible, 18);
        float yy = y - defil, y0 = yy;
        if (texte.empty()) {
            float cw = w / 6;
            ep_.clear(); hautZ = y; basZ = bas; gx = x; gc = cw; for (auto& e : R.epingles) if (EstPochette(e) ? PochetteDe(e) && !PochetteMembres(*PochetteDe(e)).empty() : AppParId(e) != nullptr) ep_.push_back({ e, {} });
            int n = 0;
            auto grille = [&](const vector<const App*>& l, int base) {
                for (size_t i = 0; i < l.size(); i++) {
                    Rf r = Boite(x + (i % 6) * cw, yy + (i / 6) * 94, cw, 94);
                    if (r.bottom > y - 90 && r.top < bas + 90) Case(g, base + (int)i, r, *l[i], false);
                }
                yy += ((l.size() + 5) / 6) * 94;
            };
            if (!ep_.empty()) {
                g.Texte(L"Épinglées", Boite(x + 6, yy, 300, 28), 13, 600, T.doux); yy += 32; gy = yy;
                for (size_t i = 0; i < ep_.size(); i++) { int id = 1000000 + (int)(Empreinte(ep_[i].first) % 100000000); Rf r = Boite(x + (Anim(-id - 200000000, (float)(i % 6), 18)) * cw, yy + Anim(-id - 400000000, (float)(i / 6), 18) * 94, cw, 94); ep_[i].second = r; if (r.bottom <= y - 90 || r.top >= bas + 90) continue; if (auto p = PochetteDe(ep_[i].first)) CasePoch(g, id, r, *p); else Case(g, id, r, *AppParId(ep_[i].first), true); }
                yy += ((ep_.size() + 5) / 6) * 94 + 14;
            }
            wchar_t lettre = 0; vector<const App*> tas;
            auto vider = [&] {
                if (tas.empty()) return;
                g.Texte(wstring(1, lettre), Boite(x + 6, yy, 300, 28), 13, 600, T.doux); yy += 30; grille(tas, 3000 + n); n += (int)tas.size(); tas.clear(); yy += 6;
            };
            for (auto& a : g_apps) {
                wchar_t c = a.cherche.empty() ? L'#' : towupper(a.cherche[0]); if (c < L'A' || c > L'Z') c = L'#';
                if (c != lettre) { vider(); lettre = c; }
                tas.push_back(&a);
            }
            vider();
        } else {
            choix = std::clamp(choix, 0, std::max(0, (int)res.size() - 1));
            for (size_t i = 0; i < res.size(); i++) {
                auto& r = res[i]; int id = 100 + (int)i; bool c = (int)i == choix; float ht = i ? 54.f : 70.f;
                Rf b = Boite(x, yy, w, ht - 4); if (survol == id && souris.x > 0) c = true;
                float k = Anim(id, c ? 1.f : 0.f, 22); g.Plein(b, 15, Fondu(T.plein, k)); if (i == 0) g.NacreContour(b, 15, .75f * k);
                float ic = i ? 28.f : 40.f, cy = yy + (ht - 4) / 2;
                if (r.icone) g.Icone(r.icone, x + 34, cy, ic * .75f, T.texte); else if (g.App(r.source, Boite(x + 34 - ic / 2, cy - ic / 2, ic, ic))) {}
                float ln = r.note.empty() ? 0 : g.Largeur(r.note, 12.5f, 400) + 20;
                g.Texte(r.nom, { x + 68, yy, x + w - 14 - ln, yy + ht - 4 }, i ? 14.5f : 16.5f, i ? 500 : 600, T.texte);
                if (ln) g.Texte(r.note, { x + w - 14 - ln, yy, x + w - 16, yy + ht - 4 }, 12.5f, 400, T.doux, Droite);
                Fn f = r.action; Ajouter(id, b, [this, f] { Faire(f); }, r.droit); yy += ht;
            }
        }
        haut = yy - y0; g.FinDecouper();
        for (auto& z : zones) { z.r.top = std::max(z.r.top, y); z.r.bottom = std::min(z.r.bottom, bas); }
        // pied
        g.Plein({ p.left + 1, bas, p.right - 1, bas + 1 }, 0, T.trait);
        static wstring nom = [] { wchar_t b[128]; DWORD n = 128; wstring r = GetUserNameW(b, &n) ? b : L""; if (!r.empty()) r[0] = towupper(r[0]); return r; }();
        g.Nacre(Boite(x + 4, bas + 17, 32, 32), 16); g.Texte(nom.substr(0, 1), Boite(x + 4, bas + 17, 32, 32), 14, 700, T.surAccent, Centre);
        g.Texte(nom, Boite(x + 46, bas + 8, 260, 50), 14, 600, T.texte);
        float bx = x + w - 44;
        auto rond = [&](int id, const char* ic, Fn f) { g.Plein(Boite(bx, bas + 13, 40, 40), 14, Fondu(T.plein, Sur(id))); g.Icone(ic, bx + 20, bas + 33, 19, T.texte); Ajouter(id, Boite(bx, bas + 13, 40, 40), f); bx -= 44; };
        rond(50, "alim", [this] { POINT q = Ecran(L() - MG - 60, Ha() - MG - 60); MenuAlim(q.x, q.y); });
        rond(51, "reglages", [this] { Faire([] { Outil(L"--reglages"); }); });
        rond(52, "dossier", [this] { Faire([] { Ouvrir(L"explorer.exe"); }); });
    }
    void Molette(float d) override { cible -= d * 96; Redessiner(); }
    void Change() { choix = 0; cible = 0; anims.erase(1); Chercher(); Redessiner(); }
    void Touche(UINT k) override {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        if (k == VK_ESCAPE) { if (texte.empty()) Cacher(); else { texte.clear(); toutSel = false; Change(); } }
        else if (k == VK_DOWN) { choix++; souris = { -1, -1 }; Redessiner(); } else if (k == VK_UP) { choix--; souris = { -1, -1 }; Redessiner(); }
        else if (k == VK_RETURN) { if (choix >= 0 && choix < (int)res.size()) { Fn f = res[choix].action; Faire(f); } }
        else if (k == VK_NEXT) { cible += 400; Redessiner(); } else if (k == VK_PRIOR) { cible -= 400; Redessiner(); }
        else if (ctrl && k == 'A') { toutSel = !texte.empty(); Redessiner(); }
        else if (ctrl && k == 'V' && OpenClipboard(h)) {
            if (HANDLE g = GetClipboardData(CF_UNICODETEXT)) { if (auto p = (const wchar_t*)GlobalLock(g)) { if (toutSel) texte.clear(); toutSel = false; for (; *p && texte.size() < 300; p++) if (*p >= 32) texte += *p; GlobalUnlock(g); } }
            CloseClipboard(); Change();
        }
    }
    void Car(wchar_t c) override {
        if (c == 8) { if (toutSel) texte.clear(); else if (!texte.empty()) texte.pop_back(); }
        else if (c == 127) { while (!texte.empty() && texte.back() == L' ') texte.pop_back(); while (!texte.empty() && texte.back() != L' ') texte.pop_back(); }
        else if (c >= 32) { if (toutSel) texte.clear(); if (texte.size() < 300) texte += c; } else return;
        toutSel = false; Change();
    }
};
static Menu* g_menu = nullptr;
void MenuBasculer(const wstring& t) {
    if (!g_menu) { g_menu = new Menu; g_menu->Creer(WS_EX_TOOLWINDOW); }
    if (g_menu->visible) { g_menu->Cacher(); return; }
    FermerPanneaux(); g_menu->Ouvrir_(t); BarreMontrer(true);
}
Surface* MenuSurface() { return g_menu; }
bool MenuDeposer(POINT p, const wstring& id, const wstring& de) { return g_menu && g_menu->Deposer(p, id, de); }
