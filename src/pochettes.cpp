// Dossiers d'icônes : modèle, tuile, panneau qui se déplie depuis la tuile.
#include "panneau.h"
#include "pochettes.h"

vector<Pochette> g_poch;
static bool Pareil(const wstring& a, const wstring& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
static void Oter(vector<wstring>& v, const wstring& c) { v.erase(std::remove_if(v.begin(), v.end(), [&](auto& x) { return Pareil(x, c); }), v.end()); }
static bool Dans(const vector<wstring>& v, const wstring& c) { for (auto& x : v) if (Pareil(x, c)) return true; return false; }
static wstring NouvelId() { static int n = 0; return Format(L"%llx%d", GetTickCount64() ^ (ULONGLONG)GetCurrentProcessId() << 24, n++); }

// ── Fichier ──
// Les dossiers faits dans Parure sont repris tels quels au premier lancement ; son fichier n'est que lu.
static void ReprendreParure() {
    wstring j = Utf16(LireFichier(Env(L"LOCALAPPDATA") + L"\\Barre\\groupes.json")), cle; Pochette p; size_t i = 0;
    while (i < j.size()) {
        wchar_t c = j[i++]; if (c == L'{') { p = {}; cle.clear(); } else if (c == L'}') { if (p.cles.size() > 1 && !p.nom.empty()) { p.id = NouvelId(); g_poch.push_back(p); } }
        if (c != L'"') continue; wstring s;
        while (i < j.size() && j[i] != L'"') { if (j[i] != L'\\' || i + 1 >= j.size()) { s += j[i++]; continue; } wchar_t e = j[i + 1]; i += 2; if (e == L'u' && i + 4 <= j.size()) { s += (wchar_t)wcstoul(j.substr(i, 4).c_str(), nullptr, 16); i += 4; } else s += e == L'n' || e == L't' ? L' ' : e; }
        i++; size_t k = i; while (k < j.size() && iswspace(j[k])) k++;
        if (k < j.size() && j[k] == L':') cle = s; else if (cle == L"Nom") p.nom = s; else if (cle == L"Cles" && s.find(L'\\') != wstring::npos && !Dans(p.cles, s)) p.cles.push_back(s);
    }
    if (!g_poch.empty()) Journal(L"dossiers : %d repris de Parure", (int)g_poch.size());
}
static bool Contient(const wstring& k, wstring c) { for (size_t n = 0; n <= g_poch.size(); n++) { if (c == k) return true; auto p = PochetteParent(c); if (!p) return false; c = p->Cle(); } return true; }
// un dossier n'a qu'un parent, et jamais lui-même au-dessus de lui
static void Demeler() {
    vector<wstring> vus; for (auto& p : g_poch) { vector<wstring> n; for (auto& c : p.cles) { if (EstPochette(c)) { auto f = PochetteDe(c); if (!f || p.lieu != L'b' || f->lieu != L'b' || Dans(vus, c) || Contient(c, p.Cle())) continue; vus.push_back(c); } n.push_back(c); } p.cles = n; }
}
void PochettesLire() {
    g_poch.clear(); wstring f = Donnees() + L"\\pochettes.txt"; if (!Existe(f)) { ReprendreParure(); PochettesEcrire(); return; }
    for (auto& l : Couper(Utf16(LireFichier(f)), L'\n')) {
        auto c = Couper(l, L'\t'); if (c.size() >= 6 && c[0] == L"P") { Pochette p; p.id = c[1]; p.lieu = c[2] == L"m" ? L'm' : L'b'; p.teinte = std::clamp(_wtoi(c[3].c_str()), 0, NB_TEINTES - 1); p.grande = c[4] == L"1"; p.nom = c[5]; g_poch.push_back(p); }
        else if (c.size() == 2 && c[0].empty() && !c[1].empty() && !g_poch.empty()) g_poch.back().cles.push_back(c[1]);
    }
    Demeler();
}
void PochettesEcrire() {
    wstring s; for (auto& p : g_poch) { s += L"P\t" + p.id + L"\t" + wstring(1, p.lieu) + Format(L"\t%d\t%d\t", p.teinte, p.grande ? 1 : 0) + p.nom + L"\n"; for (auto& c : p.cles) s += L"\t" + c + L"\n"; }
    EcrireFichier(Donnees() + L"\\pochettes.txt", Utf8(s));
}

// ── Modèle ──
Pochette* PochetteDe(const wstring& c) { if (EstPochette(c)) for (auto& p : g_poch) if (p.id == c.c_str() + 9) return &p; return nullptr; }
static bool Plein_(const wstring& c) { auto p = PochetteDe(c); return p && !PochetteMembres(*p).empty(); }
vector<wstring> PochetteMembres(const Pochette& p) { vector<wstring> v; for (auto& c : p.cles) if (p.lieu != L'b' ? AppParId(c) != nullptr : EstPochette(c) ? Plein_(c) : Existe(c)) v.push_back(c); return v; }
vector<wstring> PochetteFichiers(const Pochette& p) { vector<wstring> v; for (auto& c : PochetteMembres(p)) if (auto q = PochetteDe(c)) { auto w = PochetteFichiers(*q); v.insert(v.end(), w.begin(), w.end()); } else v.push_back(c); return v; }
Pochette* PochetteParent(const wstring& c) { for (auto& p : g_poch) if (p.lieu == L'b' && Dans(p.cles, c)) return &p; return nullptr; }
wstring PochetteRacine(const wstring& k) { wstring r = k; for (size_t n = 0; n <= g_poch.size(); n++) { auto p = PochetteParent(r); if (!p) break; r = p->Cle(); } return r; }
wstring PochetteSource(const Pochette& p, const wstring& m) { return p.lieu == L'b' ? m : L"app:" + m; }
vector<wstring> PochetteSources(const Pochette& p) { auto v = PochetteMembres(p); for (auto& m : v) m = PochetteSource(p, m); return v; }
static wstring NomMembre(wchar_t lieu, const wstring& c) {
    if (lieu == L'm') { auto a = AppParId(c); return a ? a->nom : NomDe(c); } if (auto p = PochetteDe(c)) return p->nom;
    wstring n = NomDe(c), b = Bas(n); for (auto x : { L".lnk", L".url" }) if (b.size() > 4 && b.substr(b.size() - 4) == x) n.resize(n.size() - 4); return n;
}
static wstring NomPropre(wchar_t lieu, const wstring& c) { wstring n = NomMembre(lieu, c), b = Bas(n); if (b.size() > 4 && b.substr(b.size() - 4) == L".exe") n.resize(n.size() - 4); return n; }
// Retirer des icônes peut vider un dossier : à moins de deux, il disparaît et laisse sa place à la dernière. S'il ne garde qu'un dossier, il reste.
static void Nettoyer(vector<wstring> t) {
    for (size_t n = 0; n < t.size(); n++) {
        wstring k = t[n]; auto p = PochetteDe(k); if (!p) continue; auto v = PochetteMembres(*p); if (v.size() > 1 || (v.size() == 1 && EstPochette(v[0]))) continue;
        if (auto q = PochetteParent(k)) { auto i = std::find(q->cles.begin(), q->cles.end(), k); if (v.empty()) q->cles.erase(i); else *i = v[0]; t.push_back(q->Cle()); }
        else if (p->lieu == L'b') { if (!v.empty()) BureauVers(v[0], k); }
        else { auto i = std::find(R.epingles.begin(), R.epingles.end(), k); if (i != R.epingles.end()) { if (v.empty()) R.epingles.erase(i); else *i = v[0]; } }
        g_poch.erase(g_poch.begin() + (p - g_poch.data()));
    }
}
wstring PochetteReunir(wchar_t lieu, const wstring& cible, const vector<wstring>& quoi, bool fondre) {
    bool range = lieu == L'b' && !fondre && EstPochette(cible);      // un dossier lâché sur un autre entre dedans, entier
    vector<wstring> l, vides, touchees; for (auto& q : quoi) if (range && EstPochette(q)) { if (PochetteDe(q) && !Contient(q, cible)) l.push_back(q); } else if (EstPochette(q)) { if (q != cible) if (auto p = PochetteDe(q)) { for (auto& c : p->cles) if (!Dans(l, c)) l.push_back(c); vides.push_back(q); } } else if (!Pareil(q, cible) && !Dans(l, q)) l.push_back(q);
    if (l.empty() || (EstPochette(cible) && !PochetteDe(cible))) return L"";
    for (auto& p : g_poch) if (p.lieu == lieu && p.Cle() != cible) { size_t n = p.cles.size(); for (auto& c : l) Oter(p.cles, c); if (!EstPochette(cible)) Oter(p.cles, cible); if (p.cles.size() != n && std::find(vides.begin(), vides.end(), p.Cle()) == vides.end()) touchees.push_back(p.Cle()); }
    for (auto& v : vides) if (auto p = PochetteDe(v)) g_poch.erase(g_poch.begin() + (p - g_poch.data()));
    wstring k = cible;
    if (EstPochette(cible)) { auto p = PochetteDe(cible); for (auto& c : l) if (!Dans(p->cles, c)) p->cles.push_back(c); }
    else {
        Pochette p; p.id = NouvelId(); p.lieu = lieu; p.cles = { cible }; p.cles.insert(p.cles.end(), l.begin(), l.end()); wstring ge; bool un = true;
        for (auto& c : p.cles) { auto a = lieu == L'm' ? AppParId(c) : nullptr; wstring x = GenreDe(NomMembre(lieu, c), a ? a->exe : c); if (ge.empty()) ge = x; else if (ge != x) un = false; }
        p.nom = un && ge != L"Applications" ? ge : L"Dossier"; k = p.Cle(); if (lieu == L'b') BureauVers(k, cible); g_poch.push_back(p);
    }
    if (lieu == L'm') {
        auto i = std::find_if(R.epingles.begin(), R.epingles.end(), [&](auto& e) { return Pareil(e, cible); }); if (i == R.epingles.end()) R.epingles.push_back(k); else *i = k;
        for (auto& c : l) Oter(R.epingles, c); for (auto& v : vides) Oter(R.epingles, v); Nettoyer(touchees); R.Ecrire();
    } else Nettoyer(touchees);
    PochettesEcrire(); return k;
}
void PochetteSortir(const wstring& k, const wstring& m, int place) {
    auto p = PochetteDe(k); if (!p) return; Oter(p->cles, m);
    if (p->lieu == L'm') { auto i = std::find(R.epingles.begin(), R.epingles.end(), k); int o = place >= 0 ? std::min(place, (int)R.epingles.size()) : i == R.epingles.end() ? (int)R.epingles.size() : (int)(i - R.epingles.begin()) + 1; if (!Dans(R.epingles, m)) R.epingles.insert(R.epingles.begin() + o, m); }
    bool mm = p->lieu == L'm'; Nettoyer({ k }); if (mm) R.Ecrire(); PochettesEcrire();
}
void PochetteRemonter(const wstring& k, const wstring& m) {
    auto p = PochetteDe(k), q = PochetteParent(k); if (!p) return; if (!q) { if (p->lieu == L'b') BureauVers(m, k); PochetteSortir(k, m); return; }
    q->cles.insert(std::find(q->cles.begin(), q->cles.end(), k) + 1, m); Oter(p->cles, m); Nettoyer({ k }); PochettesEcrire();
}
void PochetteSeparer(const wstring& k) {
    auto p = PochetteDe(k); if (!p) return; auto v = PochetteMembres(*p);
    if (auto q = PochetteParent(k)) { auto i = q->cles.erase(std::find(q->cles.begin(), q->cles.end(), k)); q->cles.insert(i, v.begin(), v.end()); }
    else if (p->lieu == L'b') for (auto& m : v) BureauVers(m, k);
    else { auto i = std::find(R.epingles.begin(), R.epingles.end(), k); if (i != R.epingles.end()) { i = R.epingles.erase(i); R.epingles.insert(i, v.begin(), v.end()); } R.Ecrire(); }
    g_poch.erase(g_poch.begin() + (p - g_poch.data())); PochettesEcrire();
}
void PochetteRenommerCle(const wstring& a, const wstring& b) { bool v = false; for (auto& p : g_poch) if (p.lieu == L'b') for (auto& c : p.cles) if (Pareil(c, a)) { c = b; v = true; } if (v) PochettesEcrire(); }
bool Epinglee(const wstring& id) { if (Dans(R.epingles, id)) return true; for (auto& p : g_poch) if (p.lieu == L'm' && Dans(p.cles, id)) return true; return false; }
void Desepingler(const wstring& id) { Oter(R.epingles, id); vector<wstring> t; for (auto& p : g_poch) if (p.lieu == L'm' && Dans(p.cles, id)) { Oter(p.cles, id); t.push_back(p.Cle()); } Nettoyer(t); R.Ecrire(); PochettesEcrire(); }
void EpinglerA(const wstring& id, const wstring& de, int place) {
    if (!de.empty()) { PochetteSortir(de, id, place); return; }
    auto i = std::find_if(R.epingles.begin(), R.epingles.end(), [&](auto& e) { return Pareil(e, id); }); if (i != R.epingles.end()) { if (i - R.epingles.begin() < place) place--; R.epingles.erase(i); } else if (Epinglee(id)) Desepingler(id);
    R.epingles.insert(R.epingles.begin() + std::clamp(place, 0, (int)R.epingles.size()), id); R.Ecrire();
}

// ── Genres : nom proposé à la création, et rangement automatique du bureau ──
wstring GenreDe(const wstring& nom, const wstring& chemin) {
    wstring c = Bas(chemin), n = L" " + SansAccent(nom) + L" ", e; size_t p = c.rfind(L'.'); if (p != wstring::npos && c.find(L'\\', p) == wstring::npos) e = c.substr(p + 1);
    static const struct { const wchar_t *g, *x; } ext[] = {
        { L"Images", L"png jpg jpeg gif webp bmp svg heic tif tiff psd ai ico avif" }, { L"Vidéos", L"mp4 mkv avi mov webm wmv m4v" }, { L"Musique", L"mp3 wav flac ogg m4a aac opus" }, { L"Archives", L"zip rar 7z tar gz iso" },
        { L"Documents", L"pdf doc docx odt txt md rtf xls xlsx csv ods ppt pptx odp" }, { L"Code", L"py js ts cpp h cs lua html css json xml yml java sh bat ps1 cmd" } };
    if (!e.empty() && e != L"exe" && e != L"lnk" && e != L"url") for (auto& x : ext) for (auto& w : Couper(x.x, L' ')) if (w == e) return x.g;
    if (e == L"url") { std::string t = LireFichier(chemin); if (t.find("steam://") != std::string::npos || t.find("com.epicgames") != std::string::npos) return L"Jeux"; }
    if (CheminDeJeu(c)) return L"Jeux";
    static const struct { const wchar_t *g, *m; } mots[] = {
        { L"Jeux", L"steam,epic games,rockstar,fivem,roblox,minecraft,fortnite,valorant,riot,ubisoft,ea app,battle.net,gog galaxy,euro truck,rocket league,grand theft,call of duty,xbox,truckersmp" },
        { L"Internet", L"chrome,firefox,microsoft edge,opera,brave,vivaldi,tor browser" }, { L"Discussion", L"discord,whatsapp,telegram,teams,skype,zoom,messenger,signal,slack,teamspeak" },
        { L"Direct et montage", L"obs studio,tiktok live,streamlabs,tikfinity,premiere,davinci,capcut,medal,vegas,after effects,handbrake" },
        { L"Création", L"photoshop,illustrator,blender,gimp,figma,canva,paint,lightroom,inkscape,krita,affinity" }, { L"Musique", L"spotify,deezer,itunes,apple music,vlc,audacity,fl studio" },
        { L"Bureautique", L" word , excel ,powerpoint,outlook,onenote,libreoffice,notion,acrobat" }, { L"Développement", L"visual studio,vs code,github,git bash,git gui,android studio,unity,unreal,python,node.js,docker,cursor,codex,claude,filezilla,postman,heidisql" },
        { L"Outils", L"7-zip,winrar,cpu-z,gpu-z,hwinfo,hwmonitor,afterburner,crystaldisk,ryzen master,aida64,ccleaner,revo,geforce,nvidia,logitech,g hub,corsair,msi center,razer" } };
    for (auto& g : mots) for (auto& w : Couper(g.m, L',')) if (n.find(w) != wstring::npos) return g.g; return L"Applications";
}

// ── Tuile ──
void TeinteDe(int t, Coul& a, Coul& b) {
    static const unsigned c[][2] = { { 0, 0 }, { 0, 0 }, { 0xFF7365, 0xFFB08A }, { 0xFFAE42, 0xFFE08A }, { 0x3FCB9C, 0xA0EFCB }, { 0x4C9DFF, 0x9BD6FF }, { 0x9080FF, 0xD0C2FF }, { 0xFF72AE, 0xFFBEDB } };
    if (t < 2) { a = T.acc[0]; b = T.acc[2]; if (!t) a.a = b.a = 0; } else { a = C(c[t][0]); b = C(c[t][1]); }
}
Rf MiniDe(Rf r, int i, int k, int n) {
    float w = r.right - r.left, m = w * .14f, e = w * (k == 2 ? .075f : .055f), s = (w - 2 * m - (k - 1) * e) / k; int rangs = std::clamp((n + k - 1) / k, 1, k); float y = r.top + m + (k - rangs) * (s + e) / 2 + (i / k) * (s + e);
    return Boite(r.left + m + (i % k) * (s + e), y, s, s);
}
static int Cote(float w, size_t n) { return n > 4 && w >= 40 ? 3 : 2; }
void PeindrePochette(Toile& g, Rf r, const vector<wstring>& src, int te, bool surFond, float a, float ouv) {
    float w = r.right - r.left, ray = w * .29f; Coul x, y; TeinteDe(te, x, y); bool cl = T.clair && !surFond;
    g.Plein(r, ray, surFond ? C(0xFFFFFF, .15f * a) : cl ? C(0x20242E, .07f * a) : C(0xFFFFFF, .10f * a)); if (te) g.Degrade2(r, ray, Fondu(x, .55f * a), Fondu(y, .34f * a));
    g.Contour(r, ray, surFond ? C(0xFFFFFF, .30f * a) : cl ? C(0x20242E, .09f * a) : C(0xFFFFFF, .12f * a));
    int k = Cote(w, src.size()); for (int i = 0; i < std::min((int)src.size(), k * k); i++) { Rf m = MiniDe(r, i, k, (int)src.size()); if (ouv > .01f) { float cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, z = 1 + .07f * ouv; m = { cx + (m.left - cx) * z, cy + (m.top - cy) * z, cx + (m.right - cx) * z, cy + (m.bottom - cy) * z }; } if (!PeindreMembre(g, src[i], m, surFond, a)) g.Plein(m, (m.right - m.left) * .28f, C(surFond || !T.clair ? 0xFFFFFF : 0, .14f * a)); }
}
bool PeindreMembre(Toile& g, const wstring& s, Rf r, bool surFond, float a) { if (!EstPochette(s)) return g.App(s, r, a); auto p = PochetteDe(s); if (!p) return false; PeindrePochette(g, r, r.right - r.left < 10 ? vector<wstring>{} : PochetteSources(*p), p->teinte, surFond, a); return true; }

// ── Ce qu'on tient sous la souris ──
struct Fantome : Surface {
    vector<wstring> src; vector<POINT> pl; int n = 1, ox = 0, oy = 0; bool serre = false; const wchar_t* Nom() override { return L"Fantôme Nacre"; }
    void Une(Toile& g, int i, Rf r, float a) { float w = r.right - r.left; if (auto p = PochetteDe(src[i])) { g.Plein(r, w * .29f, Fondu(T.fond, .8f * a)); PeindrePochette(g, r, PochetteSources(*p), p->teinte, false, a); } else if (!g.App(src[i], r, a)) g.Icone("appli", (r.left + r.right) / 2, (r.top + r.bottom) / 2, w * .7f, C(0xFFFFFF, a)); }
    void Peindre(Toile& g) override {      // serrées en pile sous la souris, ou étalées comme sur le bureau
        float t = pl.empty() ? 1.f : Anim(-1, serre || pl.size() < 2 ? 1.f : 0.f, 20), cx = ox / ech, cy = oy / ech;
        for (int i = (int)src.size() - 1; i >= 0; i--) {
            int k = std::min(i, 2); float px = cx + 4 + k * 6, py = cy + 4 - k * 6, pa = i > 2 ? 0 : i ? .55f - i * .12f : .95f, d = 24, x = px, y = py, a = pa;
            if (!pl.empty()) { bool gr = false; if (auto p = PochetteDe(src[i])) gr = p->grande; float ex = cx + pl[i].x / ech, ey = cy + pl[i].y / ech, ed = gr ? 79.f : EstPochette(src[i]) ? 28.f : 23.f; x = ex + (px - ex) * t; y = ey + (py - ey) * t; d = ed + (24 - ed) * t; a = .9f + (pa - .9f) * t; } if (a < .02f) continue;
            Rf r{ x - d, y - d, x + d, y + d }; if (!i) g.Ombre({ r.left + 4, r.top + 6, r.right - 4, r.bottom - 2 }, 14, 9, .28f); Une(g, i, r, a);
        }
        if (n > 1) { wstring s = Format(L"%d", n); float w = std::max(22.f, g.Largeur(s, 12, 700) + 14); Rf b = Boite(cx + 32 - w / 2, cy + 16, w, 22); g.Nacre(b, 11); g.Texte(s, b, 12, 700, T.surAccent, Centre); }
    }
};
static Fantome* g_fantome = nullptr;
void FantomeMontrer(const vector<wstring>& s, int n, const vector<POINT>& pl) {
    if (!g_fantome) { g_fantome = new Fantome; g_fantome->Creer(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT); }
    auto f = g_fantome; POINT p; GetCursorPos(&p); f->src = s; f->n = n; f->pl = pl.size() == s.size() ? pl : vector<POINT>{}; f->serre = false; f->ech = MoniteurDe(p).ech; int b = (int)(56 * f->ech), g = (int)(90 * f->ech); RECT z{ -b, -b, b, b };
    if (f->pl.size() > 1) for (auto& q : f->pl) { z.left = std::min(z.left, q.x - g); z.top = std::min(z.top, q.y - g); z.right = std::max(z.right, q.x + g); z.bottom = std::max(z.bottom, q.y + g); } if (z.right - z.left > 4000 || z.bottom - z.top > 2400) { f->pl.clear(); z = { -b, -b, b, b }; }
    f->ox = -z.left; f->oy = -z.top; f->anims.clear(); f->Placer(p.x - f->ox, p.y - f->oy, z.right - z.left, z.bottom - z.top); f->Montrer(false); f->phase = 0; f->alpha = 1; f->decal = 0; f->Rendre();
}
void FantomeSerrer(bool o) { if (g_fantome && g_fantome->visible && g_fantome->serre != o && g_fantome->pl.size() > 1) { g_fantome->serre = o; g_fantome->Redessiner(); } }
void FantomeSuivre() { if (!g_fantome || !g_fantome->visible) return; POINT p; GetCursorPos(&p); if (p.x - g_fantome->ox != g_fantome->X || p.y - g_fantome->oy != g_fantome->Y) g_fantome->Bouger(p.x - g_fantome->ox, p.y - g_fantome->oy); }
bool FantomeLa() { return g_fantome && g_fantome->visible; }
void FantomeCacher() { if (g_fantome) g_fantome->Cacher(false); }

// ── Panneau ──
struct PochetteV : Volet {
    static constexpr float CW = 100, CH = 104, TETE = 58;
    wstring cle, racine, mere, fus, pres; double presDep = 0; bool nav = false, retour = false; RECT dep{}, nid{}; Rf D{}, N{};      // mere : le dossier au-dessus ; nav : on passe d'un dossier à l'autre sans refermer
    wchar_t lieu = L'b'; RECT org{}; bool dessus = false; vector<wstring> items; int teinte = 0, cols = 3, cur = -1, jeton = 0; Rf P{}, O{};
    Champ ti; bool edite = false, palette = false, replie = false; double ne = 0; float defile = 0, tout = 0; wstring pris; float px = 0, py = 0, sx = 0, sy = 0; bool tire = false, dehors = false;
    const wchar_t* Nom() override { return L"Dossier Nacre"; }

    void Go(const wstring& c, RECT o, bool au, bool ren) {
        if (!PochetteDe(c)) return; racine = c; org = dep = nid = o; dessus = au; nav = false; Prendre(c, ren); Montrer(!g_essai); phase = 0; decal = 0;
    }
    void Prendre(const wstring& c, bool ren) {
        auto p = PochetteDe(c); jeton++; cle = c; lieu = p->lieu; teinte = p->teinte; items = PochetteMembres(*p); auto q = PochetteParent(c); mere = q ? q->Cle() : L""; replie = tire = dehors = palette = false; pris.clear(); fus.clear(); pres.clear(); edite = ren; ti.Mettre(p->nom); defile = 0; cur = -1; ne = Maintenant();
        Mesurer(); anims.clear(); anims[-10] = 0;
    }
    RECT AEcran(Rf r) const { POINT a = Ecran(r.left, r.top), b = Ecran(r.right, r.bottom); return { a.x, a.y, b.x, b.y }; }
    Rf TuileDe(int i) const { float gx = P.left + (P.right - P.left - cols * CW) / 2, gy = P.top + TETE - defile; return Boite(gx + (i % cols) * CW + CW / 2 - 23, gy + (i / cols) * CH + 11, 46, 46); }
    RECT TuileEcran_(const wstring& c) const { auto i = std::find(items.begin(), items.end(), c); return i == items.end() ? org : AEcran(TuileDe((int)(i - items.begin()))); }
    // le panneau prend la forme de l'autre dossier ; ses icônes sortent de la tuile n, ou reviennent sur place
    void Naviguer(const wstring& c, const RECT* n, bool ren = false) {
        RECT z = n ? *n : RECT{}; wstring k = c; Valider(); if (!PochetteDe(k)) return; dep = AEcran(P); nid = z; nav = true; retour = !n; Prendre(k, ren); survol = 0; if (ren && !g_essai) SetForegroundWindow(h); propre = true; Redessiner();
    }
    void Remonter() { if (!mere.empty()) Naviguer(mere, nullptr); }
    void Mesurer() {
        POINT c{ (org.left + org.right) / 2, (org.top + org.bottom) / 2 }; m = MoniteurDe(c); ech = m.ech; int n = (int)items.size(); cols = n <= 4 ? 2 : n <= 9 ? 3 : n <= 16 ? 4 : 5; int rangs = (n + cols - 1) / cols, vus = std::min(rangs, 4);
        float w = std::max(cols * CW + 36, 276.f), ht = TETE + vus * CH + 16; tout = rangs * CH; int pw = (int)(w * ech), ph = (int)(ht * ech), g = (int)(10 * ech), b = (int)(MG * ech), q = (int)(8 * ech); RECT z = m.r; z.bottom = AncreMenu(m).bottom;
        int x = std::clamp((int)c.x - pw / 2, (int)z.left + g, std::max((int)z.left + g, (int)z.right - pw - g)), y = dessus ? (int)z.bottom - ph - q / 2 : std::clamp((int)c.y - ph / 2, (int)z.top + g, std::max((int)z.top + g, (int)z.bottom - ph - g));
        int l = std::min(x - b, (int)org.left - q), t = std::min(y - b, (int)org.top - q), r = std::max(x + pw + b, (int)org.right + q), d = std::max(y + ph + b, (int)org.bottom + q); if (nav) { l = std::min(l, (int)dep.left - b); t = std::min(t, (int)dep.top - b); r = std::max(r, (int)dep.right + b); d = std::max(d, (int)dep.bottom + b); } Placer(l, t, r - l, d - t);
        P = Boite((x - l) / ech, (y - t) / ech, w, ht); auto ici = [&](RECT z) { return Rf{ (z.left - l) / ech, (z.top - t) / ech, (z.right - l) / ech, (z.bottom - t) / ech }; }; O = ici(org); D = ici(dep); N = ici(nid);
    }
    void Relire() {
        auto p = PochetteDe(cle); auto n = p ? PochetteMembres(*p) : vector<wstring>{}; if (n.empty()) { if (PochetteDe(mere)) Naviguer(mere, nullptr); else Cacher(); return; } auto q = PochetteParent(cle); mere = q ? q->Cle() : L""; teinte = p->teinte; if (nav && anims[-10] > .97f) nav = false; if (n.size() != items.size()) { items = n; Mesurer(); propre = true; } else items = n; Redessiner(); }
    // se replie dans sa tuile au lieu de s'effacer
    bool Partir() override { Valider(); if (replie) return false; replie = true; nav = false; ferme = Maintenant(); int j = ++jeton; Redessiner(); Plus_tard(170, [this, j] { if (jeton == j && replie) Cacher(false); }); return true; }
    void Perdu() override { Plus_tard(50, [this] { Verifier(); }); }
    void Verifier() {
        if (!visible || replie || active) return; if (MenuPetitSurface()->visible || MenuDehors()) { Plus_tard(150, [this] { Verifier(); }); return; } Cacher();
        DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); if (MenuSurface() && MenuSurface()->visible && !MenuSurface()->active && p != GetCurrentProcessId()) MenuSurface()->Cacher();
    }
    void Valider() { if (!edite) return; edite = false; auto p = PochetteDe(cle); wstring n = ti.t; for (auto& c : n) if (c < 32) c = L' '; while (!n.empty() && n.back() == L' ') n.pop_back(); while (!n.empty() && n[0] == L' ') n.erase(0, 1); if (n.size() > 60) n.resize(60); if (p && !n.empty() && n != p->nom) { p->nom = n; PochettesEcrire(); PochettesChange(); } Redessiner(); }
    void Lancer_(const wstring& c, bool neuf = false) {
        if (EstPochette(c)) { RECT z = TuileEcran_(c); Naviguer(c, &z); return; }
        bool garde = GetKeyState(VK_CONTROL) < 0 || neuf; if (lieu == L'b') Ouvrir(c); else { HWND f = nullptr; if (!neuf) for (auto& x : g_fen) if (Pareil(x.cle, L"app:" + c)) { f = x.h; break; } if (f) Activer(f); else LancerApp(c); }
        if (!garde) FermerPanneaux();
    }
    void Couleur(int t) { palette = false; if (auto p = PochetteDe(cle)) { p->teinte = teinte = t; PochettesEcrire(); PochettesChange(); } }
    void MenuMembre(const wstring& c) {
        POINT q; GetCursorPos(&q); if (EstPochette(c)) { PochetteMenu(c, q.x, q.y, TuileEcran_(c), dessus); return; } wstring vise = lieu == L'b' ? c : CibleApp(c); if (R.options) { MenuComplet({ vise }, q, lieu == L'b' ? L"d:" + cle : wstring(L"m1")); return; }
        vector<Entree> e{ { "lecture", L"Ouvrir", [this, c] { Lancer_(c); } }, { "cadenas", L"Ouvrir en administrateur", [c, l = lieu] { FermerPanneaux(); Outil(l == L'b' ? L"--admin \"" + c + L"\"" : L"--admin \"shell:AppsFolder\\" + c + L"\""); } }, { nullptr, L"", {} } };
        e.push_back({ "dossier", L"Emplacement du fichier", [vise] { FermerPanneaux(); Outil(L"--emplacement \"" + vise + L"\""); } }); if (lieu == L'm') e.push_back({ "lien", L"Créer un raccourci sur le bureau", [vise] { Outil(L"--raccourci \"" + vise + L"\""); } });
        e.push_back({ "sortie", L"Sortir du dossier", [this, c] { PochetteRemonter(cle, c); PochettesChange(); } });
        if (lieu == L'b') { e.push_back({ "crayon", L"Renommer", [this, c] { wstring k = cle; Cacher(); BureauRenommerMembre(k, c); } }); e.push_back({ "reglages", L"Toutes les options", [this, vise, q] { MenuComplet({ vise }, q, L"d:" + cle); } }); }
        else e.push_back({ "epingle", L"Détacher de la barre", [c] { Desepingler(c); PochettesChange(); } });
        if (lieu == L'b') { wstring b = Bas(c); b = b.size() > 4 ? b.substr(b.size() - 4) : L""; e.push_back({ nullptr, L"", {} }); e.push_back({ "corbeille", b == L".lnk" || b == L".url" ? L"Supprimer le raccourci" : L"Mettre à la corbeille", [c] { BureauJeter({ c }); }, true }); }
        MenuPetit(q.x, q.y, e);
    }

    // glisser : ranger dedans, ou sortir
    int CaseSous(float x, float y) const { float gx = P.left + (P.right - P.left - cols * CW) / 2, gy = P.top + TETE - defile; int c = (int)floorf((x - gx) / CW), l = (int)floorf((y - gy) / CH); if (c < 0 || c >= cols || l < 0) return -1; int i = l * cols + c; return std::min(i, (int)items.size() - 1); }
    void Tirer(const wstring& c, float x, float y) {
        if (pris != c) { pris = c; px = x; py = y; tire = dehors = false; return; } if (!tire && hypotf(x - px, y - py) < 7) return; tire = true; sx = x; sy = y;
        bool d = x < P.left - 12 || x > P.right + 12 || y < P.top - 12 || y > P.bottom + 12;
        if (d && lieu == L'b') { Ordre(); wstring k = cle, q = c; pris.clear(); tire = false; appui = 0; ReleaseCapture(); jeton++; Cacher(false); Plus_tard(1, [k, q] { BureauTirerMembre(k, q); }); return; }
        if (d != dehors) { dehors = d; if (d) FantomeMontrer({ L"app:" + c }, 1); else FantomeCacher(); } if (d) { FantomeSuivre(); POINT s; GetCursorPos(&s); BarreViser(s); return; }
        int i = CaseSous(x, y); auto a = std::find(items.begin(), items.end(), c); wstring f;      // sur un autre dossier : on entre dedans ; à côté, il se pousse après un instant
        if (d || i < 0 || items[i] == c || !EstPochette(items[i])) pres.clear(); else { Rf z = TuileDe(i); if (x > z.left - 4 && x < z.right + 4 && y > z.top - 4 && y < z.bottom + 4) f = items[i]; if (items[i] != pres) { pres = items[i]; presDep = Maintenant(); } if (f.empty() && Maintenant() - presDep < .35) i = -1; }
        fus = f; if (!f.empty()) return; if (i >= 0 && a != items.end() && a - items.begin() != i) { items.erase(a); items.insert(items.begin() + i, c); }
    }
    void Ordre() { if (auto p = PochetteDe(cle)) { auto v = items; for (auto& c : p->cles) if (!Dans(v, c)) v.push_back(c); if (v != p->cles) { p->cles = v; PochettesEcrire(); if (lieu == L'b') BureauRelire(); else BarresRedessiner(); } } }
    void Relache() {
        if (!tire) { pris.clear(); return; } wstring c = pris, k = cle; FantomeCacher(); if (dehors) { POINT s; GetCursorPos(&s); if (!BarreDeposer(s, c, k) && !MenuDeposer(s, c, k)) PochetteSortir(k, c); PochettesChange(); } else { wstring f = fus; Ordre(); if (!f.empty()) { PochetteReunir(L'b', f, { c }); PochettesChange(); } } fus.clear();
        dehors = false; Plus_tard(30, [this] { tire = false; pris.clear(); Redessiner(); });
    }
    LRESULT Message(UINT ms, WPARAM, LPARAM, bool&) override { if (ms == WM_LBUTTONUP) Relache(); return 0; }
    bool Raccourci(UINT k) override { if (mere.empty() || edite || (k != VK_LEFT && k != VK_UP && k != VK_BROWSER_BACK)) return false; Remonter(); return true; }
    void Molette(float d) override { defile = std::clamp(defile - d * 70, 0.f, std::max(0.f, tout - (P.bottom - P.top - TETE - 16))); Redessiner(); }
    void Touche(UINT k) override {
        if (edite) { if (k == VK_RETURN) Valider(); else if (k == VK_ESCAPE) { edite = false; Redessiner(); } else if (ti.Touche(k)) Redessiner(); return; }
        int n = (int)items.size(); if (k == VK_ESCAPE) Cacher(); else if (k == VK_BACK && !mere.empty()) { Remonter(); return; } else if (k == VK_F2) { edite = true; if (auto p = PochetteDe(cle)) ti.Mettre(p->nom); } else if (k == VK_RETURN) { if (cur >= 0 && cur < n) Lancer_(items[cur]); } else if (k == VK_DELETE) { int i = cur; for (int j = 0; j < n; j++) if (survol == 1000 + (int)(Empreinte(items[j]) % 100000000)) i = j; if (i >= 0 && i < n && EstPochette(items[i])) { RECT z = TuileEcran_(items[i]); BureauDemanderJeter(items[i], { z.right, z.bottom }); } else if (i >= 0 && i < n && lieu == L'b') BureauJeter({ items[i] }); }
        else if (n) { int d = k == VK_RIGHT ? 1 : k == VK_LEFT ? -1 : k == VK_DOWN ? cols : k == VK_UP ? -cols : 0; if (d) { cur = cur < 0 ? 0 : std::clamp(cur + d, 0, n - 1); float v = P.bottom - P.top - TETE - 16, y = (cur / cols) * CH; defile = std::clamp(defile, y + CH - v, y); defile = std::max(0.f, defile); } } Redessiner();
    }
    void Car(wchar_t c) override { if (edite) { if (ti.Car(c)) Redessiner(); return; } if (c <= 32) return; wstring q = SansAccent(wstring(1, c)); int n = (int)items.size(); for (int j = 1; j <= n; j++) { int i = (std::max(cur, -1) + j) % n; if (SansAccent(NomMembre(lieu, items[i])).rfind(q, 0) == 0) { cur = i; Redessiner(); return; } } }

    void Peindre(Toile& g) override {
        float t = Anim(-10, replie ? 0.f : 1.f, replie ? 22.f : 13.f), e = t + sinf(t * 3.1416f) * (replie ? 0.f : .045f); alpha = nav ? 1.f : std::clamp(t * 3.2f, 0.f, 1.f); decal = 0; auto mix = [](Rf a, Rf b, float k) { return Rf{ a.left + (b.left - a.left) * k, a.top + (b.top - a.top) * k, a.right + (b.right - a.right) * k, a.bottom + (b.bottom - a.bottom) * k }; };
        Rf nd = nav ? N : O, Q = mix(nav ? D : O, P, e); float ray = nav ? 28.f : (O.right - O.left) * .29f; bool place = nav && retour, fond = place || (replie && !mere.empty()); ray += (28 - ray) * std::min(e, 1.f); g.Panneau(Q, ray); Coul c1, c2; TeinteDe(teinte, c1, c2); if (teinte) g.Degrade2(Q, ray, Fondu(c1, T.clair ? .22f : .17f), Fondu(c2, .03f));
        float v = place ? std::clamp((t - .12f) / .6f, 0.f, 1.f) : std::clamp((t - .6f) / .35f, 0.f, 1.f), cx = (P.left + P.right) / 2, hy = P.top + 32; auto p = PochetteDe(cle); g.Decouper(Q);
        // en-tête : couleur, nom, options
        if (v > 0) {
            float s2 = Sur(2), s3 = Sur(3); Rf r2 = Boite(P.left + 16, hy - 17, 34, 34), r3 = Boite(P.right - 50, hy - 17, 34, 34); g.Plein(r2, 12, Fondu(T.plein, s2 * v)); g.Plein(r3, 12, Fondu(T.plein, s3 * v)); if (mere.empty()) Pastille_(g, teinte, (r2.left + r2.right) / 2, hy, 8, v); else g.Icone("gauche", (r2.left + r2.right) / 2 - 1, hy, 18, Fondu(T.texte, v), 2.f); g.Icone("points", (r3.left + r3.right) / 2, hy, 18, Fondu(T.doux, v), 2.6f);
            Ajouter(2, r2, [this] { if (!mere.empty()) { Remonter(); return; } Valider(); palette = !palette; Redessiner(); }); Ajouter(3, r3, [this] { Valider(); POINT q; GetCursorPos(&q); PochetteMenu(cle, q.x, q.y, org, dessus); });
            Rf n{ P.left + 56, hy - 17, P.right - 56, hy + 17 }; if (palette) { float d = (n.right - n.left) / NB_TEINTES; for (int i = 0; i < NB_TEINTES; i++) { float x = n.left + d * (i + .5f), s = Sur(20 + i); Pastille_(g, i, x, hy, 7 + s * 2, v); if (i == teinte) g.Plein(Boite(x - 2, hy + 12, 4, 4), 2, Fondu(T.texte, v)); Ajouter(20 + i, Boite(x - d / 2, hy - 17, d, 34), [this, i] { Couleur(i); }); } }
            else if (edite) { g.Plein(n, 12, T.carte); g.NacreContour(n, 12, .9f); ti.Peindre(g, { n.left + 12, n.top, n.right - 12, n.bottom }, 15.5f, 650, true); Ajouter(1, n, {}); zones.back().glisse = [this](float x, float) { ti.Souris(x, appui == 1 && pris == L"|"); pris = L"|"; }; }
            else { g.Plein(n, 12, Fondu(T.plein, Sur(1) * .7f * v)); g.Texte(p ? p->nom : L"", n, 15.5f, 650, Fondu(T.texte, v), Centre); Ajouter(1, n, [this] { edite = true; if (auto p = PochetteDe(cle)) ti.Mettre(p->nom); Redessiner(); }); }
        }
        g.FinDecouper(); float bas = P.bottom - 12, gx = P.left + (P.right - P.left - cols * CW) / 2, gy = P.top + TETE; bool fini = t > .97f; g.Decouper(fini ? Rf{ P.left, gy, P.right, bas } : Q); int k = Cote(nd.right - nd.left, items.size());
        auto une = [&](int i, bool prise) {
            const wstring& c = items[i]; int id = 1000 + (int)(Empreinte(c) % 100000000); float tx = gx + (i % cols) * CW, ty = gy + (i / cols) * CH, x = Anim(-id, tx, 17), y = Anim(-id - 200000000, ty, 17) - defile; if (!prise && fini && (y > bas || y + CH < gy)) return;
            Rf z = Boite(x, y, CW, CH); float s = std::max(Sur(id), cur == i ? 1.f : 0.f), ap = Anim(id + 400000000, appui == id ? 1.f : 0.f, 30); if (!prise) g.Plein({ z.left + 3, z.top + 2, z.right - 3, z.bottom - 2 }, 18, Fondu(T.plein, s * v));
            bool vise = !fus.empty() && fus == c; float vi = Anim(id + 500000000, vise ? 1.f : 0.f, 18), ai = i < k * k && !fond ? 1.f : v; if (place) s *= v; float ts = std::clamp(t + (t - 1) * std::min(i, 12) * .022f, 0.f, 1.f), d = 23 * (1 + .06f * s - .08f * ap + .12f * vi); Rf fin{ x + CW / 2 - d, y + 34 - d, x + CW / 2 + d, y + 34 + d }, deb = place ? fin : i < k * k ? MiniDe(nd, i, k, (int)items.size()) : Boite((nd.left + nd.right) / 2, (nd.top + nd.bottom) / 2, 0, 0); if (prise) { float z = Anim(-11, fus.empty() ? 26.f : 18.f, 18); fin = { sx - z, sy - z, sx + z, sy + z }; }
            Rf r = mix(deb, fin, ts); if (prise) g.Ombre({ r.left + 5, r.top + 6, r.right - 5, r.bottom - 2 }, 14, 10, .3f); if (r.right - r.left > 1 && !PeindreMembre(g, lieu == L'b' ? c : L"app:" + c, r, false, ai)) g.Icone("appli", (r.left + r.right) / 2, (r.top + r.bottom) / 2, 30 * ts, Fondu(T.doux, ai)); if (vi > .01f) g.NacreContour(r, (r.right - r.left) * .29f, vi, 1.8f); if (prise) return;
            float nx = (r.left + r.right) / 2 - (CW / 2 - 7), ny = r.bottom + 6; if (v > .02f) g.Texte(NomPropre(lieu, c), { nx, ny, nx + CW - 14, ny + 36 }, 12, 500, Fondu(T.texte, v), Centre, true);
            if (lieu == L'm') for (auto& f : g_fen) if (Pareil(f.cle, L"app:" + c)) { g.Nacre(Boite(x + CW / 2 - 6, y + 59.5f, 12, 2.6f), 1.3f, v); break; }
            if (v > .5f) { Ajouter(id, { z.left, std::max(z.top, gy), z.right, std::min(z.bottom, bas) }, [this, c] { if (tire || (lieu == L'b' && Maintenant() - ne < .35)) return; Valider(); Lancer_(c); }, [this, c] { Valider(); MenuMembre(c); }, [this, c] { Lancer_(c, true); }); zones.back().glisse = [this, c](float x, float y) { Tirer(c, x, y); }; }
        };
        int pr = -1; for (int i = 0; i < (int)items.size(); i++) if (tire && items[i] == pris) pr = i; else une(i, false); g.FinDecouper(); if (pr >= 0 && !dehors) { une(pr, true); int id = 1000 + (int)(Empreinte(items[pr]) % 100000000); wstring c = items[pr]; anims[-id] = sx - CW / 2; anims[-id - 200000000] = sy - 34 + defile; Ajouter(id, Boite(sx - 26, sy - 26, 52, 52), {}); zones.back().glisse = [this, c](float x, float y) { Tirer(c, x, y); }; }
        else if (pr >= 0) { int id = 1000 + (int)(Empreinte(items[pr]) % 100000000); wstring c = items[pr]; Ajouter(id, Boite(0, 0, 0, 0), {}); zones.back().glisse = [this, c](float x, float y) { Tirer(c, x, y); }; }
        float vh = P.bottom - P.top - TETE - 16; if (fini && tout > vh + 1) { float h = vh * vh / tout, y = gy + (vh - h) * defile / (tout - vh); g.Plein(Boite(P.right - 9, y, 3, h), 1.5f, Fondu(T.doux, .5f)); }
    }
    static void Pastille_(Toile& g, int t, float x, float y, float r, float a) { Rf b{ x - r, y - r, x + r, y + r }; Coul c, d; TeinteDe(t, c, d); if (!t) { g.Plein(b, r, Fondu(T.plein, a)); g.Contour(b, r, Fondu(T.doux, a), 1.4f); } else if (t == 1) g.Nacre(b, r, a); else g.Degrade2(b, r, Fondu(c, a), Fondu(d, a)); }
};
static PochetteV* Pv() { return Unique<PochetteV>(); }
void PochetteOuvrir(const wstring& c, RECT o, bool au, bool ren) {
    auto v = Pv(); bool la = v->visible && !v->replie, meme = v->cle == c || v->racine == c; if (la && v->cle != c) if (auto q = PochetteParent(c)) if (q->Cle() == v->cle) { v->Naviguer(c, &o, ren); return; }
    if (la && meme && !ren) { v->Cacher(); return; } if (!ren && meme && !v->Rouvrir()) return; wstring rac = la && meme ? v->racine : c; ApercuFermer(true);
    for (auto p : g_panneaux) if (p != v) p->Cacher(); if (v->visible) { v->jeton++; v->Cacher(false); } v->Go(c, o, au, ren); v->racine = rac; if (au) BarreMontrer(true);
}
static const wchar_t* NOMS[] = { L"Verre", L"Nacre", L"Corail", L"Ambre", L"Menthe", L"Ciel", L"Lilas", L"Rose" };
void PochetteMenu(const wstring& k, int x, int y, RECT o, bool au) {
    auto p = PochetteDe(k); if (!p) return; auto m = PochetteFichiers(*p); vector<Entree> e; wchar_t li = p->lieu; auto q = PochetteParent(k); wstring mere = q ? q->Cle() : L""; auto agir = [](Fn f) { return [f] { f(); PochettesEcrire(); PochettesChange(); }; };
    if (!Pv()->visible || Pv()->cle != k) e.push_back({ "dossier", L"Ouvrir", [=] { PochetteOuvrir(k, o, au); } });
    if (m.size() <= 12) e.push_back({ "lecture", L"Tout ouvrir", [m, li] { FermerPanneaux(); for (auto& c : m) if (li == L'b') Ouvrir(c); else LancerApp(c); } }); e.push_back({ nullptr, L"", {} });
    e.push_back({ "crayon", L"Renommer", [=] { PochetteOuvrir(k, o, au, true); } }); int te = p->teinte; Entree co{ "goutte", L"Couleur", {} };
    co.sous = [=] { vector<Entree> s; for (int i = 0; i < NB_TEINTES; i++) { Entree z{ nullptr, NOMS[i], agir([k, i] { if (auto p = PochetteDe(k)) p->teinte = i; }) }; z.coche = i == te; s.push_back(z); } return s; }; e.push_back(co);
    if (li == L'b' && !q) e.push_back({ p->grande ? "moins" : "carres", p->grande ? L"Petit format" : L"Grand format", [k, gr = !p->grande] { BureauFormat(k, gr); } });
    e.push_back({ "trier", L"Trier par nom", agir([k] { if (auto p = PochetteDe(k)) std::stable_sort(p->cles.begin(), p->cles.end(), [l = p->lieu](auto& a, auto& b) { return CompareStringOrdinal(SansAccent(NomMembre(l, a)).c_str(), -1, SansAccent(NomMembre(l, b)).c_str(), -1, TRUE) == CSTR_LESS_THAN; }); }) });
    e.push_back({ nullptr, L"", {} }); if (q) e.push_back({ "sortie", L"Sortir du dossier", [k, mere] { PochetteRemonter(mere, k); PochettesChange(); } }); e.push_back({ "grille", L"Séparer les icônes", [k] { PochetteSeparer(k); PochettesChange(); } });
    if (li == L'm') e.push_back({ "epingle", L"Détacher de la barre", [k] { Oter(R.epingles, k); if (auto p = PochetteDe(k)) g_poch.erase(g_poch.begin() + (p - g_poch.data())); R.Ecrire(); PochettesEcrire(); PochettesChange(); }, true });
    if (li == L'b' && !m.empty()) e.push_back({ "corbeille", m.size() > 1 ? Format(L"Jeter les %d icônes", (int)m.size()) : L"Jeter l'icône", [m] { BureauJeter(m); }, true });
    MenuPetit(x, y, e);
}
void PochettesChange() { BureauRelire(); BarresRedessiner(); if (MenuSurface()) MenuSurface()->Redessiner(); if (Pv()->visible && !Pv()->replie) Pv()->Relire(); }

void Commande(const wstring& s) {
    auto c = Couper(s, L'\t'); if (c.size() < 2) return; if (c[0] == L"epingler" && !Epinglee(c[1])) EpinglerIci(c[1]); else if (c[0] == L"detacher") Desepingler(c[1]);
    else if (c.size() > 2 && c[0] == L"sortir") { if (!PochetteDe(c[1])) return; PochetteRemonter(c[1], c[2]); } else if (c.size() > 2 && c[0] == L"renommer") { if (Pv()->visible) Pv()->Cacher(); BureauRenommerMembre(c[1], c[2]); return; } PochettesChange();
}
void PhotosPochettes(const wstring& d) {
    auto v = Pv(); int n = 0; for (auto& p : vector<Pochette>(g_poch)) { auto z = Moniteurs()[0].r; RECT o{ z.left + 300, z.top + 400, z.left + 350, z.top + 450 }; v->Go(p.Cle(), o, false, n == 1); v->palette = n == 2; v->Photo(d + Format(L"\\dossier-%d.png", n)); if (!n) for (float t : { .15f, .4f, .7f }) { v->anims[-10] = t; v->dernier = Maintenant(); v->Rendre(); v->PhotoTelle(d + Format(L"\\dossier-depli-%d.png", (int)(t * 100))); } v->Cacher(false); if (++n == 6) break; }
    for (auto& p : vector<Pochette>(g_poch)) if (auto q = PochetteParent(p.Cle())) {      // d'un dossier à celui qu'il contient, et retour
        auto z = Moniteurs()[0].r; RECT o{ z.left + 300, z.top + 400, z.left + 350, z.top + 450 }; auto pas = [&](const wchar_t* s) { for (float t : { .2f, .5f, .8f, 1.f }) { v->anims[-10] = t; v->dernier = Maintenant(); v->Rendre(); v->PhotoTelle(d + Format(L"\\sous-%s-%d.png", s, (int)(t * 100))); } };
        wstring mere = q->Cle(); v->Go(mere, o, false, false); v->Photo(d + L"\\sous-mere.png"); for (auto& c : v->items) if (c != p.Cle()) { Rf r = v->TuileDe((int)(std::find(v->items.begin(), v->items.end(), p.Cle()) - v->items.begin())); v->pris = c; v->tire = true; v->sx = r.right - 6; v->sy = r.bottom - 6; v->fus = p.Cle(); v->Photo(d + L"\\sous-vise.png"); v->tire = false; v->pris.clear(); v->fus.clear(); break; }
        RECT t = v->TuileEcran_(p.Cle()); v->Naviguer(p.Cle(), &t); pas(L"entrer"); v->Remonter(); pas(L"retour"); v->Cacher(false); break;
    }
}
