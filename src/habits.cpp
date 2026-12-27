// Police, icônes, sons et écran de verrouillage de tout Windows. Uniquement des emplacements que Windows lit lui-même :
// aucun fichier signé n'est réécrit, donc ni les mises à jour ni les antitriches ne voient de fichier abîmé.
#include "habits.h"
#include "dessin.h"
#include "pose.h"
#include "fonds.h"
#include <compressapi.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.UserProfile.h>
ID2D1DCRenderTarget* RenduBrut();

// ── Registre avec mémoire : la première valeur vue est gardée ──
struct Garde {
    HKEY r; wstring k;
    static wstring Nom_(const wstring& c, const wstring& n) { return c + L"|" + n; }
    void Noter(const wstring& c, const wchar_t* n) {
        wstring q = Nom_(c, n); DWORD z = 0; if (RegGetValueW(r, k.c_str(), q.c_str(), RRF_RT_REG_BINARY, nullptr, nullptr, &z) == ERROR_SUCCESS) return; BYTE b[8196]; DWORD t = sizeof b - 4, ty = 0xFFFFFFFF; HKEY h; DWORD e = RegOpenKeyExW(r, c.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h); if (!e) { e = RegQueryValueExW(h, n, nullptr, &ty, b + 4, &t); RegCloseKey(h); } if (e) { ty = 0xFFFFFFFF; t = 0; } memcpy(b, &ty, 4); RegSetKeyValueW(r, k.c_str(), q.c_str(), REG_BINARY, b, t + 4);
    }
    bool Mettre(const wstring& c, const wchar_t* n, const wstring& v, DWORD ty = REG_SZ) { Noter(c, n); HKEY h; if (RegCreateKeyExW(r, c.c_str(), 0, nullptr, 0, KEY_WRITE | KEY_WOW64_64KEY, nullptr, &h, nullptr)) { Journal(L"habits : %s refusé", c.c_str()); return false; } DWORD e = RegSetValueExW(h, n, 0, ty, (const BYTE*)v.c_str(), (DWORD)(v.size() + 1) * 2); RegCloseKey(h); return !e; }
    bool Mettre(const wstring& c, const wchar_t* n, DWORD v) { Noter(c, n); HKEY h; if (RegCreateKeyExW(r, c.c_str(), 0, nullptr, 0, KEY_WRITE | KEY_WOW64_64KEY, nullptr, &h, nullptr)) return false; DWORD e = RegSetValueExW(h, n, 0, REG_DWORD, (const BYTE*)&v, 4); RegCloseKey(h); return !e; }
    bool La() { HKEY h; if (RegOpenKeyExW(r, k.c_str(), 0, KEY_READ, &h)) return false; RegCloseKey(h); return true; }
    // une clé de disque laissée vide compterait encore : elle s'en va avec sa lettre, si rien d'autre n'y est
    void Vider(wstring c) { for (int i = 0; i < 2; i++) { HKEY h; if (RegOpenKeyExW(r, c.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h)) return; DWORD s = 1, v = 1; RegQueryInfoKeyW(h, nullptr, nullptr, nullptr, &s, nullptr, nullptr, &v, nullptr, nullptr, nullptr, nullptr); RegCloseKey(h); if (s || v || RegDeleteKeyExW(r, c.c_str(), KEY_WOW64_64KEY, 0)) return; c = c.substr(0, c.rfind(L'\\')); } }
    void Rendre() {
        HKEY h; if (RegOpenKeyExW(r, k.c_str(), 0, KEY_READ, &h)) return; vector<std::pair<wstring, std::string>> v; for (DWORD i = 0;; i++) { wchar_t n[1024]; BYTE b[8200]; DWORD a = 1024, t = sizeof b; if (RegEnumValueW(h, i, n, &a, nullptr, nullptr, b, &t)) break; if (t >= 4) v.push_back({ n, std::string((char*)b, t) }); } RegCloseKey(h);
        for (auto& x : v) { size_t p = x.first.rfind(L'|'); if (p == wstring::npos) continue; wstring c = x.first.substr(0, p), n = x.first.substr(p + 1); DWORD ty = *(DWORD*)x.second.data(); HKEY q; if (RegOpenKeyExW(r, c.c_str(), 0, KEY_WRITE | KEY_WOW64_64KEY, &q)) continue; if (ty == 0xFFFFFFFF) RegDeleteValueW(q, n.c_str()); else RegSetValueExW(q, n.c_str(), 0, ty, (BYTE*)x.second.data() + 4, (DWORD)x.second.size() - 4); RegCloseKey(q); if (ty == 0xFFFFFFFF && c.find(L"\\Drive") != wstring::npos) Vider(c); } RegDeleteTreeW(r, k.c_str());
    }
};
static Garde Du(const wchar_t* q) { return { HKEY_CURRENT_USER, wstring(CLE_NACRE) + L"\\Habits\\" + q }; }
#define CLE_COEUR L"Software\\Nacre\\Coeur"

// ── Police ──
static vector<std::string> Polices() {             // légère, demi-légère, normale, demi-grasse, grasse
    vector<std::string> v; HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(2), L"POLICE"); HGLOBAL m = r ? LoadResource(nullptr, r) : nullptr; HMODULE c = LoadLibraryW(L"cabinet.dll"); if (!m || !c) return v; DECOMPRESSOR_HANDLE h; auto cr = (decltype(&CreateDecompressor))GetProcAddress(c, "CreateDecompressor"); auto de = (decltype(&Decompress))GetProcAddress(c, "Decompress"); auto fe = (decltype(&CloseDecompressor))GetProcAddress(c, "CloseDecompressor"); if (!cr || !de || !cr(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return v; void* d = LockResource(m); SIZE_T n = SizeofResource(nullptr, r), t = 0; de(h, d, n, nullptr, 0, &t); std::string o(t, 0); if (t && de(h, d, n, o.data(), t, &t)) for (size_t p = 0; p + 4 <= t;) { DWORD l = *(DWORD*)&o[p]; if (p + 4 + l > t) break; v.push_back(o.substr(p + 4, l)); p += 4 + l; } fe(h); return v;
}
static unsigned Gros(const std::string& d, size_t p, int n) { unsigned v = 0; while (n--) v = v << 8 | (BYTE)d[p++]; return v; }
static void GrosMettre(std::string& d, size_t p, unsigned v) { for (int i = 0; i < 4; i++) d[p + i] = (char)(v >> (24 - 8 * i)); }
static unsigned Somme(const std::string& d, size_t p, size_t n) { unsigned s = 0; for (size_t i = 0; i < n; i += 4) { unsigned v = 0; for (int k = 0; k < 4; k++) v = v << 8 | (i + k < d.size() - p && i + k < ((n + 3) & ~3u) ? (BYTE)d[p + i + k] : 0); s += v; } return s; }
// Windows cherche sa police par son nom : la nôtre répond à ce nom, sur cet ordinateur seulement
static void Rebaptiser(std::string& d) {
    int n = Gros(d, 4, 2); size_t tete = 0; for (int i = 0; i < n; i++) { size_t e = 12 + i * 16, p = Gros(d, e + 8, 4), l = Gros(d, e + 12, 4); if (!d.compare(e, 4, "head")) tete = p; if (d.compare(e, 4, "name")) continue; for (auto q : { L"Nacre UI", L"NacreUI" }) { std::string a, b; wstring neuf = L"Segoe" + wstring(q).substr(5); for (const wchar_t* c = q; *c; c++) { a += '\0'; a += (char)*c; } for (auto c : neuf) { b += '\0'; b += (char)c; } for (size_t k = d.find(a, p); k != std::string::npos && k < p + l; k = d.find(a, k + 1)) d.replace(k, a.size(), b); } GrosMettre(d, e + 4, Somme(d, p, l)); }
    if (tete) { GrosMettre(d, tete + 8, 0); GrosMettre(d, tete + 8, 0xB1B0AFBA - Somme(d, 0, d.size())); }
}
static const wchar_t* FACES[] = { L"Light", L"Semilight", L"Regular", L"Semibold", L"Bold" };
static wstring DosPolices() { return Env(L"LOCALAPPDATA") + L"\\Microsoft\\Windows\\Fonts"; }
static void Textes(const wchar_t* face, bool rendre) {      // titres, menus, boîtes de message, infobulles, icônes de toutes les apps classiques
    const wchar_t* K = CLE_NACRE L"\\Habits"; NONCLIENTMETRICSW m{ sizeof m }; LOGFONTW ic{}; if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0) || !SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof ic, &ic, 0)) return; LOGFONTW* f[] = { &m.lfCaptionFont, &m.lfSmCaptionFont, &m.lfMenuFont, &m.lfStatusFont, &m.lfMessageFont, &ic };
    bool autre = false; for (int i = 0; i < 6; i++) { wstring n = Format(L"Texte%d", i), a = RegLire(HKEY_CURRENT_USER, K, n.c_str()); if (!rendre && a.empty()) RegEcrire(HKEY_CURRENT_USER, K, n.c_str(), wstring(f[i]->lfFaceName)); wstring v = rendre ? a : wstring(face); if (v.empty() || v == f[i]->lfFaceName) { if (rendre) RegEffacer(HKEY_CURRENT_USER, K, n.c_str()); continue; } wcsncpy_s(f[i]->lfFaceName, v.c_str(), _TRUNCATE); autre = true; if (rendre) RegEffacer(HKEY_CURRENT_USER, K, n.c_str()); }
    if (autre) { SystemParametersInfoW(SPI_SETICONTITLELOGFONT, sizeof ic, &ic, SPIF_UPDATEINIFILE); SystemParametersInfoW(SPI_SETNONCLIENTMETRICS, sizeof m, &m, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }
}
static void Police(bool on) {
    auto g = Du(L"Police"); const wchar_t* K = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts"; wstring d = DosPolices(); if (!on) { Textes(L"", true); if (!g.La()) return; for (auto f : FACES) { wstring c = d + L"\\NacreUI-" + f + L".ttf"; RemoveFontResourceExW(c.c_str(), 0, nullptr); if (!DeleteFileW(c.c_str())) MoveFileExW(c.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT); } g.Rendre(); return; }
    SHCreateDirectoryExW(nullptr, d.c_str(), nullptr); bool la = true; for (auto f : FACES) if (!Existe(d + L"\\NacreUI-" + f + L".ttf")) la = false; if (!la) { auto v = Polices(); if (v.size() != 5) { Journal(L"habits : polices illisibles"); return; } for (int i = 0; i < 5; i++) EcrireFichier(d + L"\\NacreUI-" + FACES[i] + L".ttf", v[i]); }
    int n = 0; for (auto f : FACES) { wstring c = d + L"\\NacreUI-" + f + L".ttf", nom = L"Nacre UI" + (wcscmp(f, L"Regular") ? wstring(L" ") + f : L"") + L" (TrueType)"; g.Mettre(K, nom.c_str(), c); n += AddFontResourceExW(c.c_str(), 0, nullptr) > 0; } if (n < 5) Journal(L"habits : %d polices sur 5", n); if (n) Textes(L"Nacre UI", false);
}

// ── Couleurs de sélection des apps classiques ──
static void Couleurs(bool on) {
    auto g = Du(L"Couleurs"); const wchar_t* K = L"Control Panel\\Colors"; const int q[] = { COLOR_HIGHLIGHT, COLOR_HOTLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_MENUHILIGHT }; const wchar_t* n[] = { L"Hilight", L"HotTrackingColor", L"HilightText", L"MenuHilight" }; COLORREF c[4];
    if (on) { T.Charger(); Coul b = Entre(Entre(T.acc[1], T.acc[0], .15f), C(0), T.clair ? .18f : .30f); auto ref = [](Coul k) { return RGB((BYTE)(k.r * 255), (BYTE)(k.g * 255), (BYTE)(k.b * 255)); }; c[0] = c[3] = ref(b); c[1] = ref(Entre(b, C(0), .2f)); c[2] = RGB(18, 19, 26); for (int i = 0; i < 4; i++) g.Mettre(K, n[i], Format(L"%d %d %d", GetRValue(c[i]), GetGValue(c[i]), GetBValue(c[i]))); }
    else { if (!g.La()) return; g.Rendre(); for (int i = 0; i < 4; i++) { int r = 0, v = 0, b = 0; swscanf_s(RegLire(HKEY_CURRENT_USER, K, n[i], i == 2 ? L"255 255 255" : L"0 120 215").c_str(), L"%d %d %d", &r, &v, &b); c[i] = RGB(r, v, b); } } SetSysColors(4, q, c);
}

// ── Sons : des notes de verre, calculées ici ──
struct Note { double t, f, v, d; };
static std::string Onde(std::initializer_list<Note> l, double duree) {
    const int H = 44100; int n = (int)(duree * H); vector<double> x(n * 2); int k = 0; for (auto& o : l) { double pan = .5 + .18 * (k++ % 2 ? 1 : -1); int a = (int)(o.t * H); for (int i = a; i < n; i++) { double t = (double)(i - a) / H, at = 1 - exp(-t * 260), s = 0; struct { double m, v, d; } p[] = { { 1, 1, 1 }, { 2.001, .30, .6 }, { 3.01, .10, .35 }, { 5.43, .055, .16 }, { .5, .18, 1.2 } }; for (auto& q : p) s += q.v * sin(6.283185307 * o.f * q.m * t) * exp(-t / (o.d * q.d)); s *= at * o.v; x[i * 2] += s * (1 - pan); x[i * 2 + 1] += s * pan; } }
    int e = (int)(.043 * H); for (int i = n - 1; i >= e; i--) for (int c = 0; c < 2; c++) x[i * 2 + c] += .16 * x[(i - e) * 2 + 1 - c]; double m = 1e-9; for (auto v : x) m = std::max(m, fabs(v)); int f = H / 20; for (int i = 0; i < f; i++) for (int c = 0; c < 2; c++) x[(n - 1 - i) * 2 + c] *= (double)i / f;
    std::string w(44 + n * 4, 0); auto u4 = [&](int p, unsigned v) { memcpy(&w[p], &v, 4); }; memcpy(&w[0], "RIFF", 4); u4(4, 36 + n * 4); memcpy(&w[8], "WAVEfmt ", 8); u4(16, 16); u4(20, 0x00020001); u4(24, H); u4(28, H * 4); u4(32, 0x00100004); memcpy(&w[36], "data", 4); u4(40, n * 4); auto p = (short*)&w[44]; for (int i = 0; i < n * 2; i++) p[i] = (short)(x[i] / m * .24 * 32767); return w;
}
static void Sons(bool on) {
    auto g = Du(L"Sons"); if (!on) { g.Rendre(); return; } wstring d = Donnees() + L"\\sons"; CreateDirectoryW(d.c_str(), nullptr); const wchar_t* K = L"AppEvents\\Schemes\\Apps\\.Default\\";
    struct { const wchar_t* f; std::string o; const wchar_t* e; } s[] = {
        { L"info", Onde({ { 0, 784, 1, .30 }, { .085, 1174.7, .8, .38 } }, 1.1), L".Default SystemAsterisk SystemNotification MessageNudge" }, { L"avis", Onde({ { 0, 880, .8, .26 }, { .08, 1108.7, .8, .28 }, { .16, 1318.5, .8, .42 } }, 1.3), L"Notification.Default Notification.IM Notification.SMS Notification.Mail Notification.Reminder MailBeep FaxBeep Notification.Proximity ProximityConnection" },
        { L"attention", Onde({ { 0, 659.3, 1, .26 }, { .11, 523.3, 1, .40 } }, 1.1), L"SystemExclamation LowBatteryAlarm" }, { L"erreur", Onde({ { 0, 349.2, 1, .28 }, { .012, 370, .5, .20 }, { .13, 293.7, .9, .42 } }, 1.1), L"SystemHand CriticalBatteryAlarm" },
        { L"branche", Onde({ { 0, 587.3, .9, .18 }, { .075, 880, 1, .30 } }, .8), L"DeviceConnect" }, { L"retire", Onde({ { 0, 880, .9, .18 }, { .075, 587.3, 1, .30 } }, .8), L"DeviceDisconnect" }, { L"echec", Onde({ { 0, 440, 1, .16 }, { .1, 415.3, 1, .28 } }, .8), L"DeviceFail" }, { L"accord", Onde({ { 0, 392, .7, .5 }, { .03, 587.3, .7, .5 }, { .06, 987.8, .6, .6 } }, 1.5), L"WindowsUAC WindowsUnlock WindowsLogon" } };
    for (auto& x : s) { wstring f = d + L"\\" + x.f + L".wav"; EcrireFichier(f, x.o); for (auto& e : Couper(x.e, L' ')) g.Mettre(K + e + L"\\.Current", L"", f); } g.Mettre(L"AppEvents\\Schemes\\Names\\Nacre", L"", L"Nacre"); g.Mettre(L"AppEvents\\Schemes", L"", L"Nacre");
}

// ── Icônes : les nôtres, écrites en .ico ──
static void PeindrePc(Toile& g, float n) { float u = n / 48; g.Plein(Boite(18 * u, 35 * u, 12 * u, 6 * u), 1 * u, C(0x8A93AB)); g.Plein(Boite(13 * u, 39.5f * u, 22 * u, 3.5f * u), 1.7f * u, C(0xA9B1C6)); Rf q = Boite(4 * u, 6 * u, 40 * u, 29 * u); g.Plein(q, 6 * u, C(0x232733)); g.Contour(q, 6 * u, C(0xE8ECFF, .2f), std::max(1.f, .8f * u)); g.Nacre(Boite(7 * u, 9 * u, 34 * u, 23 * u), 3.6f * u); if (n >= 32) g.Symbole(24 * u, 20.5f * u, 12 * u, .55f); }
static void PeindreCorbeille(Toile& g, float n, bool pleine) {
    float u = n / 48; if (pleine) { g.Plein(Boite(15 * u, 7 * u, 12 * u, 14 * u), 2 * u, C(0xFFFFFF)); g.Plein(Boite(23 * u, 5 * u, 11 * u, 15 * u), 2 * u, C(0xDDE2F2)); } Rf q = Boite(9 * u, 15 * u, 30 * u, 29 * u); g.Plein(q, 7 * u, C(0x232733, .93f)); Coul a = T.acc[0], b = T.acc[1]; if (pleine) g.Nacre(Boite(9 * u, 22 * u, 30 * u, 22 * u), 7 * u, .95f); (void)a; (void)b; g.NacreContour(q, 7 * u, 1, std::max(1.f, 1.6f * u)); g.Nacre(Boite(6 * u, 12.5f * u, 36 * u, 5.5f * u), 2.7f * u); if (n >= 24) for (int i = 0; i < 3; i++) g.Plein(Boite((16.2f + i * 7) * u, 25 * u, 1.8f * u, 12 * u), .9f * u, pleine ? C(0x12131A, .5f) : C(0xE8ECFF, .35f));
}
static void Ico(const wstring& f, const std::function<void(Toile&, float)>& dessin, bool petit = false) {
    vector<std::pair<int, std::string>> v; for (int n : { 16, 20, 24, 32, 40, 48, 64, 96, 128, 256 }) {
        HDC dc = CreateCompatibleDC(nullptr); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), n, -n, 1, 32 }; void* p; HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0); HGDIOBJ o = SelectObject(dc, b); auto rt = RenduBrut(); RECT r{ 0, 0, n, n }; rt->BindDC(dc, &r); rt->BeginDraw(); rt->SetTransform(D2D1::Matrix3x2F::Identity()); rt->Clear(C(0, 0)); Toile g{ rt }; dessin(g, (float)n); rt->EndDraw(); GdiFlush(); auto px = (uint32_t*)p; std::string s;
        if (n == 256) { wstring t = f + L".tmp"; EcrirePng(t, px, n, n, n * 4); s = LireFichier(t); DeleteFileW(t.c_str()); } else { int m = (n + 31) / 32 * 4; BITMAPINFOHEADER h{ sizeof h, n, n * 2, 1, 32, 0, (DWORD)(n * n * 4 + m * n) }; s.assign((char*)&h, sizeof h); std::string masque(m * n, 0); for (int y = n - 1; y >= 0; y--) for (int x = 0; x < n; x++) { uint32_t c = px[y * n + x], a = c >> 24; if (a && a < 255) { uint32_t q = a << 24; for (int k = 0; k < 24; k += 8) q |= std::min(255u, ((c >> k) & 255) * 255 / a) << k; c = q; } if (a < 128) masque[(n - 1 - y) * m + x / 8] |= (char)(128 >> (x % 8)); s.append((char*)&c, 4); } s += masque; }
        SelectObject(dc, o); DeleteObject(b); DeleteDC(dc); v.push_back({ n, s }); }
    (void)petit; std::string o; WORD t[3] = { 0, 1, (WORD)v.size() }; o.append((char*)t, 6); DWORD p = 6 + 16 * (DWORD)v.size(); for (auto& x : v) { BYTE e[16] = { (BYTE)x.first, (BYTE)x.first, 0, 0, 1, 0, 32, 0 }; DWORD l = (DWORD)x.second.size(); memcpy(e + 8, &l, 4); memcpy(e + 12, &p, 4); p += l; o.append((char*)e, 16); } for (auto& x : v) o += x.second; EcrireFichier(f, o);
}
static wstring Icones_(const wstring& d) {         // d fini par « \ »
    SHCreateDirectoryExW(nullptr, d.c_str(), nullptr); bool c = T.clair; T.clair = false; auto boite = [](float n) { return Rf{ 0, 0, n, n }; }; Ico(d + L"dossier.ico", [=](Toile& g, float n) { g.Dossier(boite(n)); }); struct { const wchar_t* f; const char* e; } em[] = { { L"bureau", "ecran" }, { L"telechargements", "maj" }, { L"documents", "document" }, { L"images", "image" }, { L"musique", "musique" }, { L"videos", "video" }, { L"compte", "maison" } };
    for (auto& x : em) { const char* e = x.e; Ico(d + x.f + L".ico", [=](Toile& g, float n) { g.Dossier(boite(n), e); }); } Ico(d + L"disque.ico", [=](Toile& g, float n) { g.Disque(boite(n)); }); Ico(d + L"fichier.ico", [=](Toile& g, float n) { g.Feuille(boite(n), L""); }); Ico(d + L"pc.ico", PeindrePc); Ico(d + L"corbeille.ico", [](Toile& g, float n) { PeindreCorbeille(g, n, false); }); Ico(d + L"corbeille-pleine.ico", [](Toile& g, float n) { PeindreCorbeille(g, n, true); });
    Ico(d + L"raccourci.ico", [](Toile& g, float n) { float t = std::max(8.f, n * .34f); Rf q = Boite(0, n - t, t, t); g.Plein(q, t * .34f, C(0x12131A, .88f)); g.Icone("lien", t / 2, n - t / 2, t * .72f, C(0xFFFFFF), 2.6f); }); T.clair = c; return d;
}
static void Rafraichir() { SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSHNOWAIT, nullptr, nullptr); wchar_t w[MAX_PATH]; GetSystemDirectoryW(w, MAX_PATH); wstring l = wstring(w) + L"\\ie4uinit.exe -show"; STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) { WaitForSingleObject(p.hProcess, 8000); CloseHandle(p.hProcess); CloseHandle(p.hThread); } }
static void Emblemes(bool on) {
    auto g = Du(L"Icones"); if (!on) { if (g.La()) { g.Rendre(); Rafraichir(); } return; } wstring d = Icones_(Donnees() + L"\\emblemes\\"); auto de = [&](const wstring& c, const wchar_t* f, const wchar_t* n = L"") { g.Mettre(c, n, d + f + L".ico,0"); };
    for (wstring b : { L"Software\\Classes\\CLSID\\", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\CLSID\\" }) { de(b + L"{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\DefaultIcon", L"pc"); wstring c = b + L"{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"; SHQUERYRBINFO q{ sizeof q }; SHQueryRecycleBinW(nullptr, &q); de(c, q.i64NumItems ? L"corbeille-pleine" : L"corbeille"); de(c, L"corbeille", L"empty"); de(c, L"corbeille-pleine", L"full"); de(b + L"{59031a47-3f72-44a7-89c5-5595fe6b30ee}\\DefaultIcon", L"compte"); }
    for (auto k : { L"Folder", L"Directory" }) de(wstring(L"Software\\Classes\\") + k + L"\\DefaultIcon", L"dossier"); de(L"Software\\Classes\\Drive\\DefaultIcon", L"disque");
    // le disque de Windows a son icône à part : il faut la dire lettre par lettre
    for (wchar_t l = L'A'; l <= L'Z'; l++) { wchar_t q[] = { l, L':', L'\\', 0 }; if (GetDriveTypeW(q) == DRIVE_FIXED) de(wstring(L"Software\\Classes\\Applications\\Explorer.exe\\Drives\\") + l + L"\\DefaultIcon", L"disque"); } Rafraichir();
}

// ── Écran de verrouillage : le fond de Nacre, sans les suggestions de Windows ──
using namespace winrt::Windows::System::UserProfile;
static bool VerrouMettre(const wstring& f) { try { auto s = winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(f).get(); LockScreen::SetImageFileAsync(s).get(); return true; } catch (winrt::hresult_error const& e) { Journal(L"verrouillage : %s", e.message().c_str()); } catch (...) {} return false; }
static void VerrouFaire(bool on) {
    auto g = Du(L"Verrou"); const wchar_t *K = CLE_NACRE L"\\Habits", *P = L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager"; if (!on) { wstring av = RegLire(HKEY_CURRENT_USER, K, L"VerrouAvant"); if (av.size() > 2 && av[1] == L':' && Existe(av)) VerrouMettre(av); RegEffacer(HKEY_CURRENT_USER, K, L"VerrouAvant"); g.Rendre(); return; }
    if (RegLire(HKEY_CURRENT_USER, K, L"VerrouAvant").empty()) { wstring av = L"-"; try { if (auto u = LockScreen::OriginalImageFile()) { PWSTR z = nullptr; if (SUCCEEDED(PathCreateFromUrlAlloc(u.AbsoluteUri().c_str(), &z, 0)) && z) av = z; CoTaskMemFree(z); } } catch (...) {} RegEcrire(HKEY_CURRENT_USER, K, L"VerrouAvant", av); }
    wstring s = R.fond; if (s == L"windows") return; if (FondEtendu(s)) s = s.substr(7); if (s.rfind(L"nacre:", 0) == 0) { int w = std::clamp(GetSystemMetrics(SM_CXSCREEN), 1280, 3840), h = std::clamp(GetSystemMetrics(SM_CYSCREEN), 720, 2160); vector<uint32_t> px((size_t)w * h); FondNacre(s.substr(6), w, h, px.data()); s = Donnees() + Format(L"\\verrou-%s-%dx%d.png", s.substr(6).c_str(), w, h); if (!Existe(s)) EcrirePng(s, px.data(), w, h, w * 4); }
    if (Existe(s) && VerrouMettre(s)) for (auto n : { L"RotatingLockScreenEnabled", L"RotatingLockScreenOverlayEnabled", L"SubscribedContent-338387Enabled" }) g.Mettre(P, n, 0);
}

static void Verrou(bool on) { std::thread([on] { try { winrt::init_apartment(); VerrouFaire(on); winrt::uninit_apartment(); } catch (...) {} }).join(); }   // attente interdite dans le fil principal

int HabitsPoser() {
    if (g_essai) return 0; HANDLE un = CreateMutexW(nullptr, FALSE, L"Nacre.Habits"); WaitForSingleObject(un, 60000); R.Lire(); T.Charger(); const wchar_t* K = CLE_NACRE L"\\Habits"; auto suivre = [&](const wchar_t* n, bool on, const wstring& etat, void (*f)(bool)) { wstring v = on ? etat : L"non", a = RegLire(HKEY_CURRENT_USER, K, n, L"non"); if (a == v) return; f(on); RegEcrire(HKEY_CURRENT_USER, K, n, v); Journal(L"habits : %s %s", n, on ? L"posé" : L"rendu"); };
    if (R.police && RegLire(HKEY_CURRENT_USER, K, L"police", L"non") != L"non") for (auto f : FACES) AddFontResourceExW((DosPolices() + L"\\NacreUI-" + f + L".ttf").c_str(), 0, nullptr);
    suivre(L"police", R.police, L"1", Police); suivre(L"couleurs", R.cadres, R.theme + L"/" + R.accent, Couleurs); suivre(L"sons", R.sons, L"1", Sons); suivre(L"icones", R.emblemes, L"1/" + R.accent, Emblemes); suivre(L"verrou", R.verrou, R.fond, Verrou); ReleaseMutex(un); return 0;
}
int HabitsRendre() { if (g_essai) return 0; HANDLE un = CreateMutexW(nullptr, FALSE, L"Nacre.Habits"); WaitForSingleObject(un, 60000); Police(false); Couleurs(false); Sons(false); Emblemes(false); Verrou(false); RegDeleteTreeW(HKEY_CURRENT_USER, CLE_NACRE L"\\Habits"); Journal(L"habits : tout est rendu"); ReleaseMutex(un); return 0; }

// ── Tout l'ordinateur ──
static const wchar_t *FONTS = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", *EXPL = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\";
static wstring DosFonts() { wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); return wstring(w) + L"\\Fonts\\"; }
static Garde Coeur() { return { HKEY_LOCAL_MACHINE, CLE_COEUR L"\\Avant" }; }
bool CoeurLa() { return RegNombre(HKEY_LOCAL_MACHINE, CLE_COEUR, L"Pose") != 0; }
static uint64_t Demarre_() { FILETIME f; GetSystemTimeAsFileTime(&f); return (((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000) - GetTickCount64() / 1000; }
bool CoeurAttend() { wstring q = RegLire(HKEY_LOCAL_MACHINE, CLE_COEUR, L"Quand"); return !q.empty() && _wcstoui64(q.c_str(), nullptr, 10) > Demarre_(); }
static void Dater() { FILETIME f; GetSystemTimeAsFileTime(&f); RegEcrire(HKEY_LOCAL_MACHINE, CLE_COEUR, L"Quand", std::to_wstring(((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000)); }
int CoeurPoser() {
    auto g = Coeur(); auto v = Polices(); if (v.size() != 5) return 2; wstring d = DosFonts(); const wchar_t* n[] = { L"Segoe UI Light (TrueType)", L"Segoe UI Semilight (TrueType)", L"Segoe UI (TrueType)", L"Segoe UI Semibold (TrueType)", L"Segoe UI Bold (TrueType)" }; int ok = 0;
    for (int i = 0; i < 5; i++) { std::string p = v[i]; Rebaptiser(p); wstring f = wstring(L"nacre-") + Bas(FACES[i]) + L".ttf"; if (LireFichier(d + f) != p && !EcrireFichier(d + f, p)) { Journal(L"coeur : %s non écrite (%u)", f.c_str(), GetLastError()); continue; } if (g.Mettre(FONTS, n[i], f)) ok++; } if (ok < 5) { g.Rendre(); return 3; }
    // sans fichier à elles, les italiques sont penchées par Windows à partir des nôtres ; la variable laisse la place à la normale
    for (auto x : { L"Segoe UI Italic (TrueType)", L"Segoe UI Bold Italic (TrueType)", L"Segoe UI Light Italic (TrueType)", L"Segoe UI Semibold Italic (TrueType)", L"Segoe UI Semilight Italic (TrueType)", L"Segoe UI Variable (TrueType)" }) if (!RegLire(HKEY_LOCAL_MACHINE, FONTS, x).empty()) g.Mettre(FONTS, x, L"");
    wstring c = Env(L"ProgramData") + L"\\Nacre\\"; Icones_(c); struct { const wchar_t *n, *f; } si[] = { { L"0", L"fichier" }, { L"3", L"dossier" }, { L"4", L"dossier" }, { L"7", L"disque" }, { L"8", L"disque" }, { L"9", L"disque" }, { L"15", L"pc" }, { L"29", L"raccourci" }, { L"31", L"corbeille" }, { L"32", L"corbeille-pleine" } }; for (auto& x : si) g.Mettre(wstring(EXPL) + L"Shell Icons", x.n, c + x.f + L".ico,0"); g.Mettre(wstring(EXPL) + L"DriveIcons\\" + d[0] + L"\\DefaultIcon", L"", c + L"disque.ico,0");
    struct { const wchar_t *id, *f; } fd[] = { { L"{B4BFCC3A-DB2C-424C-B029-7FE99A87C641}", L"bureau" }, { L"{374DE290-123F-4565-9164-39C4925E467B}", L"telechargements" }, { L"{7d83ee9b-2244-4e70-b1f5-5393042af1e4}", L"telechargements" }, { L"{FDD39AD0-238F-46AF-ADB4-6C85480369C7}", L"documents" }, { L"{f42ee2d3-909f-4907-8871-4c22fc0bf756}", L"documents" }, { L"{33E28130-4E1E-4676-835A-98395C3BC3BB}", L"images" }, { L"{0ddd015d-b06c-45d5-8c4c-f59713854639}", L"images" }, { L"{4BD8D571-6D19-48D3-BE97-422220080E43}", L"musique" }, { L"{a0c69a99-21c8-4671-8703-7934162fcf1d}", L"musique" }, { L"{18989B1D-99B5-455B-841C-AB7C74E4DDFC}", L"videos" }, { L"{35286a68-3c57-41a1-bbb1-0eae73d76c95}", L"videos" }, { L"{5E6C858F-0E22-4760-9AFE-EA3317B67173}", L"compte" } };
    for (auto& x : fd) { wstring k = wstring(EXPL) + L"FolderDescriptions\\" + x.id; HKEY h; if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, k.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h)) continue; RegCloseKey(h); g.Mettre(k, L"Icon", c + x.f + L".ico,0", REG_EXPAND_SZ); }
    g.Mettre(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI\\BootAnimation", L"DisableStartupSound", 1); RegEcrire(HKEY_LOCAL_MACHINE, CLE_COEUR, L"Pose", 1); Dater(); Rafraichir(); Journal(L"coeur : posé"); return 0;
}
int CoeurRendre() { Coeur().Rendre(); RegEcrire(HKEY_LOCAL_MACHINE, CLE_COEUR, L"Pose", (DWORD)0); Dater(); for (auto f : FACES) { wstring c = DosFonts() + L"nacre-" + Bas(f) + L".ttf"; if (!DeleteFileW(c.c_str())) MoveFileExW(c.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT); } Rafraichir(); Journal(L"coeur : rendu"); return 0; }
bool CoeurDemander(bool poser, HWND h) { if (g_essai) return false; wstring e = MonExe(); SHELLEXECUTEINFOW s{ sizeof s }; s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI; s.hwnd = h; s.lpVerb = L"runas"; s.lpFile = e.c_str(); s.lpParameters = poser ? L"--coeur poser" : L"--coeur rendre"; if (!ShellExecuteExW(&s) || !s.hProcess) return false; WaitForSingleObject(s.hProcess, 60000); DWORD c = 1; GetExitCodeProcess(s.hProcess, &c); CloseHandle(s.hProcess); return c == 0; }

void PhotosHabits(const wstring& d) {              // une planche des icônes, et les sons à côté
    struct P_ : Surface { void Peindre(Toile& g) override { g.Plein({ 0, 0, L(), Ha() }, 0, T.fond); const char* e[] = { nullptr, "ecran", "maj", "document", "image", "musique", "video", "maison" }; for (int i = 0; i < 13; i++) for (int j = 0; j < 3; j++) { float n = j == 0 ? 96.f : j == 1 ? 32.f : 16.f, x = 14 + (i % 7) * 116.f + (j == 0 ? 0 : j == 1 ? 30 : 74), y = 14 + (i / 7) * 160.f + (j == 0 ? 0 : 108); D2D1_MATRIX_3X2_F m; g.rt->GetTransform(&m); g.rt->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * m); if (i < 8) g.Dossier({ 0, 0, n, n }, e[i]); else if (i == 8) g.Disque({ 0, 0, n, n }); else if (i == 9) g.Feuille({ 0, 0, n, n }, L""); else if (i == 10) PeindrePc(g, n); else PeindreCorbeille(g, n, i == 12); g.rt->SetTransform(m); } } } p; p.Placer(0, 0, 830, 330); p.Photo(d + L"\\emblemes.png");
    Icones_(d + L"\\ico\\"); auto v = Polices(); for (size_t i = 0; i < v.size(); i++) { Rebaptiser(v[i]); EcrireFichier(d + Format(L"\\police-%d.ttf", (int)i), v[i]); }
}
