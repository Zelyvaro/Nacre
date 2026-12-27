// Habillage de Windows : cadre de chaque fenêtre, couleur d'accent, curseurs, dossiers ouverts par les autres apps.
// Tout passe par des réglages officiels de Windows, sans rien injecter dans les programmes : les jeux protégés l'ignorent.
#include "interface.h"
#include "pose.h"
#include <exdisp.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shldisp.h>

#define CLE_AVANT CLE_NACRE L"\\Avant"
static COLORREF Ref(Coul c) { return RGB((BYTE)(c.r * 255 + .5f), (BYTE)(c.g * 255 + .5f), (BYTE)(c.b * 255 + .5f)); }

// ── Cadres ──
void Habiller(HWND h, bool devant) {
    COLORREF bord = Ref(devant ? Entre(T.acc[1], T.fond, .12f) : Entre(T.fond, T.texte, .16f)), titre = Ref(T.fond), texte = Ref(devant ? T.texte : T.doux); DWORD rond = 2; BOOL nuit = !T.clair;
    DwmSetWindowAttribute(h, 20, &nuit, sizeof nuit); DwmSetWindowAttribute(h, 33, &rond, sizeof rond); DwmSetWindowAttribute(h, 34, &bord, sizeof bord); DwmSetWindowAttribute(h, 35, &titre, sizeof titre); DwmSetWindowAttribute(h, 36, &texte, sizeof texte);
}
struct Vue { bool devant; int tour; };
static std::unordered_map<HWND, Vue> g_vues; static int g_tour = 1;
static bool Habillable(HWND h) {
    if (!IsWindowVisible(h) || GetAncestor(h, GA_ROOT) != h) return false; LONG_PTR st = GetWindowLongPtrW(h, GWL_STYLE);
    if ((st & WS_CAPTION) != WS_CAPTION && !(st & WS_THICKFRAME)) return false; wchar_t c[32]; GetClassNameW(h, c, 32); return wcsncmp(c, L"Nacre", 5) != 0;
}
void HabillageSuivre() {
    if (!R.cadres || g_essai) return; HWND a = GetForegroundWindow(); if (a) a = GetAncestor(a, GA_ROOT); struct E { HWND a; } e{ a };
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        if (!Habillable(h)) return TRUE; bool d = h == ((E*)l)->a; auto i = g_vues.find(h); if (i != g_vues.end() && i->second.devant == d && i->second.tour == g_tour) return TRUE;
        if (i == g_vues.end()) { DWORD pid; GetWindowThreadProcessId(h, &pid); wstring x = Bas(CheminDuProcessus(pid)); if (x.empty() || CheminDeJeu(x)) { g_vues[h] = { d, -1 }; return TRUE; } } else if (i->second.tour == -1) return TRUE;
        Habiller(h, d); g_vues[h] = { d, g_tour }; return TRUE;
    }, (LPARAM)&e);
    for (auto i = g_vues.begin(); i != g_vues.end();) if (!IsWindow(i->first)) i = g_vues.erase(i); else ++i;
}
static void CadresRendre() { EnumWindows([](HWND h, LPARAM) -> BOOL { if (Habillable(h)) { DWORD d = 0xFFFFFFFF, z = 0; BOOL nuit = RegNombre(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1) == 0; for (int a : { 34, 35, 36 }) DwmSetWindowAttribute(h, a, &d, sizeof d); DwmSetWindowAttribute(h, 33, &z, sizeof z); DwmSetWindowAttribute(h, 20, &nuit, sizeof nuit); } return TRUE; }, 0); }

// ── Couleur d'accent et thème des apps : l'état d'origine est gardé, puis rendu ──
struct Val { const wchar_t *cle, *nom; };
static const Val VALS[] = {
    { L"Software\\Microsoft\\Windows\\DWM", L"AccentColor" }, { L"Software\\Microsoft\\Windows\\DWM", L"ColorizationColor" }, { L"Software\\Microsoft\\Windows\\DWM", L"ColorizationAfterglow" },
    { L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentColorMenu" }, { L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"StartColorMenu" }, { L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette" },
    { L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme" }, { L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme" } };
static void Annoncer() { DWORD_PTR r; SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 200, &r); }
static void Accent() {
    if (!RegNombre(HKEY_CURRENT_USER, CLE_AVANT, L"garde")) {
        for (auto& v : VALS) { BYTE b[256]; DWORD t = sizeof b, ty; if (RegGetValueW(HKEY_CURRENT_USER, v.cle, v.nom, RRF_RT_ANY, &ty, b, &t) == ERROR_SUCCESS) RegSetKeyValueW(HKEY_CURRENT_USER, CLE_AVANT, v.nom, ty, b, t); }
        if (!RegEcrire(HKEY_CURRENT_USER, CLE_AVANT, L"garde", 1)) { Journal(L"couleurs : sauvegarde impossible, rien n'est changé"); return; }
    }
    wstring etat = R.theme + L"/" + R.accent; if (RegLire(HKEY_CURRENT_USER, CLE_AVANT, L"pose") == etat) return;
    Coul b = Entre(T.acc[1], T.acc[0], .15f); if (T.clair) b = Entre(b, C(0), .18f); auto abgr = [](Coul c) { return (DWORD)(0xFF000000 | Ref(c)); }; auto argb = [](Coul c, DWORD a) { return (a << 24) | ((DWORD)(c.r * 255) << 16) | ((DWORD)(c.g * 255) << 8) | (DWORD)(c.b * 255); };
    BYTE pal[32]; Coul n[] = { Entre(b, C(0xFFFFFF), .55f), Entre(b, C(0xFFFFFF), .36f), Entre(b, C(0xFFFFFF), .16f), b, Entre(b, C(0), .25f), Entre(b, C(0), .45f), Entre(b, C(0), .62f), T.acc[0] }; for (int i = 0; i < 8; i++) { DWORD x = Ref(n[i]); memcpy(pal + i * 4, &x, 4); }
    RegEcrire(HKEY_CURRENT_USER, VALS[0].cle, VALS[0].nom, abgr(b)); RegEcrire(HKEY_CURRENT_USER, VALS[1].cle, VALS[1].nom, argb(b, 0xC4)); RegEcrire(HKEY_CURRENT_USER, VALS[2].cle, VALS[2].nom, argb(b, 0xC4)); RegEcrire(HKEY_CURRENT_USER, VALS[3].cle, VALS[3].nom, abgr(b)); RegEcrire(HKEY_CURRENT_USER, VALS[4].cle, VALS[4].nom, abgr(n[4])); RegSetKeyValueW(HKEY_CURRENT_USER, VALS[5].cle, VALS[5].nom, REG_BINARY, pal, 32);
    if (RegLire(HKEY_CURRENT_USER, CLE_AVANT, L"theme") != R.theme) { for (int i : { 6, 7 }) RegEcrire(HKEY_CURRENT_USER, VALS[i].cle, VALS[i].nom, (DWORD)T.clair); RegEcrire(HKEY_CURRENT_USER, CLE_AVANT, L"theme", R.theme); }
    RegEcrire(HKEY_CURRENT_USER, CLE_AVANT, L"pose", etat); std::thread(Annoncer).detach();
}
static void AccentRendre() {
    if (!RegNombre(HKEY_CURRENT_USER, CLE_AVANT, L"garde")) return;
    for (auto& v : VALS) { BYTE b[256]; DWORD t = sizeof b, ty; if (RegGetValueW(HKEY_CURRENT_USER, CLE_AVANT, v.nom, RRF_RT_ANY, &ty, b, &t) == ERROR_SUCCESS) RegSetKeyValueW(HKEY_CURRENT_USER, v.cle, v.nom, ty, b, t); else RegEffacer(HKEY_CURRENT_USER, v.cle, v.nom); }
    RegDeleteTreeW(HKEY_CURRENT_USER, CLE_AVANT); Annoncer();
}

// ── Curseurs : dessinés au lancement, valables tant que Nacre tient l'écran ──
ID2D1DCRenderTarget* RenduBrut();
static const char* FLECHE = "M5 2.500L5 25L10.600 19.700L14.400 28L18.200 26.300L14.500 18.300L22.200 17.800Z";
static const char* MAIN = "M11 5.200A2.300 2.300 0 0 1 15.600 5.200L15.600 13L22.300 14.500A3.200 3.200 0 0 1 24.800 18L24 24.300A5.200 5.200 0 0 1 18.900 28.800L14.600 28.800A5.200 5.200 0 0 1 10.500 26.800L5.200 20A2.050 2.050 0 0 1 8.300 17.300L11 19.600Z";
static const char* DOUBLE_ = "M2.500 16L9 9.500L9 13.700L23 13.700L23 9.500L29.500 16L23 22.500L23 18.300L9 18.300L9 22.500Z";
static const char* CROIX4 = "M16 2L21 7.500L17.900 7.500L17.900 14.100L24.500 14.100L24.500 11L30 16L24.500 21L24.500 17.900L17.900 17.900L17.900 24.500L21 24.500L16 30L11 24.500L14.100 24.500L14.100 17.900L7.500 17.900L7.500 21L2 16L7.500 11L7.500 14.100L14.100 14.100L14.100 7.500L11 7.500Z";
static const char* TEXTE_ = "M12 5C14 5 16 5.500 16 8C16 5.500 18 5 20 5M16 8L16 24M12 27C14 27 16 26.500 16 24C16 26.500 18 27 20 27";
static const char* ANNEAU = "M16 5A11 11 0 1 0 16 27A11 11 0 0 0 16 5Z";
static HCURSOR Curseur(const std::function<void(Toile&, float)>& f, int n, int hx, int hy) {
    HDC dc = CreateCompatibleDC(nullptr); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), n, -n, 1, 32 }; void* p; HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0); HGDIOBJ v = SelectObject(dc, b);
    auto rt = RenduBrut(); RECT r{ 0, 0, n, n }; rt->BindDC(dc, &r); rt->BeginDraw(); rt->SetTransform(D2D1::Matrix3x2F::Identity()); rt->Clear(C(0, 0)); Toile g{ rt }; f(g, n / 32.f); rt->EndDraw(); GdiFlush(); SelectObject(dc, v);
    auto px = (uint32_t*)p; for (int i = 0; i < n * n; i++) { uint32_t a = px[i] >> 24; if (a && a < 255) { uint32_t c = a << 24; for (int k = 0; k < 24; k += 8) c |= std::min(255u, ((px[i] >> k) & 255) * 255 / a) << k; px[i] = c; } }
    HBITMAP m = CreateBitmap(n, n, 1, 1, nullptr); ICONINFO ic{ FALSE, (DWORD)(hx * n / 32), (DWORD)(hy * n / 32), m, b }; HCURSOR c = CreateIconIndirect(&ic); DeleteObject(b); DeleteObject(m); DeleteDC(dc); return c;
}
static vector<std::pair<int, HCURSOR>> LesCurseurs(int n) {
    Coul bord = C(0x0C0E13); auto forme = [bord](const char* d, float an = 0) { return [=](Toile& g, float k) { g.Forme(d, 0, 0, k, bord, 2.4f, an); }; };
    auto trait = [bord](const char* d, float ep) { return [=](Toile& g, float k) { g.Trait(d, 0, 0, k, bord, ep + 2.4f); g.Trait(d, 0, 0, k, C(0, 0), ep); }; };
    vector<std::pair<int, HCURSOR>> v; v.push_back({ 32512, Curseur(forme(FLECHE), n, 5, 3) }); v.push_back({ 32649, Curseur(forme(MAIN), n, 13, 3) }); v.push_back({ 32513, Curseur(trait(TEXTE_, 1.8f), n, 16, 16) });
    v.push_back({ 32644, Curseur(forme(DOUBLE_), n, 16, 16) }); v.push_back({ 32645, Curseur(forme(DOUBLE_, 90), n, 16, 16) }); v.push_back({ 32642, Curseur(forme(DOUBLE_, 45), n, 16, 16) }); v.push_back({ 32643, Curseur(forme(DOUBLE_, -45), n, 16, 16) }); v.push_back({ 32646, Curseur(forme(CROIX4), n, 16, 16) });
    v.push_back({ 32514, Curseur(trait(ANNEAU, 3.6f), n, 16, 16) }); v.push_back({ 32648, Curseur([bord](Toile& g, float k) { const char* d = "M16 5A11 11 0 1 0 16 27A11 11 0 0 0 16 5Z M8.300 8.300L23.700 23.700"; g.Trait(d, 0, 0, k, bord, 5.6f); g.Trait(d, 0, 0, k, C(0xFF6B72), 3.2f); }, n, 16, 16) });
    v.push_back({ 32650, Curseur([bord](Toile& g, float k) { g.Forme(FLECHE, 0, 0, k * .86f, bord, 2.6f, 0); g.Trait(ANNEAU, 17 * k, 1 * k, k * .46f, bord, 9); g.Trait(ANNEAU, 17 * k, 1 * k, k * .46f, C(0, 0), 5); }, n, 4, 3) }); return v;
}
static bool g_curseurs = false;
static void Curseurs() {
    int n = (int)RegNombre(HKEY_CURRENT_USER, L"Control Panel\\Cursors", L"CursorBaseSize", 32); n = std::clamp(n, 32, 256); float e = 1; for (auto& m : Moniteurs()) e = std::max(e, m.ech); if (n == 32) n = (int)(32 * e);
    for (auto& c : LesCurseurs(n)) if (c.second) SetSystemCursor(c.second, c.first); g_curseurs = true;
}
static void CurseursRendre() { SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0); g_curseurs = false; }
void PhotoCurseurs(const wstring& d) { int i = 0; for (auto& c : LesCurseurs(96)) { HDC s = GetDC(nullptr), dc = CreateCompatibleDC(s); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), 96, -96, 1, 32 }; void* p; HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0); SelectObject(dc, b); RECT r{ 0, 0, 96, 96 }; HBRUSH f = CreateSolidBrush(i % 2 ? RGB(240, 240, 244) : RGB(40, 44, 58)); FillRect(dc, &r, f); DrawIconEx(dc, 0, 0, c.second, 96, 96, 0, nullptr, DI_NORMAL); GdiFlush(); for (int k = 0; k < 96 * 96; k++) ((uint32_t*)p)[k] |= 0xFF000000; EcrirePng(d + Format(L"\\curseur-%02d.png", i++), p, 96, 96, 384); DeleteDC(dc); DeleteObject(b); ReleaseDC(nullptr, s); } }

// ── Ensemble ──
void HabillageDebut() { if (g_essai) return; RegEcrire(HKEY_CURRENT_USER, CLE_NACRE, L"Habille", 1); if (R.cadres) { Accent(); HabillageSuivre(); } if (R.curseurs) Curseurs(); }
void HabillageRefaire() { if (g_essai) return; g_tour++; if (R.cadres) { Accent(); HabillageSuivre(); } else { CadresRendre(); AccentRendre(); g_vues.clear(); } if (R.curseurs) Curseurs(); else if (g_curseurs) CurseursRendre(); }
void HabillageRendre() { DispositionsArrimage(false); if (g_essai || !RegNombre(HKEY_CURRENT_USER, CLE_NACRE, L"Habille")) return; RegEffacer(HKEY_CURRENT_USER, CLE_NACRE, L"Habille"); AccentRendre(); CadresRendre(); CurseursRendre(); }

// ── Un dossier ouvert par une autre app arrive dans l'explorateur de Windows : on le reprend dans le nôtre ──
static wstring CheminDe(HWND h, wstring& choisi) {
    ComPtr<IShellWindows> w; if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&w)))) return L""; long n = 0; w->get_Count(&n);
    for (long i = 0; i < n; i++) {
        VARIANT v; VariantInit(&v); v.vt = VT_I4; v.lVal = i; ComPtr<IDispatch> d; ComPtr<IWebBrowser2> b; if (FAILED(w->Item(v, &d)) || !d || FAILED(d.As(&b))) continue; SHANDLE_PTR x = 0; b->get_HWND(&x); if ((HWND)x != h) continue;
        ComPtr<IDispatch> doc; ComPtr<IShellFolderViewDual> f; ComPtr<::Folder> fo; ComPtr<Folder2> f2; ComPtr<FolderItem> it; ComPtr<FolderItems> se; BSTR c = nullptr; if (FAILED(b->get_Document(&doc)) || !doc || FAILED(doc.As(&f)) || FAILED(f->get_Folder(&fo)) || !fo || FAILED(fo.As(&f2)) || FAILED(f2->get_Self(&it)) || !it) return L""; it->get_Path(&c); wstring r = c ? c : L""; SysFreeString(c);
        if (SUCCEEDED(f->SelectedItems(&se)) && se) { long k = 0; se->get_Count(&k); if (k) { ComPtr<FolderItem> s; VARIANT z; VariantInit(&z); z.vt = VT_I4; z.lVal = 0; if (SUCCEEDED(se->Item(z, &s)) && s && SUCCEEDED(s->get_Path(&c))) { choisi = c ? c : L""; SysFreeString(c); } } } return r;
    } return L"";
}
int Reprendre(HWND h) {
    wchar_t c[32]; GetClassNameW(h, c, 32); if (wcscmp(c, L"CabinetWClass")) return 1; wstring ch, sel; ULONGLONG t = GetTickCount64(); const wchar_t* voie = L"";
    while (IsWindow(h) && GetTickCount64() - t < 2500) {
        ch = CheminDe(h, sel); voie = L"objet"; if (!ch.empty()) break;
        wchar_t b[1024] = L""; GetWindowTextW(h, b, 1024); wstring ti = b; for (auto s : { L" - Explorateur de fichiers", L" - File Explorer" }) { size_t p = ti.rfind(s); if (p != wstring::npos) ti.resize(p); } size_t p = ti.find(L" et "); if (p != wstring::npos && !Existe(ti)) ti.resize(p);
        if (ti.size() > 2 && ti[1] == L':' && Existe(ti)) { ch = ti; voie = L"titre"; break; } Sleep(60);
    }
    if (ch.rfind(L"::{20D04FE0", 0) == 0 || ch.rfind(L"::{F874310E", 0) == 0 || ch.rfind(L"::{679F85CB", 0) == 0) ch = L"pc"; else if (ch.rfind(L"::{645FF040", 0) == 0) ch = L"corbeille";
    bool bon = ch == L"pc" || ch == L"corbeille" || (!ch.empty() && ch[0] != L':' && (GetFileAttributesW(ch.c_str()) & (FILE_ATTRIBUTE_DIRECTORY | 0x80000000)) == FILE_ATTRIBUTE_DIRECTORY);
    Journal(L"dossier d'une autre app : %s (%s)", bon ? L"repris" : L"laissé à Windows", voie); if (!bon) { ShowWindowAsync(h, SW_SHOW); return 1; }
    Outil(L"--fichiers \"" + ch + (ch.back() == L'\\' ? L"\\\"" : L"\"") + (sel.empty() ? L"" : L" \"" + sel + L"\"")); PostMessageW(h, WM_CLOSE, 0, 0); return 0;
}
