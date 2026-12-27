// Fenêtres ouvertes, regroupement par app, rangement, catalogue.
#include "pochettes.h"
#include <propsys.h>
#include <propkey.h>
#include <propvarutil.h>

vector<App> g_apps;
vector<Fen> g_fen;
HWND g_active = nullptr;
static std::unordered_map<HWND, wstring> g_cles;         // la clé d'une fenêtre ne change pas : lue une fois
static std::vector<HWND> g_ordre;                        // ordre d'apparition des groupes
static std::unordered_map<wstring, int> g_rang; static int g_prochain = 0;
std::map<HWND, bool> g_clignote;

// ── Catalogue ──
void CatalogueLire() {
    g_apps.clear(); g_cles.clear();
    for (auto& l : Couper(Utf16(LireFichier(Donnees() + L"\\catalogue.txt")), L'\n')) {
        auto c = Couper(l, L'\t');
        if (c.size() >= 3 && !c[0].empty()) g_apps.push_back({ c[0], c[1], c[2], SansAccent(c[0]) });
    }
}
void CatalogueRafraichir() {
    HANDLE h = Lancer(L"--catalogue");
    if (h) std::thread([h] { WaitForSingleObject(h, 60000); CloseHandle(h); DansInterface([] { CatalogueLire(); FenetresRelire(); ToutRedessiner(); }); }).detach();
}
void ClesOublier() { g_cles.clear(); }
const App* AppParId(const wstring& id) { if (id.rfind(L"fichier:", 0) == 0) return AppFichier(id); for (auto& a : g_apps) if (!_wcsicmp(a.id.c_str(), id.c_str())) return &a; return nullptr; }
void LancerApp(const wstring& id) {
    auto a = AppParId(id);
    if (id.rfind(L"fichier:", 0) == 0) Ouvrir(id.substr(8));
    else if (id == L"Nacre.Taches") Outil(L"--taches"); else Ouvrir(L"shell:AppsFolder\\" + (a ? a->id : id));
}

// ── Relevé ──
void Identite(HWND h, const wchar_t* id) { if (g_essai) return; ComPtr<IPropertyStore> ps; if (FAILED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&ps)))) return; PROPVARIANT v; v.vt = VT_LPWSTR; v.pwszVal = (PWSTR)id; ps->SetValue(PKEY_AppUserModel_ID, v); }
static bool Voilee(HWND h) { DWORD c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return c != 0; }
bool FenetreValable(HWND h) {
    if (!IsWindowVisible(h)) return false;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) || ((ex & WS_EX_NOACTIVATE) && !(ex & WS_EX_APPWINDOW))) return false;
    if (GetWindow(h, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return false;
    if (Voilee(h)) return false;
    wchar_t c[64]; GetClassNameW(h, c, 64);
    if (!wcsncmp(c, L"Nacre.", 6)) return !wcscmp(c, L"Nacre.Surface") && GetWindowTextLengthW(h) && (ex & WS_EX_APPWINDOW);
    if (!wcscmp(c, L"Windows.UI.Core.CoreWindow") || !wcscmp(c, L"Nacre.Bureau") || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")) return false;
    return GetWindowTextLengthW(h) > 0;
}
static wstring CleDe(HWND h) {
    auto i = g_cles.find(h);
    if (i != g_cles.end()) return i->second;
    wstring id;
    ComPtr<IPropertyStore> ps;
    if (SUCCEEDED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&ps)))) {
        PROPVARIANT v; PropVariantInit(&v);
        if (SUCCEEDED(ps->GetValue(PKEY_AppUserModel_ID, &v)) && v.vt == VT_LPWSTR && v.pwszVal) id = v.pwszVal;
        PropVariantClear(&v);
    }
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    wstring exe = Bas(CheminDuProcessus(pid)), cle;
    if (!id.empty()) if (auto a = AppParId(id)) cle = L"app:" + a->id; if (cle.empty() && (id.rfind(L"Nacre.", 0) == 0 || id.rfind(L"Microsoft.WindowsCalculator", 0) == 0)) cle = L"app:" + id;
    if (cle.empty()) if (wstring e = EpingleDuProgramme(exe); !e.empty()) cle = L"app:" + e;
    if (cle.empty()) {
        // même exe, sinon même nom : Discord s'ouvre par Update.exe, les jeux Steam et Epic par une adresse
        const App* mieux = nullptr; int note = 0;
        if (!exe.empty() && NomDe(exe) != L"applicationframehost.exe") {
            auto net = [](const wstring& s) { wstring r; for (wchar_t c : SansAccent(s)) if (iswalnum(c)) r += c; return r; };
            wstring n = NomDe(exe); n = net(n.substr(0, n.rfind(L'.'))); wchar_t t[256] = L""; InternalGetWindowText(h, t, 256); wstring ti = net(t);
            for (auto& a : g_apps) {
                wstring m = net(a.nom); int v = 0;
                if (!a.exe.empty() && a.exe == exe) v = m == n ? 5 : 4; else if (m == n) v = 3; else if (m.size() >= 6 && n.rfind(m, 0) == 0) v = 2; else if (m.size() >= 6 && ti.rfind(m, 0) == 0 && a.exe.empty()) v = 1;
                if (v > note) { note = v; mieux = &a; }
            }
        }
        cle = mieux ? L"app:" + mieux->id : !id.empty() && exe.find(L"applicationframehost") != wstring::npos ? L"app:" + id : exe.empty() ? Format(L"pid:%u", pid) : exe;
    }
    return g_cles[h] = cle;
}
void FenetresRelire() {
    vector<Fen> v;
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        if (FenetreValable(h)) {
            wchar_t t[256]; t[0] = 0; InternalGetWindowText(h, t, 256);
            ((vector<Fen>*)l)->push_back({ h, t, CleDe(h), MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), IsIconic(h) != 0 });
        }
        return TRUE;
    }, (LPARAM)&v);
    for (auto i = g_cles.begin(); i != g_cles.end();) if (!IsWindow(i->first)) { g_clignote.erase(i->first); i = g_cles.erase(i); } else ++i;
    // les groupes gardent leur place dans la barre : rang donné à la première apparition
    for (int i = (int)v.size() - 1; i >= 0; i--) if (!g_rang.count(v[i].cle)) g_rang[v[i].cle] = ++g_prochain;
    for (auto i = g_rang.begin(); i != g_rang.end();) {
        bool la = false; for (auto& f : v) if (f.cle == i->first) la = true;
        if (!la) i = g_rang.erase(i); else ++i;
    }
    g_fen = std::move(v);
    HWND a = GetForegroundWindow(); g_active = a ? GetAncestor(a, GA_ROOTOWNER) : nullptr;
    if (g_active) g_clignote.erase(g_active);
}

// Ordre choisi en glissant les icônes. Les épinglées suivent R.epingles ; une app seulement ouverte reste à côté de sa voisine de gauche.
static vector<wstring> g_places;
static void Ordonner(vector<Groupe>& r) {
    if (g_places.empty()) return; vector<Groupe> f, reste; for (auto& g : r) (g.epingle ? f : reste).push_back(std::move(g));
    auto la = [&](const wstring& c) { for (size_t i = 0; i < f.size(); i++) if (f[i].cle == c) return (int)i; return -1; };
    for (size_t i = 0; i < g_places.size(); i++) { auto g = std::find_if(reste.begin(), reste.end(), [&](auto& x) { return x.cle == g_places[i]; }); if (g == reste.end()) continue; int p = -1; for (size_t j = i; j-- > 0 && p < 0;) p = la(g_places[j]); f.insert(f.begin() + p + 1, std::move(*g)); reste.erase(g); }
    for (auto& g : reste) f.push_back(std::move(g)); r.swap(f);
}
void GroupeDeplacer(const wstring& cle, const wstring& repere, bool apres) {
    if (cle == repere) return; auto r = Groupes(); g_places.clear(); for (auto& g : r) if (g.cle != cle) g_places.push_back(g.cle); auto i = std::find(g_places.begin(), g_places.end(), repere); if (i == g_places.end()) return; g_places.insert(i + (apres ? 1 : 0), cle);
    // les épinglées visibles échangent leurs places entre elles, celles qu'on ne voit pas gardent la leur
    vector<wstring> n; for (auto& c : g_places) for (auto& g : r) if (g.cle == c && g.epingle) n.push_back(g.id); size_t k = 0; for (auto& e : R.epingles) { bool vue = false; for (auto& g : r) if (g.epingle && g.id == e) vue = true; if (vue && k < n.size()) e = n[k++]; }
}
void EpinglerIci(const wstring& id) {
    auto r = Groupes(); auto p = R.epingles.end(); bool la = false; for (auto& g : r) { if (g.epingle) { if (!la) p = std::find(R.epingles.begin(), R.epingles.end(), g.id); } else if (g.id == id) { la = true; if (p == R.epingles.end()) p = R.epingles.begin(); else ++p; } }
    R.epingles.insert(la ? p : R.epingles.end(), id); R.Ecrire();
}
vector<Groupe> Groupes(HMONITOR mon) {
    vector<Groupe> r;
    for (auto& e : R.epingles) {
        if (EstPochette(e)) { if (auto p = PochetteDe(e)) { Groupe g; g.id = g.cle = e; g.nom = p->nom; g.teinte = p->teinte; g.epingle = true; g.membres = PochetteSources(*p); if (!g.membres.empty()) r.push_back(g); } continue; }
        auto a = AppParId(e); Groupe g; g.id = e; g.epingle = true;
        g.cle = L"app:" + (a ? a->id : e); g.nom = a ? a->nom : NomDe(e); g.source = g.cle;
        r.push_back(g);
    }
    vector<Fen> f = g_fen;
    std::stable_sort(f.begin(), f.end(), [](auto& a, auto& b) { return g_rang[a.cle] < g_rang[b.cle]; });
    for (auto& w : f) {
        if (mon && w.mon != mon) continue;
        Groupe* g = nullptr; for (auto& x : r) { if (!_wcsicmp(x.cle.c_str(), w.cle.c_str())) g = &x; for (auto& k : x.membres) if (!_wcsicmp(k.c_str(), w.cle.c_str())) g = &x; }
        if (!g) {
            Groupe n; n.cle = n.source = w.cle; n.nom = w.titre;
            if (w.cle.rfind(L"app:", 0) == 0) { n.id = w.cle.substr(4); if (n.id == L"Nacre.Images") n.nom = L"Images"; if (auto a = AppParId(n.id)) n.nom = a->nom; }
            else { n.nom = NomDe(w.cle); size_t p = n.nom.rfind(L'.'); if (p != wstring::npos) n.nom.resize(p); if (!n.nom.empty()) n.nom[0] = towupper(n.nom[0]); }
            r.push_back(n); g = &r.back();
        }
        g->fen.push_back(w);
        if (g_clignote.count(w.h)) g->clignote = true;
    }
    Ordonner(r); return r;
}

// ── Actions ──
void Activer(HWND h) {
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE);
    HWND p = GetLastActivePopup(h);
    SwitchToThisWindow(IsWindowVisible(p) ? p : h, TRUE);
}
void Basculer(HWND h) { if (g_active == h && !IsIconic(h)) ShowWindowAsync(h, SW_MINIMIZE); else Activer(h); }

// Un jeu se reconnaît à son programme, sinon à la classe de fenêtre de son moteur. Gardé en mémoire : la question revient chaque seconde.
static bool EstJeu(HWND h) {
    static std::unordered_map<HWND, std::pair<DWORD, bool>> vus; DWORD pid = 0; GetWindowThreadProcessId(h, &pid); auto i = vus.find(h); if (i != vus.end() && i->second.first == pid) return i->second.second; if (vus.size() > 400) vus.clear();
    wstring x = Bas(CheminDuProcessus(pid)); bool j = ExeDeJeu(x); wchar_t c[64] = L""; GetClassNameW(h, c, 64);
    if (!j && x.find(L"editor") == wstring::npos && x.find(L"launcher") == wstring::npos) for (auto k : { L"UnrealWindow", L"UnityWndClass", L"grcWindow", L"prism3d" }) if (!wcscmp(c, k)) j = true;
    vus[h] = { pid, j }; return j;
}
bool JeuDevant(HMONITOR m) {
    HWND a = GetForegroundWindow(); if (a && !IsIconic(a) && MonitorFromWindow(a, MONITOR_DEFAULTTONULL) == m && EstJeu(a)) return true;
    MONITORINFO i{ sizeof i }; GetMonitorInfoW(m, &i); struct E { RECT r; bool jeu; } e{ i.rcMonitor, false };
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        auto& e = *(E*)l; RECT r, x; if (!IsWindowVisible(h) || IsIconic(h) || Voilee(h) || !GetWindowRect(h, &r) || !IntersectRect(&x, &r, &e.r)) return TRUE;
        if (double(x.right - x.left) * (x.bottom - x.top) < .3 * (e.r.right - e.r.left) * (e.r.bottom - e.r.top)) return TRUE;
        wchar_t c[64]; GetClassNameW(h, c, 64); if (!wcsncmp(c, L"Nacre", 5) || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")) return TRUE;
        if (EstJeu(h)) { e.jeu = true; return FALSE; }
        return (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) ? TRUE : FALSE;      // les calques posés sur un jeu (Discord, Medal) ne le cachent pas
    }, (LPARAM)&e);
    return e.jeu;
}

// La première vraie fenêtre qui occupe l'écran décide : si elle le couvre en entier sans cadre, c'est un plein écran.
bool PleinEcran(HMONITOR m) {
    MONITORINFO i{ sizeof i }; GetMonitorInfoW(m, &i);
    struct E { RECT r; bool plein; } e{ i.rcMonitor, false };
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        auto& e = *(E*)l; RECT r, x;
        if (!IsWindowVisible(h) || IsIconic(h) || Voilee(h) || !GetWindowRect(h, &r) || !IntersectRect(&x, &r, &e.r)) return TRUE;
        wchar_t c[64]; GetClassNameW(h, c, 64);
        if (!wcsncmp(c, L"Nacre", 5) || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW") || !wcscmp(c, L"Shell_TrayWnd") || !wcscmp(c, L"Shell_SecondaryTrayWnd")) return TRUE;
        LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE), st = GetWindowLongPtrW(h, GWL_STYLE);
        if (ex & (WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return TRUE;
        double part = double(x.right - x.left) * (x.bottom - x.top) / (double(e.r.right - e.r.left) * (e.r.bottom - e.r.top));
        if (part < .4) return TRUE;
        bool couvre = r.left <= e.r.left && r.top <= e.r.top && r.right >= e.r.right && r.bottom >= e.r.bottom;
        e.plein = couvre && !(IsZoomed(h) && (st & (WS_CAPTION | WS_THICKFRAME)));
        return FALSE;
    }, (LPARAM)&e);
    return e.plein;
}

// Marge invisible des fenêtres Windows, à compenser pour qu'elles touchent vraiment les bords.
static void Poser(HWND h, RECT z) {
    if (IsZoomed(h) || IsIconic(h)) ShowWindow(h, SW_RESTORE);
    RECT w, v; GetWindowRect(h, &w); if (!(GetWindowLongPtrW(h, GWL_STYLE) & WS_THICKFRAME)) { SetWindowPos(h, nullptr, (z.left + z.right - w.right + w.left) / 2, (z.top + z.bottom - w.bottom + w.top) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); return; }   // taille fixe : au milieu
    if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &v, sizeof v))) {
        z.left -= v.left - w.left; z.top -= v.top - w.top; z.right += w.right - v.right; z.bottom += w.bottom - v.bottom;
    }
    SetWindowPos(h, nullptr, z.left, z.top, z.right - z.left, z.bottom - z.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}
static std::unordered_map<HWND, std::pair<int, RECT>> g_range;   // zone actuelle et place d'avant
static std::unordered_map<HWND, RECT> g_poses;           // où la fenêtre a été posée : si elle a changé de taille depuis, on la laisse
void Ranger(HWND h, int z) {
    if (!FenetreValable(h)) return;
    if (z == 7) { ShowWindowAsync(h, SW_MINIMIZE); return; }
    if (z == 0) { ShowWindowAsync(h, SW_MAXIMIZE); g_range.erase(h); return; }
    if (z == 8) {
        if (IsZoomed(h)) { ShowWindowAsync(h, SW_RESTORE); return; }
        auto i = g_range.find(h);
        if (i != g_range.end()) { RECT r = i->second.second; g_range.erase(i); SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE); }
        else ShowWindowAsync(h, SW_MINIMIZE);
        return;
    }
    RECT av; GetWindowRect(h, &av); auto i = g_range.find(h); if (i != g_range.end()) av = i->second.second;
    MONITORINFO m{ sizeof m }; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m);
    RECT t = m.rcWork; int mx = (t.left + t.right) / 2, my = (t.top + t.bottom) / 2;
    if (z == 1 || z == 3 || z == 5) t.right = mx; else t.left = mx;
    if (z == 3 || z == 4) t.bottom = my; else if (z == 5 || z == 6) t.top = my;
    Poser(h, t); g_range[h] = { z, av }; g_poses[h] = t;
}
static void Rentrer(HWND h, RECT z);
void PoserEn(HWND h, RECT z, RECT av) { for (auto i = g_range.begin(); i != g_range.end();) if (!IsWindow(i->first)) { g_poses.erase(i->first); i = g_range.erase(i); } else ++i; auto i = g_range.find(h); if (i != g_range.end()) av = i->second.second; Poser(h, z); g_range[h] = { 9, av }; g_poses[h] = z; Plus_tard(220, [h, z] { Rentrer(h, z); });
}
static void Rentrer(HWND h, RECT z) {              // plus large que sa place : elle reste entière à l'écran
    auto i = g_poses.find(h); if (i == g_poses.end() || !EqualRect(&i->second, &z) || (GetAsyncKeyState(VK_LBUTTON) < 0)) return; RECT r, t = MoniteurDe({ (z.left + z.right) / 2, (z.top + z.bottom) / 2 }).travail; if (IsHungAppWindow(h) || !GetWindowRect(h, &r)) return; int dx = r.right > t.right + 20 ? (int)std::max(t.left - 8 - r.left, t.right + 8 - r.right) : 0, dy = r.bottom > t.bottom + 20 ? (int)std::max(t.top - r.top, t.bottom + 8 - r.bottom) : 0;
    if (dx < 0 || dy < 0) SetWindowPos(h, nullptr, r.left + std::min(dx, 0), r.top + std::min(dy, 0), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}
void RendreTaille(HWND h) {
    auto i = g_range.find(h); if (i == g_range.end()) return; RECT a = i->second.second, r, z = g_poses.count(h) ? g_poses[h] : RECT{}; g_range.erase(i); g_poses.erase(h); if (IsZoomed(h) || !GetWindowRect(h, &r)) return; int w = a.right - a.left, l = r.right - r.left; if (z.right && abs((z.right - z.left) - l) > 40) return;
    POINT c; GetCursorPos(&c); int x = l > 0 ? c.x - (int)((double)(c.x - r.left) * w / l) : r.left; SetWindowPos(h, nullptr, x, r.top, w, a.bottom - a.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}
void RangerTouche(UINT vk, bool maj) {
    HWND h = GetForegroundWindow(); if (!h) return; h = GetAncestor(h, GA_ROOT);
    if (!FenetreValable(h)) return;
    if (maj && (vk == VK_LEFT || vk == VK_RIGHT)) {                 // écran voisin
        auto v = Moniteurs(); std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.r.left < b.r.left; });
        HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST); int n = (int)v.size(), k = 0;
        for (int i = 0; i < n; i++) if (v[i].h == m) k = i;
        int d = (k + (vk == VK_RIGHT ? 1 : n - 1)) % n; if (d == k) return;
        RECT r; bool z = IsZoomed(h) != 0; if (z) ShowWindow(h, SW_RESTORE); GetWindowRect(h, &r);
        SetWindowPos(h, nullptr, v[d].r.left + (r.left - v[k].r.left), v[d].r.top + (r.top - v[k].r.top), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        if (z) ShowWindow(h, SW_MAXIMIZE);
        return;
    }
    auto i = g_range.find(h); int z = i == g_range.end() ? -1 : i->second.first;
    if (vk == VK_UP) Ranger(h, z == 1 || z == 5 ? 3 : z == 2 || z == 6 ? 4 : 0);
    else if (vk == VK_DOWN) Ranger(h, z == 1 || z == 3 ? 5 : z == 2 || z == 4 ? 6 : 8);
    else if (vk == VK_LEFT) Ranger(h, z == 2 || z == 4 || z == 6 ? 8 : 1);
    else Ranger(h, z == 1 || z == 3 || z == 5 ? 8 : 2);
}
