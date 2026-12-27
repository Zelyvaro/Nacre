// L'île. Trois formes : un trait quand une fenêtre passe dessous, une pastille, et un panneau quand la souris vient dessus.
#include "ile.h"
#include "panneau.h"

wstring DureeTexte(int s) { s = std::max(0, s); return s >= 3600 ? Format(L"%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : Format(L"%d:%02d", s / 60, s % 60); }
static double Heure() { FILETIME f; GetSystemTimeAsFileTime(&f); return ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e7; }

// ── Minuteurs et chronomètre : gardés dans un fichier, ils survivent à une relance ──
struct Minut { int id; double fin, reste; int duree; double Reste() const { return fin > 0 ? fin - Heure() : reste; } };
static vector<Minut> g_min; static double g_chrono = 0, g_cumul = 0; static bool g_chr = false; static int g_nid = 1;   // g_chrono : départ, 0 à l'arrêt
static wstring FichierMin() { return Donnees() + L"\\minuteurs.txt"; }
static void MinEcrire() { if (g_min.empty() && !g_chr) { DeleteFileW(FichierMin().c_str()); return; } wstring s; for (auto& m : g_min) s += Format(L"%.1f\t%.1f\t%d\n", m.fin, m.reste, m.duree); if (g_chr) s += Format(L"c\t%.1f\t%.1f\n", g_chrono, g_cumul); EcrireFichier(FichierMin(), Utf8(s)); }
static void MinLire() { for (auto& l : Couper(Utf16(LireFichier(FichierMin())), L'\n')) { auto c = Couper(l, L'\t'); if (c.size() < 3) continue; if (c[0] == L"c") { g_chr = true; g_chrono = _wtof(c[1].c_str()); g_cumul = _wtof(c[2].c_str()); } else { Minut m{ g_nid++, _wtof(c[0].c_str()), _wtof(c[1].c_str()), _wtoi(c[2].c_str()) }; if (m.fin <= 0 || m.fin > Heure()) g_min.push_back(m); } } }
static double Chrono() { return g_cumul + (g_chrono > 0 ? Heure() - g_chrono : 0); }

// ── Micro et caméra : Windows note chaque usage dans le registre, on attend ses changements ──
struct Ecoute { wstring app; bool cam; bool operator==(const Ecoute& o) const { return app == o.app && cam == o.cam; } };
static vector<Ecoute> EcoutesLire() {
    vector<Ecoute> v; for (bool cam : { false, true }) for (bool np : { false, true }) {
        HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, (wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\") + (cam ? L"webcam" : L"microphone") + (np ? L"\\NonPackaged" : L"")).c_str(), 0, KEY_READ, &k)) continue;
        wchar_t n[512]; for (DWORD i = 0, t = 512; !RegEnumKeyExW(k, i, n, &t, nullptr, nullptr, nullptr, nullptr); i++, t = 512) { ULONGLONG a = 0, b = 1; DWORD z = 8; if (RegGetValueW(k, n, L"LastUsedTimeStart", RRF_RT_QWORD, nullptr, &a, &z) || (z = 8, RegGetValueW(k, n, L"LastUsedTimeStop", RRF_RT_QWORD, nullptr, &b, &z)) || !a || b) continue; wstring s = n; if (np) { size_t p = s.rfind(L'#'); if (p != wstring::npos) s = s.substr(p + 1); if (s.size() > 4) s.resize(s.size() - 4); } else { s = s.substr(0, s.find(L'_')); size_t p = s.rfind(L'.'); if (p != wstring::npos) s = s.substr(p + 1); } if (!s.empty()) s[0] = towupper(s[0]); v.push_back({ s, cam }); }
        RegCloseKey(k);
    } return v;
}

struct Ressort { float x = 0, v = 0; bool Vers(float c, float dt) { for (int i = 0; i < 4; i++) { float d = dt / 4; v += ((c - x) * 330 - v * 27) * d; x += v * d; } if (fabsf(c - x) < .15f && fabsf(v) < 2) { x = c; v = 0; return false; } return true; } };

static bool g_effacee = false;
struct Ile : Surface {
    enum { RIEN, TRAIT, PETITE, GRANDE }; static constexpr float LG = 424, HMAX = 330, HP = 38, M_ = 20;
    Moniteur m; Media md; vector<Ecoute> ec; Ressort rl, rh, rr; float op = 0; int forme = RIEN, jt = 0, js = 0; bool trait = false, dessus = false, jeu = false, grand = false, bat = false, sonne = false; double fini = 0; float niv[4]{ .3f, .5f, .4f, .3f };
    const char* di = nullptr; wstring dt_; float dn = -1; int jd = 0;                // ce qu'on dit un instant (volume)
    const wchar_t* Nom() override { return L"Île Nacre"; }
    bool Mus() const { return md.la && (md.lecture || dessus) && !Devant(); }
    // l'app qui joue est déjà devant : inutile de répéter ce qu'elle montre
    bool Devant() const { if (md.app.empty() || g_essai) return false; wstring a = Bas(md.app), c; if (a.size() > 4 && a.substr(a.size() - 4) == L".exe") a.resize(a.size() - 4); a = a.substr(0, a.find(L'!')); for (auto& f : g_fen) if (f.h == g_active) c = Bas(f.cle); return !c.empty() && c.find(a) != wstring::npos; }
    bool Quoi() const { return Mus() || !g_min.empty() || g_chr || !ec.empty() || sonne; }

    void Cadrer(bool g) { grand = g; float w = (g ? LG : 380) + 2 * M_, h = (g ? HMAX : HP) + 2 * M_; int pw = (int)(w * ech), ph = (int)(h * ech); Placer((m.r.left + m.r.right - pw) / 2, m.r.top + (int)((6 - M_) * ech), pw, ph); }
    void Place() { m = Moniteurs()[0]; ech = m.ech; Cadrer(forme == GRANDE); }
    void Traverser(bool v) { if (v == jeu) return; jeu = v; LONG_PTR e = GetWindowLongPtrW(h, GWL_EXSTYLE); SetWindowLongPtrW(h, GWL_EXSTYLE, v ? e | WS_EX_TRANSPARENT : e & ~(LONG_PTR)WS_EX_TRANSPARENT); if (v) dessus = false; }
    void Forme_(int f) {
        if (f != RIEN && !visible) { rl.x = HP; rh.x = 26; rr.x = 13; rl.v = rh.v = rr.v = 0; op = 0; anims.clear(); Cadrer(f == GRANDE); Montrer(false); phase = 0; decal = 0; }
        if (f == forme) { if (visible) Redessiner(); return; } forme = f; int j = ++jt; if (f == GRANDE && !grand) { Cadrer(true); Rendre(); }
        if (f != GRANDE && grand) Plus_tard(650, [this, j] { if (jt == j && visible) { Cadrer(false); Rendre(); } }); if (f == RIEN) Plus_tard(420, [this, j] { if (jt == j) Cacher(false); }); Redessiner(); Battre();
    }
    // la seule question : quelle forme prendre maintenant
    void Voir() {
        if (!R.ile || g_effacee) { Forme_(RIEN); return; } bool plein = !g_essai && PleinEcran(m.h); Traverser(plein);
        if (plein) { bool ok = R.ileJeu && md.la && md.lecture && !Devant(); trait = false; Forme_(ok || sonne ? PETITE : RIEN); if (visible) SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return; }
        int cx = (m.r.left + m.r.right) / 2, d = (int)(70 * ech); RECT b{ cx - d, m.r.top, cx + d, m.r.top + (int)(44 * ech) }, r, x; trait = false; if (!g_essai) for (auto& f : g_fen) if (!f.mini && f.mon == m.h && GetWindowRect(f.h, &r) && IntersectRect(&x, &r, &b)) { trait = true; break; }
        if (!Quoi() && !di) Forme_(RIEN); else if (dessus && Quoi()) Forme_(GRANDE); else Forme_(trait && !di && !sonne ? TRAIT : PETITE);
    }
    // battement : barres de musique et secondes, seulement quand on les voit
    void Battre() {
        if (bat || !visible || g_essai) return; bool mus = Mus() && md.lecture && !jeu && forme == PETITE, sec = !g_min.empty() || g_chrono > 0 || (forme == GRANDE && Mus() && md.lecture); if (!mus && !sec) return; bat = true;
        Plus_tard(mus ? 100 : 500, [this] { bat = false; if (!visible) return; if (Mus() && md.lecture && !jeu && forme == PETITE) { float p = sqrtf(std::clamp(SonNiveau(), 0.f, 1.f)); static const float K[] = { .75f, 1.f, .85f, .6f }; for (int i = 0; i < 4; i++) { float c = std::clamp(p * K[i] * (.65f + .7f * rand() / RAND_MAX), .16f, 1.f); niv[i] += (c - niv[i]) * (c > niv[i] ? .7f : .35f); } } Redessiner(); Battre(); });
    }
    void Entre_() override { js++; if (jeu || dessus) return; int j = js; Plus_tard(110, [this, j] { if (js != j || !visible) return; dessus = true; Voir(); }); }
    void Sorti() override { int j = ++js; Plus_tard(260, [this, j] { if (js != j) return; dessus = false; Voir(); }); }

    void Barres(Toile& g, float x, float cy, float a) { for (int i = 0; i < 4; i++) { float t = md.lecture ? 16 * (jeu ? .3f + .18f * (i * 7 % 4) : niv[i]) : 3; g.Nacre(Boite(x + i * 5, cy - t / 2, 3, t), 1.5f, a); } }
    void Image_(Toile& g, Rf r, float ray, float a) { if (md.image) { ComPtr<ID2D1BitmapBrush> b; g.rt->CreateBitmapBrush(md.image.Get(), &b); float k = (r.right - r.left) / md.image->GetSize().width; b->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(r.left, r.top)); b->SetOpacity(a); g.rt->FillRoundedRectangle({ r, ray, ray }, b.Get()); } else { g.Nacre(r, ray, a); g.Icone("musique", (r.left + r.right) / 2, (r.top + r.bottom) / 2, (r.right - r.left) * .55f, Fondu(T.surAccent, a)); } }
    static void Rond(Toile& g, bool cam, float x, float y, float a) { g.Plein(Boite(x - 4, y - 4, 8, 8), 4, C(cam ? 0x4FD6A5 : 0xFF9F2E, a)); }
    double Pos() const { double p = md.pos + (md.lecture ? Maintenant() - md.quand : 0); return md.duree > 0 ? std::clamp(p, 0., md.duree) : p; }
    void Cadran(Toile& g, float x, float cy, float ray, const Minut& mi, float a) { float t = mi.duree > 0 ? (float)std::clamp(mi.Reste() / mi.duree, 0., 1.) : 0; g.Contour(Boite(x, cy - ray, ray * 2, ray * 2), ray, Fondu(T.doux, .35f * a), 2.2f); if (t <= .004f) return; ComPtr<ID2D1Factory> f; ComPtr<ID2D1PathGeometry> p; ComPtr<ID2D1GeometrySink> s; g.rt->GetFactory(&f); f->CreatePathGeometry(&p); p->Open(&s); float an = 6.28318f * std::min(t, .999f), cx = x + ray; s->BeginFigure({ cx, cy - ray }, D2D1_FIGURE_BEGIN_HOLLOW); s->AddArc({ { cx + ray * sinf(an), cy - ray * cosf(an) }, { ray, ray }, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, t > .5f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL }); s->EndFigure(D2D1_FIGURE_END_OPEN); s->Close(); ComPtr<ID2D1SolidColorBrush> b; g.rt->CreateSolidColorBrush(Fondu(T.acc[1], a), &b); g.rt->DrawGeometry(p.Get(), b.Get(), 2.2f); }

    // pastille : dessinée à partir de x, rend sa largeur ; a < 0 ne fait que mesurer
    float Petite(Toile& g, float x, float cy, float a) {
        float x0 = x; bool d = a > .01f; if (di) { x += 14; if (d) g.Icone(di, x + 9, cy, 18, Fondu(T.texte, a)); x += 28; if (dn >= 0) { float k = Anim(-20, dn, 22); if (d) { g.Plein({ x, cy - 3, x + 130, cy + 3 }, 3, Fondu(T.plein, a)); if (k > .01f) g.Nacre({ x, cy - 3, x + std::max(6.f, 130 * k), cy + 3 }, 3, a); g.Texte(dt_, Boite(x + 130, cy - 14, 44, 28), 13.f, 650, Fondu(T.texte, a), Droite); } x += 174; } else { float l = std::min(250.f, g.Largeur(dt_, 13, 600) + 3); if (d) g.Texte(dt_, Boite(x, cy - 14, l, 28), 13, 600, Fondu(T.texte, a)); x += l; } return x + 16 - x0; }
        bool mus = Mus(); auto ecart = [&] { if (x > x0 + 13) x += 14; }; if (mus) { x += 6; if (d) Image_(g, Boite(x, cy - 13, 26, 26), 13, a); x += 36; float l = std::min(190.f, g.Largeur(md.titre, 13, 600) + 3); if (d) g.Texte(md.titre, Boite(x, cy - 14, l, 28), 13, 600, Fondu(T.texte, a)); x += l + 12; if (d) Barres(g, x, cy, a); x += 18; } else x += 13;
        if (sonne) { ecart(); if (d) g.Icone("cloche", x + 9, cy, 17, Fondu(T.acc[1], a)); x += 26; float l = g.Largeur(L"Minuteur terminé", 13, 650) + 3; if (d) g.Texte(L"Minuteur terminé", Boite(x, cy - 14, l, 28), 13, 650, Fondu(T.texte, a)); x += l; }
        else if (!g_min.empty()) { ecart(); auto p = &g_min[0]; for (auto& z : g_min) if (z.Reste() < p->Reste()) p = &z; if (d) Cadran(g, x, cy, 8, *p, a); x += 24; wstring s = DureeTexte((int)ceil(p->Reste())); float l = s.size() * 7.4f + 2; if (d) g.Texte(s, Boite(x, cy - 14, l + 4, 28), 13.5f, 650, Fondu(p->fin > 0 ? T.texte : T.doux, a)); x += l; }
        if (g_chr) { ecart(); if (d) g.Icone("horloge", x + 8, cy, 16, Fondu(T.acc[1], a)); x += 24; wstring s = DureeTexte((int)Chrono()); float l = s.size() * 7.4f + 2; if (d) g.Texte(s, Boite(x, cy - 14, l + 4, 28), 13.5f, 650, Fondu(g_chrono > 0 ? T.texte : T.doux, a)); x += l; }
        if (!ec.empty()) { bool seul = x < x0 + 14; ecart(); for (bool cam : { false, true }) { bool la = false; for (auto& e : ec) la |= e.cam == cam; if (!la) continue; if (seul) { if (d) g.Icone(cam ? "video" : "micro", x + 8, cy, 16, Fondu(T.texte, a)); x += 22; } if (d) Rond(g, cam, x + 4, cy, a); x += 14; } x -= 6; } return x + 14 - x0;
    }
    void Bouton_(Toile& g, int id, Rf r, const char* ic, float a, Fn f, bool fort = false, float t = 18) { float s = Sur(id), z = 1 - .06f * Anim(-id - 100, appui == id ? 1.f : 0.f, 30); Rf q{ r.left + (r.right - r.left) * (1 - z) / 2, r.top + (r.bottom - r.top) * (1 - z) / 2, r.right - (r.right - r.left) * (1 - z) / 2, r.bottom - (r.bottom - r.top) * (1 - z) / 2 }; if (fort) { g.Nacre(q, 14, a); g.Plein(q, 14, C(0xFFFFFF, .14f * s * a)); } else g.Plein(q, 14, Fondu(T.plein, s * a)); g.Icone(ic, (r.left + r.right) / 2, (r.top + r.bottom) / 2, t, Fondu(fort ? T.surAccent : T.texte, a)); if (a > .6f) Ajouter(id, r, f); }
    float Grande(Toile& g, float x, float y, float a) {
        float y0 = y, w = LG - 40; bool d = a > .01f; x += 20; y += 18; bool un = true; auto ecart = [&] { if (!un) y += 12; un = false; };
        if (Mus()) {
            ecart(); if (d) {
                Image_(g, Boite(x, y, 60, 60), 16, a); if (a > .6f) Ajouter(5, Boite(x, y, w - 160, 60), [this] { wstring c = Bas(md.app); for (auto& f : g_fen) { wstring k = Bas(f.cle); if (!c.empty() && k.find(c.substr(0, c.find_first_of(L".!"))) != wstring::npos) { Activer(f.h); return; } } if (AppParId(md.app)) LancerApp(md.app); });
                g.Texte(md.titre, Boite(x + 74, y + 7, w - 74 - 152, 26), 15, 650, Fondu(T.texte, a)); g.Texte(md.artiste, Boite(x + 74, y + 31, w - 74 - 152, 22), 13, 450, Fondu(T.doux, a)); float bx = x + w - 142; auto act = [this](int q) { return [this, q] { MediaAction(q); if (!q) { md.pos = Pos(); md.quand = Maintenant(); md.lecture = !md.lecture; } Redessiner(); Battre(); }; };
                Bouton_(g, 1, Boite(bx, y + 9, 44, 42), "precedent", a, act(2)); Bouton_(g, 2, Boite(bx + 49, y + 9, 44, 42), md.lecture ? "pause" : "lecture", a, act(0), true, 19); Bouton_(g, 3, Boite(bx + 98, y + 9, 44, 42), "suivant", a, act(1)); } y += 60;
            if (md.duree > 1) { y += 14; if (d) { double p = tenu >= 0 ? tenu * md.duree : Pos(); float k = (float)(p / md.duree), s = Anim(-30, survol == 4 || appui == 4 ? 1.f : 0.f), e = 2 + s; g.Plein({ x, y + 4 - e, x + w, y + 4 + e }, e, Fondu(T.plein, a)); if (k > .004f) g.Nacre({ x, y + 4 - e, x + std::max(2 * e, w * k), y + 4 + e }, e, a); if (s > .02f) g.Plein({ x + w * k - 6 * s, y + 4 - 6 * s, x + w * k + 6 * s, y + 4 + 6 * s }, 6, Fondu(T.texte, a * s)); g.Texte(DureeTexte((int)p), Boite(x, y + 11, 70, 18), 11.5f, 500, Fondu(T.doux, a)); g.Texte(DureeTexte((int)md.duree), Boite(x + w - 70, y + 11, 70, 18), 11.5f, 500, Fondu(T.doux, a), Droite); if (a > .6f) { Ajouter(4, Boite(x, y - 6, w, 20), {}); zones.back().glisse = [this, x, w](float mx, float) { tenu = std::clamp((mx - x) / w, 0.f, 1.f); Redessiner(); }; } } y += 28; }
        }
        auto ligne = [&](const wstring& t, float taille) { if (d) g.Texte(t, Boite(x + 36, y, w - 140, 34), taille, 650, Fondu(T.texte, a)); };
        for (size_t i = 0; i < g_min.size() && i < 3; i++) { auto z = g_min[i]; int id = 10 + z.id * 4 % 4000; ecart(); if (d) { Cadran(g, x + 3, y + 17, 10, z, a); ligne(DureeTexte((int)ceil(z.Reste())), 21); Bouton_(g, id, Boite(x + w - 82, y - 1, 38, 36), z.fin > 0 ? "pause" : "lecture", a, [this, q = z.id] { for (auto& e : g_min) if (e.id == q) { if (e.fin > 0) { e.reste = e.Reste(); e.fin = 0; } else e.fin = Heure() + e.reste; } MinEcrire(); Redessiner(); Battre(); }, false, 16); Bouton_(g, id + 1, Boite(x + w - 40, y - 1, 38, 36), "croix", a, [this, q = z.id] { g_min.erase(std::remove_if(g_min.begin(), g_min.end(), [q](auto& e) { return e.id == q; }), g_min.end()); MinEcrire(); Voir(); }, false, 14); } y += 34; }
        if (g_chr) { ecart(); if (d) { g.Icone("horloge", x + 13, y + 17, 20, Fondu(T.acc[1], a)); ligne(DureeTexte((int)Chrono()), 21); Bouton_(g, 6, Boite(x + w - 82, y - 1, 38, 36), g_chrono > 0 ? "pause" : "lecture", a, [this] { if (g_chrono > 0) { g_cumul = Chrono(); g_chrono = 0; } else g_chrono = Heure(); MinEcrire(); Redessiner(); Battre(); }, false, 16); Bouton_(g, 7, Boite(x + w - 40, y - 1, 38, 36), "croix", a, [this] { g_chr = false; g_chrono = g_cumul = 0; MinEcrire(); Voir(); }, false, 14); } y += 34; }
        for (size_t i = 0; i < ec.size() && i < 3; i++) { ecart(); if (d) { g.Icone(ec[i].cam ? "video" : "micro", x + 13, y + 14, 18, Fondu(T.texte, a)); g.Texte(ec[i].app, Boite(x + 36, y, w - 70, 28), 14, 600, Fondu(T.texte, a)); Rond(g, ec[i].cam, x + w - 12, y + 14, a); } y += 28; }
        if (sonne && g_min.empty()) { ecart(); if (d) { g.Icone("cloche", x + 13, y + 14, 19, Fondu(T.acc[1], a)); g.Texte(L"Minuteur terminé", Boite(x + 36, y, w - 60, 28), 14.5f, 650, Fondu(T.texte, a)); } y += 28; } return y + 18 - y0;
    }
    float tenu = -1;
    void Peindre(Toile& g) override {
        float cx = L() / 2, y = M_, dt2 = (float)std::clamp(dt, .001, .034), lp = Petite(g, 0, 0, -1), hg = forme == GRANDE ? std::min(HMAX, Grande(g, 0, 0, -1)) : 0, bl = forme == GRANDE ? LG : forme == TRAIT ? 96 : forme == RIEN ? 30 : std::clamp(lp, HP, 380.f), bh = forme == GRANDE ? hg : forme == TRAIT ? 7 : forme == RIEN ? 20 : HP;
        bool b1 = rl.Vers(bl, dt2), b2 = rh.Vers(bh, dt2), b3 = rr.Vers(forme == GRANDE ? 28 : bh / 2, dt2); if (b1 || b2 || b3) bouge = true; float vo = forme == RIEN ? 0.f : 1.f; op += (vo - op) * (1 - expf(-14 * dt2)); if (fabsf(vo - op) > .01f) bouge = true; else op = vo; alpha = op; decal = 0;
        float w = std::max(6.f, rl.x), ht = std::max(4.f, rh.x), ray = std::clamp(rr.x, 2.f, std::min(w, ht) / 2); Rf Q = Boite(cx - w / 2, y, w, ht); g.Ombre(Q, ray, forme == GRANDE ? 12.f : 6.f, T.clair ? .14f : .3f); g.Plein(Q, ray, T.fond); float fg = Anim(-1, forme == GRANDE ? 1.f : 0.f, forme == GRANDE ? 13.f : 26.f), fp = Anim(-2, forme == PETITE ? 1.f : 0.f, forme == PETITE ? 13.f : 26.f), ft = Anim(-3, forme == TRAIT ? 1.f : 0.f, 16);
        if (md.image && fg > .01f && Mus()) g.Degrade2(Q, ray, Fondu(md.teinte, .30f * fg), Fondu(md.teinte, .02f)); g.Contour(Q, ray, T.trait);
        if (ft > .01f && Mus() && md.duree > 1) g.Nacre({ Q.left, Q.top, Q.left + std::max(ht, w * (float)(Pos() / md.duree)), Q.bottom }, ray, .9f * ft); else if (ft > .01f) g.Nacre(Q, ray, .55f * ft);
        g.Decouper(Q); if (fp > .01f) Petite(g, cx - lp / 2, y + HP / 2 - (HP - ht) * .5f * (ht < HP ? 1 : 0), fp); if (fg > .01f) Grande(g, cx - LG / 2, y, fg); g.FinDecouper();
        // presque transparent, mais attrapé par la souris : la pousser contre le bord de l'écran suffit
        if (forme == TRAIT || forme == PETITE) { float e = forme == TRAIT ? 14.f : 0.f; g.Plein({ Q.left - e, 0, Q.right + e, Q.bottom + (e ? 3 : 0) }, 0, C(0, .008f)); Ajouter(90, { Q.left - e, 0, Q.right + e, Q.bottom + (e ? 3 : 0) }, {}); }
    }
    LRESULT Message(UINT u, WPARAM, LPARAM, bool&) override { if (u == WM_LBUTTONUP && tenu >= 0) { double p = tenu * md.duree; MediaAller(p); md.pos = p; md.quand = Maintenant(); Plus_tard(20, [this] { tenu = -1; Redessiner(); }); } return 0; }
    void Seconde() {
        bool fin = false; for (size_t i = 0; i < g_min.size();) if (g_min[i].fin > 0 && g_min[i].Reste() <= 0) { g_min.erase(g_min.begin() + i); fin = true; } else i++;
        if (fin) { MinEcrire(); sonne = true; int k = 0; for (int i = 0; i < 3; i++) Plus_tard(10 + 900 * k++, [] { if (!g_essai) MessageBeep(MB_ICONASTERISK); }); Plus_tard(9000, [this] { sonne = false; Voir(); }); if (visible) SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); } Voir();
    }
};
static Ile* g_ile = nullptr;
void IleRefaire() { if (g_ile) { g_ile->Place(); g_ile->Voir(); } }
void IleEffacer(bool o) { if (o == g_effacee) return; g_effacee = o; if (g_ile) g_ile->Voir(); }
void IleVoir() { if (g_ile) g_ile->Seconde(); }
void IleDebut() {
    g_ile = new Ile; g_ile->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); MinLire(); g_ile->Place(); if (g_essai && Env(L"NACRE_OUVRE") != L"ile") return;
    MediaSuivre([](Media m) { if (!g_ile) return; auto& a = g_ile->md; if (m.pareil) { m.image = a.image; m.teinte = a.teinte; } a = m; g_ile->Voir(); g_ile->Battre(); });
    std::thread([] {
        HANDLE e = CreateEventW(nullptr, FALSE, FALSE, nullptr); HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore", 0, KEY_READ, &k)) return; vector<Ecoute> av;
        for (;;) { if (RegNotifyChangeKeyValue(k, TRUE, REG_NOTIFY_CHANGE_LAST_SET | REG_NOTIFY_CHANGE_NAME, e, TRUE)) return; auto v = EcoutesLire(); if (v != av) { av = v; DansInterface([v] { if (g_ile) { g_ile->ec = v; g_ile->Voir(); } }); } WaitForSingleObject(e, INFINITE); Sleep(200); }
    }).detach();
}
bool IleDire(const char* ic, const wstring& t, float v) {
    if (!g_ile || !R.ile || g_ile->jeu || g_ile->dessus || PleinEcran(g_ile->m.h)) return false; auto i = g_ile; if (!i->di || (i->dn < 0) != (v < 0)) i->anims[-20] = v; i->di = ic; i->dt_ = t; i->dn = v; int j = ++i->jd; i->Voir(); Plus_tard(1500, [i, j] { if (i->jd == j) { i->di = nullptr; i->Voir(); } }); return true;
}
void MinuteurAjouter(int s) { if (s < 1 || s > 86400) return; g_min.push_back({ g_nid++, Heure() + s, 0, s }); MinEcrire(); if (g_ile) { g_ile->Voir(); g_ile->Battre(); } }
void ChronoBasculer() { if (g_chr) { g_chr = false; g_chrono = g_cumul = 0; } else { g_chr = true; g_cumul = 0; g_chrono = Heure(); } MinEcrire(); if (g_ile) { g_ile->Voir(); g_ile->Battre(); } }
bool ChronoLa() { return g_chr; }

void PhotosIle(const wstring& d) {
    Ile i; i.Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); i.Place(); auto prise = [&](const wchar_t* n, int f) { i.forme = f; i.Cadrer(f == Ile::GRANDE); i.Rendre(); for (int k = 0; k < 90; k++) { i.dernier = Maintenant() - .02; i.Rendre(); } i.PhotoTelle(d + L"\\ile-" + n + L".png"); };
    i.md.la = i.md.lecture = true; i.md.titre = L"Midnight City"; i.md.artiste = L"M83"; i.md.duree = 243; i.md.pos = 96; i.md.quand = Maintenant(); vector<uint32_t> px(116 * 116); for (int y = 0; y < 116; y++) for (int x = 0; x < 116; x++) { int r = 230 - y, g = 70 + x / 2, b = 120 + y; px[y * 116 + x] = 0xFF000000 | r << 16 | g << 8 | b; } i.md.image = BitmapDe(px.data(), 116, 116); i.md.teinte = C(0xC06BB0); i.niv[0] = .5f; i.niv[1] = .95f; i.niv[2] = .7f; i.niv[3] = .4f;
    prise(L"musique", Ile::PETITE); prise(L"trait", Ile::TRAIT); prise(L"ouverte", Ile::GRANDE); i.ec = { { L"Discord", false }, { L"Chrome", true } }; g_min.push_back({ 1, Heure() + 372.4, 0, 600 }); prise(L"tout", Ile::PETITE); prise(L"tout-ouverte", Ile::GRANDE); i.md.la = false; prise(L"minuteur", Ile::PETITE); g_min.clear(); prise(L"micro", Ile::PETITE); i.di = "son"; i.dn = .62f; i.anims[-20] = .62f; i.dt_ = L"62"; prise(L"volume", Ile::PETITE);
}
