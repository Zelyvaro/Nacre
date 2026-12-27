// Dispositions : une fenêtre tenue contre le haut de l'écran fait descendre les plans ; elle se pose dans la zone choisie,
// puis les autres fenêtres sont proposées pour le reste. Rien ne tourne tant qu'aucune fenêtre n'est déplacée.
#include "panneau.h"
#include "ile.h"

struct ZoneD { float x, y, l, h; };
struct Decoupage { vector<ZoneD> z; bool suite; };               // suite : les zones restantes se proposent aux autres fenêtres
static const vector<Decoupage> PLANS = {
    { { { 0, 0, .5f, 1 }, { .5f, 0, .5f, 1 } }, true },
    { { { 0, 0, .66f, 1 }, { .66f, 0, .34f, 1 } }, true },
    { { { 0, 0, .34f, 1 }, { .34f, 0, .66f, 1 } }, true },
    { { { 0, 0, .3333f, 1 }, { .3333f, 0, .3334f, 1 }, { .6667f, 0, .3333f, 1 } }, true },
    { { { 0, 0, .25f, 1 }, { .25f, 0, .5f, 1 }, { .75f, 0, .25f, 1 } }, true },
    { { { 0, 0, .5f, 1 }, { .5f, 0, .5f, .5f }, { .5f, .5f, .5f, .5f } }, true },
    { { { 0, 0, .5f, .5f }, { 0, .5f, .5f, .5f }, { .5f, 0, .5f, 1 } }, true },
    { { { 0, 0, .5f, .5f }, { .5f, 0, .5f, .5f }, { 0, .5f, .5f, .5f }, { .5f, .5f, .5f, .5f } }, true },
    { { { .09f, .07f, .82f, .86f }, { .27f, .22f, .46f, .56f } }, false },     // au centre, en grand ou en petit
    { { { 0, 0, 1, 1 } }, false },
};
static constexpr int COLS = 5, PLEIN = 9 * 8, GAUCHE = 100, DROITE = 101, HG = 102, HD = 103, BG = 104, BD = 105;
static bool Debout(const RECT& t) { return t.bottom - t.top > t.right - t.left; }
static ZoneD Tournee(ZoneD z, bool debout) { return debout ? ZoneD{ z.y, z.x, z.h, z.l } : z; }
static RECT ZoneDe(int id, const RECT& t) {
    static const ZoneD bords[] = { { 0, 0, .5f, 1 }, { .5f, 0, .5f, 1 }, { 0, 0, .5f, .5f }, { .5f, 0, .5f, .5f }, { 0, .5f, .5f, .5f }, { .5f, .5f, .5f, .5f } };
    ZoneD z = id >= 100 ? bords[id - 100] : Tournee(PLANS[id / 8].z[id % 8], Debout(t)); float w = (float)(t.right - t.left), h = (float)(t.bottom - t.top);
    return { t.left + (int)lroundf(z.x * w), t.top + (int)lroundf(z.y * h), t.left + (int)lroundf((z.x + z.l) * w), t.top + (int)lroundf((z.y + z.h) * h) };
}
static wstring g_icone; static bool g_la = false;
static void Finir(HWND h, int id, const Moniteur& m, RECT avant);

// ── Le verre qui montre où la fenêtre ira ──
struct Vitre : Surface {
    Vitre() { topmost = false; } const wchar_t* Nom() override { return L"Place Nacre"; }
    void Aller(RECT z, float e, HWND sous) { ech = e; Placer(z.left, z.top, z.right - z.left, z.bottom - z.top); anims.clear(); Montrer(false); if (sous) SetWindowPos(h, sous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    void Peindre(Toile& g) override {
        Rf p{ 9, 9, L() - 9, Ha() - 9 }; float r = 24, c = std::min(92.f, std::min(L(), Ha()) * .3f), cx = L() / 2, cy = Ha() / 2; g.Plein(p, r, Fondu(T.fond, .46f)); g.Nacre(p, r, .20f); g.Contour({ p.left + 2, p.top + 2, p.right - 2, p.bottom - 2 }, r - 2, C(0xFFFFFF, .16f)); g.NacreContour(p, r, 1, 2.4f);
        g.Halo(cx, cy, c * 1.7f, Fondu(T.acc[1], .28f)); g.App(g_icone, Boite(cx - c / 2, cy - c / 2, c, c));
    }
};
static Vitre* g_vitres[2]; static int g_v = 0, g_montree = -1; static RECT g_zone{};
static void Vitrer(int id, const Moniteur& m, HWND sous) {
    RECT z = id < 0 ? RECT{} : ZoneDe(id, m.travail); if (id == g_montree && EqualRect(&z, &g_zone)) return; g_montree = id; g_zone = z;
    for (auto& v : g_vitres) if (!v) { v = new Vitre; v->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT); }
    if (g_vitres[g_v]->visible) g_vitres[g_v]->Cacher(); if (id < 0) return; g_v ^= 1; g_vitres[g_v]->Aller(z, m.ech, sous);
}

// ── Les plans ──
struct Rideau : Surface {
    static constexpr float PAD = 16, E = 10; Moniteur m; int vise = -1, jeton = 0; float cw = 104, ch = 60, dep = 0; bool replie = false, main = false; HWND cible = nullptr; RECT avant{}; Rf P{};
    const wchar_t* Nom() override { return L"Dispositions Nacre"; }
    void Preparer(int cx, const Moniteur& mo, bool aLaMain) {
        m = mo; ech = m.ech; main = aLaMain; replie = false; jeton++; vise = -1; bool d = Debout(m.travail); cw = d ? 64.f : 104.f; ch = d ? 104.f : 60.f; float w = COLS * cw + (COLS - 1) * E + 2 * PAD, h_ = 2 * ch + E + 2 * PAD; int pw = (int)((w + 2 * MG) * ech), ph = (int)((h_ + 2 * MG) * ech), b = (int)((MG - 8) * ech);
        int x = std::clamp(cx - pw / 2, (int)m.r.left - b, std::max((int)m.r.left - b, (int)m.r.right - pw + b)); dep = (cx - x) / ech; Placer(x, m.travail.top + (int)((10 - MG) * ech), pw, ph); P = Boite(MG, MG, w, h_); anims.clear(); anims[-10] = 0;
    }
    void Aller(int cx, const Moniteur& mo, bool aLaMain) {
        Preparer(cx, mo, aLaMain); Montrer(false); phase = 0; decal = 0; if (main) SetTimer(h, 9, 30, nullptr); IleEffacer(true);
    }
    bool Partir() override { if (replie) return false; replie = true; KillTimer(h, 9); IleEffacer(false); int j = ++jeton; Redessiner(); Plus_tard(180, [this, j] { if (jeton == j && replie) Cacher(false); }); return true; }
    Rf Carte(int i) const { return Boite(P.left + PAD + (i % COLS) * (cw + E), P.top + PAD + (i / COLS) * (ch + E), cw, ch); }
    Rf Case(int i, int j) const { Rf c = Carte(i); ZoneD z = Tournee(PLANS[i].z[j], Debout(m.travail)); float x = c.left + 5, y = c.top + 5, w = cw - 10, k = ch - 10; return { x + z.x * w + 1.5f, y + z.y * k + 1.5f, x + (z.x + z.l) * w - 1.5f, y + (z.y + z.h) * k - 1.5f }; }
    bool Dans(POINT p, float marge) const { float x = (p.x - X) / ech, y = (p.y - Y) / ech; return x > P.left - marge && x < P.right + marge && y > P.top - marge && y < P.bottom + marge; }
    // la zone sous la souris ; entre deux, la plus proche de la même carte
    int Sous_(POINT p) const {
        float x = (p.x - X) / ech, y = (p.y - Y) / ech; for (int i = 0; i < (int)PLANS.size(); i++) { Rf c = Carte(i); if (x < c.left || x >= c.right || y < c.top || y >= c.bottom) continue;
            int n = (int)PLANS[i].z.size(), best = 0; float d = 1e9f; for (int j = 0; j < n; j++) { Rf z = Case(i, j); float dx = std::max({ z.left - x, x - z.right, 0.f }), dy = std::max({ z.top - y, y - z.bottom, 0.f }), q = dx * dx + dy * dy; if (q <= d) { d = q; best = j; } } return i * 8 + best; } return -1;
    }
    void Viser_(int z) { if (z == vise) return; vise = z; Redessiner(); }
    LRESULT Message(UINT ms, WPARAM w, LPARAM, bool& fait) override {      // ouvert au clavier : Win + Z
        if (ms == WM_TIMER && w == 9) {
            fait = true; POINT p; GetCursorPos(&p); int z = Sous_(p); bool clic = GetAsyncKeyState(VK_LBUTTON) < 0; if (GetAsyncKeyState(VK_ESCAPE) < 0 || !IsWindow(cible) || (clic && !Dans(p, 4))) { Vitrer(-1, m, nullptr); Cacher(); return 0; }
            Viser_(z); Vitrer(z, m, cible);
        }
        if (ms == WM_LBUTTONUP && main && vise >= 0) { fait = true; int z = vise; HWND c = cible; Moniteur mo = m; RECT a = avant; Cacher(); Finir(c, z, mo, a); } return 0;
    }
    void Peindre(Toile& g) override {
        float t = Anim(-10, replie ? 0.f : 1.f, replie ? 24.f : 13.f), e = t + sinf(t * 3.1416f) * (replie ? 0.f : .07f), k = std::min(e, 1.f); alpha = std::clamp(t * 3.f, 0.f, 1.f);
        float w0 = 90, cx = dep + ((P.left + P.right) / 2 - dep) * k, w = w0 + (P.right - P.left - w0) * e, b = P.top + 8 + (P.bottom - P.top - 8) * e; Rf q{ cx - w / 2, P.top, cx + w / 2, b }; g.Panneau(q, std::min(26.f, (b - P.top) / 2)); g.Decouper(q);
        for (int i = 0; i < (int)PLANS.size(); i++) {
            float ta = std::clamp((t * 1.5f - .3f - (i % COLS) * .04f - (i / COLS) * .08f) / .7f, 0.f, 1.f); if (ta <= 0) continue; bool ici = vise >= 0 && vise / 8 == i; float s = Anim(-20 - i, ici ? 1.f : 0.f, 18), dy = (1 - ta) * -14; Rf c = Carte(i); c.top += dy; c.bottom += dy;
            g.Plein(c, 12, Fondu(T.plein, (.55f + .45f * s) * ta)); if (s > .01f) g.NacreContour(c, 12, .55f * s * ta, 1.2f);
            for (int j = 0; j < (int)PLANS[i].z.size(); j++) {
                Rf z = Case(i, j); z.top += dy; z.bottom += dy; float v = Anim(-100 - i * 8 - j, vise == i * 8 + j ? 1.f : 0.f, 20), r = 7, gr = 1.6f * v; z = { z.left - gr, z.top - gr, z.right + gr, z.bottom + gr }; Coul f = T.clair ? C(0x20242E, .13f) : C(0xFFFFFF, .15f);
                if (i == 8 && j) { g.Plein(z, r, Fondu(T.fond, .75f * ta)); g.Contour(z, r, Fondu(f, ta)); } g.Plein(z, r, Fondu(f, (1 + .5f * s) * ta)); if (v < .01f) continue; g.Ombre(z, r, 7 * v, .22f * v); g.Nacre(z, r, v * ta);
                float o = std::min({ 24.f, z.right - z.left - 4, z.bottom - z.top - 4 }) * (.6f + .4f * v), mx = (z.left + z.right) / 2, my = (z.top + z.bottom) / 2; if (o > 8) g.App(g_icone, Boite(mx - o / 2, my - o / 2, o, o), v * ta);
            }
        }
        g.FinDecouper();
    }
};
static Rideau* Ri() { static Rideau* r = nullptr; if (!r) { r = new Rideau; r->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); } return r; }

// ── Les autres fenêtres, pour les zones qui restent ──
struct Suite : Surface {
    static constexpr float CW = 236, CH = 176; Moniteur m; vector<int> reste; vector<HWND> prises; vector<Fen> f; vector<HTHUMBNAIL> th; int col = 1; float x0 = 0, y0 = 0, cw = CW; HWND devant = nullptr; bool relache = false;
    const wchar_t* Nom() override { return L"Suite Nacre"; } void Vider() { for (auto t : th) DwmUnregisterThumbnail(t); th.clear(); } void Ferme() override { Vider(); KillTimer(h, 9); }
    void Go() {
        Vider(); if (reste.empty()) { if (visible) Cacher(); return; } FenetresRelire(); f.clear(); for (int tour = 0; tour < 2; tour++) for (auto& w : g_fen) if (w.mini == (tour == 1) && std::find(prises.begin(), prises.end(), w.h) == prises.end() && (GetWindowLongPtrW(w.h, GWL_STYLE) & WS_THICKFRAME)) f.push_back(w);
        if (f.empty()) { if (visible) Cacher(); return; } RECT z = ZoneDe(reste[0], m.travail); ech = m.ech; float w = (z.right - z.left) / ech, k = (z.bottom - z.top) / ech; if (w < 250 || k < 200) { if (visible) Cacher(); return; }
        col = std::clamp((int)((w - 44) / 200), 1, std::max(1, (int)f.size())); cw = std::min(CW, (w - 44) / col); int li = std::max(1, (int)((k - 44) / CH)); if ((int)f.size() > col * li) f.resize(col * li); int lignes = ((int)f.size() + col - 1) / col; x0 = (w - col * cw) / 2; y0 = (k - lignes * CH) / 2;
        Placer(z.left, z.top, z.right - z.left, z.bottom - z.top); anims.clear(); Montrer(false); devant = GetForegroundWindow(); relache = false; SetTimer(h, 9, 40, nullptr);
        for (int i = 0; i < (int)f.size(); i++) {
            if (f[i].mini) continue; HTHUMBNAIL t; if (FAILED(DwmRegisterThumbnail(h, f[i].h, &t))) continue; SIZE s{}; DwmQueryThumbnailSourceSize(t, &s); if (!s.cx || !s.cy) { DwmUnregisterThumbnail(t); continue; }
            float bw = cw - 28, bh = CH - 56, q = std::min(bw / s.cx, bh / s.cy), x = x0 + (i % col) * cw + 14 + (bw - s.cx * q) / 2, y = y0 + (i / col) * CH + 42 + (bh - s.cy * q) / 2; DWM_THUMBNAIL_PROPERTIES d{}; d.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE; d.fVisible = TRUE; d.rcDestination = { (int)(x * ech), (int)(y * ech), (int)((x + s.cx * q) * ech), (int)((y + s.cy * q) * ech) }; DwmUpdateThumbnailProperties(t, &d); th.push_back(t);
        }
    }
    void Prendre(HWND w) { RECT a; GetWindowRect(w, &a); if (IsIconic(w)) { WINDOWPLACEMENT p{ sizeof p }; if (GetWindowPlacement(w, &p)) a = p.rcNormalPosition; } PoserEn(w, ZoneDe(reste[0], m.travail), a); Activer(w); prises.push_back(w); reste.erase(reste.begin()); Go(); }
    LRESULT Message(UINT ms, WPARAM w, LPARAM, bool& fait) override {
        if (ms == WM_TIMER && w == 9) { fait = true; bool b = GetAsyncKeyState(VK_LBUTTON) < 0 || GetAsyncKeyState(VK_RBUTTON) < 0; if (!b) relache = true; POINT p; GetCursorPos(&p); RECT r{ X, Y, X + W, Y + H }; HWND a = GetForegroundWindow(); if (GetAsyncKeyState(VK_ESCAPE) < 0 || (relache && b && !PtInRect(&r, p)) || (a && a != devant && a != h && std::find(prises.begin(), prises.end(), a) == prises.end())) Cacher(); } return 0;
    }
    void Peindre(Toile& g) override {
        Rf p{ 9, 9, L() - 9, Ha() - 9 }; g.Plein(p, 24, Fondu(T.fond, .9f)); g.Nacre(p, 24, .05f); g.NacreContour(p, 24, .7f, 1.4f); Ajouter(1, { 0, 0, L(), Ha() }, [this] { Cacher(); });
        for (int i = 0; i < (int)f.size(); i++) {
            Rf r = Boite(x0 + (i % col) * cw + 3, y0 + (i / col) * CH + 3, cw - 6, CH - 6); float s = Sur(10 + i); g.Plein(r, 18, Fondu(T.plein, .35f + .65f * s)); g.NacreContour(r, 18, s, 1.8f); g.App(f[i].cle, Boite(r.left + 12, r.top + 10, 19, 19)); g.Texte(f[i].titre, { r.left + 40, r.top + 3, r.right - 12, r.top + 36 }, 13, 550, T.texte);
            if (f[i].mini) g.App(f[i].cle, Boite((r.left + r.right) / 2 - 26, r.top + 62, 52, 52)); HWND w = f[i].h; Ajouter(10 + i, r, [this, w] { Prendre(w); });
        }
    }
};
static Suite* Su() { static Suite* s = nullptr; if (!s) { s = new Suite; s->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE); } return s; }
static void Finir(HWND h, int id, const Moniteur& m, RECT avant) {
    Vitrer(-1, m, nullptr); if (id == PLEIN) { RECT r; if (MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST) != m.h && GetWindowRect(h, &r)) SetWindowPos(h, nullptr, m.travail.left + 40, m.travail.top + 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); Ranger(h, 0); return; }
    PoserEn(h, ZoneDe(id, m.travail), avant); if (id >= 100 || !PLANS[id / 8].suite) return; auto s = Su(); s->m = m; s->prises = { h }; s->reste.clear(); for (int j = 0; j < (int)PLANS[id / 8].z.size(); j++) if (j != id % 8) s->reste.push_back(id / 8 * 8 + j); Plus_tard(260, [s] { s->Go(); });
}

// ── La fenêtre qu'on tient ──
static struct { HWND h = nullptr; RECT dep{}; POINT c0{}; bool bouge = false, plein = false, contour = false; int vise = -1; double bord = 0; Moniteur m; UINT_PTR t = 0; } G;
static bool Bouton() { return GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) < 0; }
static void Lacher() { if (G.t) KillTimer(nullptr, G.t); G.t = 0; G.h = nullptr; g_la = false; if (Ri()->visible) Ri()->Cacher(); }
static void Suivre() {
    if (!G.h) return; if (!IsWindow(G.h)) { Vitrer(-1, G.m, nullptr); Lacher(); return; } POINT c; GetCursorPos(&c); RECT r; GetWindowRect(G.h, &r); LONG w = r.right - r.left, h = r.bottom - r.top;
    if (!G.bouge) {
        bool taille = w != G.dep.right - G.dep.left || h != G.dep.bottom - G.dep.top; if (taille && !G.plein) { Lacher(); return; }      // on la redimensionne
        if (abs(c.x - G.c0.x) + abs(c.y - G.c0.y) < 8 || (!G.contour && r.left == G.dep.left && r.top == G.dep.top)) return; G.bouge = true; for (auto& f : g_fen) if (f.h == G.h) g_icone = f.cle; if (Su()->visible) Su()->Cacher();
    }
    auto ri = Ri(); bool ouvert = ri->visible && !ri->replie; if (!PtInRect(&G.m.r, c) || !G.m.h) { G.m = MoniteurDe(c); G.bord = 0; if (ouvert) { ri->Cacher(); ouvert = false; } } auto& m = G.m; float y = (c.y - m.r.top) / m.ech; int z = -1;
    if (!ouvert && y <= 6) { ri->Aller(c.x, m, false); ouvert = true; } else if (ouvert && y > 14 && !ri->Dans(c, 46)) { ri->Cacher(); ouvert = false; }
    if (ouvert) { z = ri->Sous_(c); if (z < 0) z = y <= 14 ? PLEIN : ri->Dans(c, 0) ? G.vise : -1; ri->Viser_(z); G.bord = 0; }
    else {      // bords : tout de suite au bord du bureau, après un temps d'arrêt entre deux écrans
        bool g = c.x < m.r.left + 12 * m.ech, d = c.x > m.r.right - 12 * m.ech; if (g || d) { bool voisin = MonitorFromPoint({ g ? m.r.left - 4 : m.r.right + 4, c.y }, MONITOR_DEFAULTTONULL) != nullptr; if (!G.bord) G.bord = Maintenant(); float p = (float)(c.y - m.r.top) / (m.r.bottom - m.r.top); bool colle = g ? c.x <= m.r.left + 1 : c.x >= m.r.right - 2; if (voisin ? Maintenant() - G.bord > .32 : colle || G.vise >= 100) z = p < .2f ? (g ? HG : HD) : p > .8f ? (g ? BG : BD) : g ? GAUCHE : DROITE; } else G.bord = 0;
    }
    G.vise = z; Vitrer(z, m, G.h);
}
static void CALLBACK Evenement(HWINEVENTHOOK, DWORD e, HWND h, LONG, LONG, DWORD, DWORD) {
    if (e == EVENT_SYSTEM_MOVESIZESTART) {
        if (!R.dispo || !h || !Bouton()) return; h = GetAncestor(h, GA_ROOT); if (!FenetreValable(h)) return; if (G.h) Lacher(); G.h = h; G.bouge = false; G.vise = -1; G.bord = 0; G.m = {}; G.plein = IsZoomed(h) != 0; GetWindowRect(h, &G.dep); GetCursorPos(&G.c0); BOOL tout = TRUE; SystemParametersInfoW(SPI_GETDRAGFULLWINDOWS, 0, &tout, 0); G.contour = !tout;
        if (G.contour) { DWORD_PTR o = 0; SendMessageTimeoutW(h, WM_NCHITTEST, 0, MAKELPARAM(std::clamp(G.c0.x, G.dep.left + 12, std::max(G.dep.left + 12, G.dep.right - 12)), std::clamp(G.c0.y, G.dep.top + 14, std::max(G.dep.top + 14, G.dep.bottom - 14))), SMTO_ABORTIFHUNG, 200, &o); if (o != HTCAPTION) { G.h = nullptr; return; } }      // seul le contour suit la souris : la fenêtre ne dit pas si on la déplace
        g_la = true; G.t = SetTimer(nullptr, 0, 15, [](HWND, UINT, UINT_PTR, DWORD) { Suivre(); }); return;
    }
    if (!G.h || GetAncestor(h, GA_ROOT) != G.h) return; if (G.bouge) Suivre(); if (!G.h) return; HWND f = G.h; int z = G.vise; bool bouge = G.bouge; Moniteur m = G.m; RECT av = G.dep, fin; bool taille = G.contour && GetWindowRect(f, &fin) && (fin.right - fin.left != av.right - av.left || fin.bottom - fin.top != av.bottom - av.top) && !G.plein; Lacher(); if (!bouge) return; if (taille) { Vitrer(-1, m, nullptr); return; }
    if (Bouton()) { Vitrer(-1, m, nullptr); return; }      // Échap : la fenêtre est revenue à sa place
    if (z >= 0) Finir(f, z, m, av); else { Vitrer(-1, m, nullptr); RendreTaille(f); }
}
void DispositionsArrimage(bool nacre) {
    if (g_essai) return; BOOL v = !nacre && RegLire(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"DockMoving") != L"0", la = TRUE; if (SystemParametersInfoW(SPI_GETDOCKMOVING, 0, &la, 0) && la != v) SystemParametersInfoW(SPI_SETDOCKMOVING, 0, (PVOID)(INT_PTR)v, 0);      // pour cette session seulement
}
void DispositionsDebut() { DispositionsArrimage(R.dispo); if (!g_essai) SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND, nullptr, Evenement, 0, 0, WINEVENT_OUTOFCONTEXT); }
void DispositionsOuvrir() {
    HWND h = GetForegroundWindow(); if (h) h = GetAncestor(h, GA_ROOT); auto r = Ri(); if (r->visible) { Vitrer(-1, r->m, nullptr); r->Cacher(); return; } if (!h || !FenetreValable(h)) return; RECT w; GetWindowRect(h, &w); FermerPanneaux(); for (auto& f : g_fen) if (f.h == h) g_icone = f.cle;
    Moniteur m = MoniteurDe({ (w.left + w.right) / 2, (w.top + w.bottom) / 2 }); r->cible = h; r->avant = w; r->Aller((m.r.left + m.r.right) / 2, m, true);
}
void PhotosDispositions(const wstring& d) {
    auto m = Moniteurs()[0]; if (!g_fen.empty()) g_icone = g_fen[0].cle; auto r = Ri(); r->Preparer((m.r.left + m.r.right) / 2, m, false); r->Photo(d + L"\\plans.png"); int n = 0; for (int z : { 0, 5 * 8 + 1, 8 * 8 + 1, 9 * 8 }) { r->vise = z; r->Photo(d + Format(L"\\plans-%d.png", ++n)); }
    for (float t : { .1f, .25f, .5f }) { r->anims[-10] = t; r->dernier = Maintenant(); r->Rendre(); r->PhotoTelle(d + Format(L"\\plans-anime-%d.png", (int)(t * 100))); }
    auto v = new Vitre; v->ech = m.ech; RECT z = ZoneDe(1, m.travail); v->Placer(z.left, z.top, z.right - z.left, z.bottom - z.top); v->Photo(d + L"\\vitre.png");
    auto s = Su(); s->m = m; s->ech = m.ech; s->f = g_fen; if (s->f.size() > 5) s->f.resize(5); s->col = 2; s->cw = 236; float w = (z.right - z.left) / m.ech, k = (z.bottom - z.top) / m.ech; s->x0 = (w - 2 * 236) / 2; s->y0 = (k - 3 * 176) / 2; s->Placer(z.left, z.top, z.right - z.left, z.bottom - z.top); s->Photo(d + L"\\suite.png");
}
