// Tâches courtes, chacune dans son propre processus : le shell de Windows et ses extensions ne restent jamais en mémoire.
#include "habits.h"
#include "fonds.h"
#include "applis.h"
#include "pochettes.h"
#include "interface.h"
#include "dialogue.h"
#include "pose.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <powrprof.h>
#include <atomic>
void Fil(); int FenetreFichiers(const wstring&, const wstring&); int Reprendre(HWND);

static vector<wstring> ListeDe(const wstring& f, bool effacer) { vector<wstring> v; for (auto& l : Couper(Utf16(LireFichier(f)), L'\n')) { while (!l.empty() && l.back() == L'\r') l.pop_back(); if (!l.empty()) v.push_back(l); } if (effacer) DeleteFileW(f.c_str()); return v; }

// ── Catalogue : toutes les apps du menu Démarrer, y compris celles du Store ──
static int Catalogue() {
    ComPtr<IShellItem> d; ComPtr<IEnumShellItems> e; if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&d))) || FAILED(d->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&e)))) { Journal(L"catalogue : dossier des apps illisible"); return 1; }
    struct A { wstring n, id, x; }; vector<A> v; ComPtr<IShellItem> i;
    while (e->Next(1, &i, nullptr) == S_OK) {
        ComPtr<IShellItem2> j; i.As(&j); PWSTR p = nullptr; A a; if (SUCCEEDED(i->GetDisplayName(SIGDN_NORMALDISPLAY, &p))) a.n = p; CoTaskMemFree(p); p = nullptr; if (SUCCEEDED(i->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p))) a.id = p; CoTaskMemFree(p); p = nullptr;
        if (j && SUCCEEDED(j->GetString(PKEY_Link_TargetParsingPath, &p)) && p) a.x = Bas(p); CoTaskMemFree(p); i.Reset();
        wstring b = SansAccent(a.n + L" " + a.x); if (a.n.empty() || a.id.empty()) continue; bool non = false; for (auto m : { L"uninstall", L"desinstall", L"readme", L"lisez", L"release notes", L".chm", L".txt", L".url", L".htm", L"documentation" }) if (b.find(m) != wstring::npos) non = true; if (a.id.rfind(L"http", 0) == 0) non = true; if (!non) v.push_back(a);
    }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE | LINGUISTIC_IGNOREDIACRITIC, a.n.c_str(), -1, b.n.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN; }); wstring s; for (auto& a : v) s += a.n + L"\t" + a.id + L"\t" + a.x + L"\n";
    std::string u = Utf8(s); if (u != LireFichier(Donnees() + L"\\catalogue.txt")) EcrireFichier(Donnees() + L"\\catalogue.txt", u); Journal(L"catalogue : %d apps", (int)v.size()); return 0;
}

// ── Icônes ──
static bool UneIcone(const wstring& s) {
    constexpr int N = 64; wstring p = s.rfind(L"app:fichier:", 0) == 0 ? s.substr(12) : s.rfind(L"app:", 0) == 0 ? L"shell:AppsFolder\\" + s.substr(4) : s.rfind(L"::", 0) == 0 ? L"shell:" + s : s; ComPtr<IShellItemImageFactory> f; HBITMAP b = nullptr;
    if (FAILED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&f)))) return false; if (FAILED(f->GetImage({ N, N }, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &b)) && FAILED(f->GetImage({ N, N }, SIIGBF_ICONONLY, &b))) return false;
    BITMAP bm; GetObjectW(b, sizeof bm, &bm); int w = bm.bmWidth, h = abs(bm.bmHeight); vector<uint32_t> px(w * h); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; HDC dc = GetDC(nullptr); GetDIBits(dc, b, 0, h, px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, dc); DeleteObject(b);
    // les vieilles icônes arrivent sans transparence ; les icônes du Store ont une grande marge vide : on recadre
    bool al = false; for (auto x : px) if (x >> 24) { al = true; break; } if (!al) for (auto& x : px) x |= 0xFF000000;
    // une couleur plus forte que sa transparence : l'image n'est pas prémultipliée, on la convertit (sinon bords crantés)
    bool brut = false; for (auto x : px) { uint32_t t = x >> 24; if (((x >> 16) & 255) > t + 2 || ((x >> 8) & 255) > t + 2 || (x & 255) > t + 2) { brut = true; break; } }
    if (brut) for (auto& x : px) { uint32_t t = x >> 24; x = (t << 24) | ((((x >> 16) & 255) * t / 255) << 16) | ((((x >> 8) & 255) * t / 255) << 8) | ((x & 255) * t / 255); }
    int x0 = w, y0 = h, x1 = -1, y1 = -1; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if ((px[y * w + x] >> 24) > 12) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } if (x1 < 0) return false;
    int c = std::max(x1 - x0, y1 - y0) + 1; if (c > w * .92f || c < w * .2f) c = std::max(w, h); double cx = c == std::max(w, h) ? w / 2. : (x0 + x1 + 1) / 2., cy = c == std::max(w, h) ? h / 2. : (y0 + y1 + 1) / 2., ox = cx - c / 2., oy = cy - c / 2., k = (double)c / N; std::string o(4 + N * N * 4, 0); *(int*)o.data() = N; auto d = (uint32_t*)(o.data() + 4);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { double q[4]{}, t = 0; int n = std::max(1, (int)ceil(k)); for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { double sx = ox + (x + (i + .5) / n) * k - .5, sy = oy + (y + (j + .5) / n) * k - .5; int a = (int)floor(sx), e = (int)floor(sy); for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++) { double g = (u ? sx - a : 1 - sx + a) * (v ? sy - e : 1 - sy + e); t += g; int X = a + u, Y = e + v; if (X < 0 || Y < 0 || X >= w || Y >= h) continue; uint32_t z = px[Y * w + X]; for (int c2 = 0; c2 < 4; c2++) q[c2] += g * ((z >> (8 * c2)) & 255); } } uint32_t r = 0; for (int c2 = 0; c2 < 4; c2++) r |= (uint32_t)std::clamp(q[c2] / t + .5, 0., 255.) << (8 * c2); d[y * N + x] = r; }
    return EcrireFichier(Donnees() + Format(L"\\icones\\%016llx.bgra", Empreinte(Bas(s))), o);
}

// ── Fonds de nacre : de longs plis souples éclairés de biais, dont la couleur suit la pente comme sur un coquillage ──
static float Hash(int x, int y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777215.f; }
static float Bruit(float x, float y) {
    int i = (int)floorf(x), j = (int)floorf(y); float u = x - i, v = y - j;
    u = u * u * u * (u * (u * 6 - 15) + 10); v = v * v * v * (v * (v * 6 - 15) + 10);
    float a = Hash(i, j), b = Hash(i + 1, j), c = Hash(i, j + 1), d = Hash(i + 1, j + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
static float Plis(float x, float y) {
    float a = x * .82f + y * .57f, b = y * .82f - x * .57f;
    float w = Bruit(a * .75f + 3.1f, b * 1.1f + 9.2f) - .5f, z = Bruit(a * 1.3f + 11.7f + w, b * 1.5f + 4.4f) - .5f;
    float t = b * 2.1f + w * 2.5f + z * .8f;
    return .50f * sinf(t * 1.55f + a * .5f) + .27f * sinf(t * 3.3f + a * .9f + w * 3) + .115f * sinf(t * 6.7f - a * 1.3f + z * 5) + .035f * sinf(t * 14.f + a * 2.2f + w * 8);
}
struct Teinte { const wchar_t* n; unsigned fond, c[4]; float force, eclat; };
static const Teinte TEINTES[] = {
    { L"abysse", 0x04060B, { 0x1D2C5E, 0x5B4C9E, 0x2A7F86, 0xD39AB8 }, .80f, .55f }, { L"perle", 0xD9D4D9, { 0xFBD9E4, 0xD5DCFF, 0xCDF5EA, 0xFFF3DD }, 1.f, .30f },
    { L"aurore", 0x12081A, { 0x7F2C66, 0xD8607A, 0x5B3FA0, 0xFFB47A }, .85f, .5f }, { L"lagon", 0x020E12, { 0x0B4C5A, 0x1FA399, 0x2C62AE, 0xA6F2D8 }, .82f, .5f },
    { L"encre", 0x060709, { 0x1A1D24, 0x2C3039, 0x20242C, 0x7A8294 }, .85f, .4f }, { L"braise", 0x0C0505, { 0x55160F, 0xBD4720, 0x6B1A3E, 0xFFB86B }, .82f, .5f } };
void FondNacre(const wstring& nom, int w, int h, uint32_t* px) {
    const Teinte* t = &TEINTES[0]; for (auto& x : TEINTES) if (nom == x.n) t = &x;
    bool clair = nom == L"perle"; std::atomic<int> lig{ 0 }; vector<std::thread> th; float base[3], co[4][3];
    auto C3 = [](unsigned c, float* o) { o[0] = ((c >> 16) & 255) / 255.f; o[1] = ((c >> 8) & 255) / 255.f; o[2] = (c & 255) / 255.f; };
    C3(t->fond, base); for (int i = 0; i < 4; i++) C3(t->c[i], co[i]);
    auto f = [&] {
        for (int y; (y = lig++) < h;) for (int x = 0; x < w; x++) {
            float u = (x - w * .5f) / h * 1.05f + 4, v = (float)y / h * 1.05f + 2, e = .004f;
            float z = Plis(u, v), gx = (Plis(u + e, v) - z) / e, gy = (Plis(u, v + e) - z) / e;
            float n = 1 / sqrtf(1 + .16f * (gx * gx + gy * gy)), nx = -gx * .4f * n, ny = -gy * .4f * n;
            float dif = std::clamp(nx * -.45f + ny * -.62f + n * .64f, 0.f, 1.f), sp = powf(std::clamp(nx * -.30f + ny * -.42f + n * .86f, 0.f, 1.f), 26);
            float p = fmodf(z * .95f + nx * 1.1f + ny * .5f + u * .55f + 21, 4.f); int i = (int)p; float q = p - i; q = q * q * (3 - 2 * q);
            float vig = 1 - .5f * powf(std::min(1.f, hypotf((x - w * .5f) / w, (y - h * .5f) / h) * 1.3f), 2.4f), gr = (Hash(x, y) - .5f) / 150;
            uint32_t o = 0xFF000000;
            for (int k = 0; k < 3; k++) {
                float c = co[i][k] + (co[(i + 1) & 3][k] - co[i][k]) * q, r;
                if (clair) r = c * (.74f + .30f * dif) + sp * .10f; else r = base[k] + c * t->force * (dif * dif * 1.15f + .04f) * vig + (c * .7f + .3f) * sp * t->eclat * .30f * vig;
                o |= (uint32_t)(std::clamp(r + gr, 0.f, 1.f) * 255 + .5f) << (16 - 8 * k);
            }
            px[y * w + x] = o;
        }
    };
    int n = std::clamp((int)std::thread::hardware_concurrency() / 2, 1, 8);
    for (int i = 0; i < n; i++) th.emplace_back([&] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); f(); });
    for (auto& x : th) x.join();
}
// Les fonds préparés pèsent 8 Mo par écran : on garde les douze derniers
static void Menage(const wstring& dos) {
    vector<std::pair<ULONGLONG, wstring>> v; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((dos + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return; FILETIME n; GetSystemTimeAsFileTime(&n); auto t = [](FILETIME f) { return (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; };
    do { wstring f = d.cFileName; if (f.size() > 9 && f.substr(f.size() - 9) == L".bgra.tmp") { if (t(n) - t(d.ftLastWriteTime) > 6000000000ull) DeleteFileW((dos + L"\\" + f).c_str()); } else if (f.size() > 5 && f.substr(f.size() - 5) == L".bgra") v.push_back({ t(d.ftLastWriteTime), f }); } while (FindNextFileW(h, &d)); FindClose(h);
    std::sort(v.rbegin(), v.rend()); for (size_t i = 12; i < v.size(); i++) DeleteFileW((dos + L"\\" + v[i].second).c_str());
}
static int Fond(const wstring& c, int w, int h, const wstring& sortie, int ex = 0, int ey = 0, int tw = 0, int th = 0) {
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return 1; std::string o((size_t)w * h * 4, 0); auto px = (uint32_t*)o.data(); wstring f = c;
    if (c == L"windows") { wchar_t b[MAX_PATH] = L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, b, 0); f = b; }
    bool eten = c.rfind(L"etendu:", 0) == 0 && tw > 0 && th > 0; if (eten) f = c.substr(7); else { ex = ey = 0; tw = w; th = h; } bool ok = false; if (c.rfind(L"nacre:", 0) != 0) {
        ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> fr; ComPtr<IWICBitmapScaler> s; ComPtr<IWICBitmapClipper> cl; ComPtr<IWICFormatConverter> k; UINT iw, ih;
        if (!f.empty() && SUCCEEDED(g_wic->CreateDecoderFromFilename(f.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr))) { fr->GetSize(&iw, &ih); double e = std::max((double)tw / iw, (double)th / ih); UINT nw = std::max((UINT)tw, (UINT)(iw * e + .5)), nh = std::max((UINT)th, (UINT)(ih * e + .5)); WICRect r{ (int)(nw - tw) / 2 + ex, (int)(nh - th) / 2 + ey, w, h }; g_wic->CreateBitmapScaler(&s); g_wic->CreateBitmapClipper(&cl); g_wic->CreateFormatConverter(&k); ok = SUCCEEDED(s->Initialize(fr.Get(), nw, nh, WICBitmapInterpolationModeFant)) && SUCCEEDED(cl->Initialize(s.Get(), &r)) && SUCCEEDED(k->Initialize(cl.Get(), GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) && SUCCEEDED(k->CopyPixels(nullptr, w * 4, (UINT)o.size(), (BYTE*)px)); }
    }
    if (!ok) FondNacre(c.rfind(L"nacre:", 0) == 0 ? c.substr(6) : L"abysse", w, h, px); ok = EcrireFichier(sortie, o); Menage(DossierDe(sortie)); return ok ? 0 : 1;
}

// ── Menu complet d'un fichier ──
static int Ouvre(const wstring& cible, const wstring& args, const wchar_t* verbe = nullptr);
static ComPtr<IContextMenu2> g_m2; static ComPtr<IContextMenu3> g_m3;
static LRESULT CALLBACK ProcMenu(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITMENUPOPUP || m == WM_DRAWITEM || m == WM_MEASUREITEM || m == WM_MENUCHAR) { LRESULT r = 0; if (g_m3 && SUCCEEDED(g_m3->HandleMenuMsg2(m, w, l, &r))) return r; if (g_m2 && SUCCEEDED(g_m2->HandleMenuMsg(m, w, l))) return m == WM_INITMENUPOPUP ? 0 : TRUE; } return DefWindowProcW(h, m, w, l); }
static HWND Hote() { WNDCLASSW c{}; c.lpfnWndProc = ProcMenu; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Outil"; RegisterClassW(&c); return CreateWindowExW(WS_EX_TOOLWINDOW, L"Nacre.Outil", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); }
static void Sombre() { if (R.theme == L"perle") return; HMODULE u = LoadLibraryW(L"uxtheme.dll"); if (auto f = (int(WINAPI*)(int))GetProcAddress(u, MAKEINTRESOURCEA(135))) f(2); if (auto g = (void(WINAPI*)())GetProcAddress(u, MAKEINTRESOURCEA(136))) g(); }
static ComPtr<IContextMenu> MenuDe(const vector<wstring>& v, HWND h) {
    ComPtr<IContextMenu> m; vector<PIDLIST_ABSOLUTE> p; for (auto& f : v) { PIDLIST_ABSOLUTE i = nullptr; if (SUCCEEDED(SHParseDisplayName(f.c_str(), nullptr, &i, 0, nullptr))) p.push_back(i); } if (p.empty()) return m; ComPtr<IShellItemArray> a;
    if (SUCCEEDED(SHCreateShellItemArrayFromIDLists((UINT)p.size(), (PCIDLIST_ABSOLUTE*)p.data(), &a))) a->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&m)); (void)h; for (auto i : p) ILFree(i); return m;
}
// Le menu que Windows et les apps composent, lu puis redessiné par Nacre
static ComPtr<IContextMenu> g_m1; static bool Verbe(IContextMenu* m, int id, wchar_t* b) { __try { return SUCCEEDED(m->GetCommandString(id - 1, GCS_VERBW, nullptr, (LPSTR)b, 63)); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static vector<Entree> LireMenu(HMENU k, int* choix) {
    vector<Entree> v; int n = GetMenuItemCount(k); for (int i = 0; i < n; i++) {
        wchar_t t[512] = L""; MENUITEMINFOW m{ sizeof m }; m.fMask = MIIM_STRING | MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_BITMAP; m.dwTypeData = t; m.cch = 511; if (!GetMenuItemInfoW(k, i, TRUE, &m)) continue;
        if (m.fType & MFT_SEPARATOR) { if (!v.empty() && !v.back().texte.empty()) v.push_back({ nullptr, L"", {} }); continue; } wstring s; for (wchar_t* p = t; *p && *p != L'\t'; p++) if (*p != L'&' || p[1] == L'&') { s += *p; if (*p == L'&') p++; } if (s.empty()) continue;
        wchar_t vb[64] = L""; if (g_m1 && !m.hSubMenu && m.wID > 0 && m.wID < 0x7000) Verbe(g_m1.Get(), m.wID, vb); bool non = false; for (auto x : { L"pintostartscreen", L"startpin", L"startunpin", L"taskbarpin", L"taskbarunpin", L"pintohome", L"openfilelocation", L"opencontaining" }) if (!_wcsicmp(vb, x)) non = true; if (non) continue; bool ote = !_wcsicmp(vb, L"uninstall");   // sans objet ici, ou fait par Nacre
        Entree e{ nullptr, s, {} }; e.rouge = ote; e.gris = m.fState & (MFS_DISABLED | MFS_GRAYED); e.coche = m.fState & MFS_CHECKED; int id = (int)m.wID; e.action = [choix, id] { *choix = id; };
        if ((uintptr_t)m.hbmpItem > 12) { vector<uint32_t> px; int w, h; if (PixelsDe(m.hbmpItem, px, w, h)) e.img = BitmapDe(px.data(), w, h); }
        if (HMENU q = m.hSubMenu) e.sous = [q, i, choix] { LRESULT r; if (g_m3) g_m3->HandleMenuMsg2(WM_INITMENUPOPUP, (WPARAM)q, i, &r); else if (g_m2) g_m2->HandleMenuMsg(WM_INITMENUPOPUP, (WPARAM)q, i); return LireMenu(q, choix); }; v.push_back(std::move(e));
    } while (!v.empty() && v.back().texte.empty()) v.pop_back(); return v;
}
// ── Emplacement et raccourcis ──
static wstring IdDe(const wstring& c) { return Bas(c).rfind(L"shell:appsfolder\\", 0) == 0 ? c.substr(17) : L""; }
static bool Lnk(const wstring& c) { return c.size() > 4 && Bas(c.substr(c.size() - 4)) == L".lnk"; }
static wstring DansDemarrer(const wstring& d, const wstring& nom, int fond = 0) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); wstring r; if (h == INVALID_HANDLE_VALUE) return r; do { wstring n = f.cFileName; if (n[0] == L'.') continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (fond < 4) r = DansDemarrer(d + L"\\" + n, nom, fond + 1); } else { size_t p = n.rfind(L'.'); if (p != wstring::npos && !_wcsicmp(n.substr(0, p).c_str(), nom.c_str())) r = d + L"\\" + n; } } while (r.empty() && FindNextFileW(h, &f)); FindClose(h); return r; }
static wstring Emplacement(const wstring& c) {      // le vrai fichier derrière une icône, vide s'il n'y en a pas
    wstring id = IdDe(c); if (id.empty() && Lnk(c)) { ComPtr<IShellLinkW> l; ComPtr<IPersistFile> p; wchar_t z[MAX_PATH] = L""; id = AppDuRaccourci(c); if (id.empty()) return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) && SUCCEEDED(l.As(&p)) && SUCCEEDED(p->Load(c.c_str(), STGM_READ)) && l->GetPath(z, MAX_PATH, nullptr, 0) == S_OK && *z && Existe(z) ? wstring(z) : c; }
    if (id.empty()) return c[0] == L':' || !Existe(c) ? L"" : c; if (EstPaquet(id)) { wstring p = CheminPaquet(id); return Existe(p) ? p : L""; }
    ComPtr<IShellItem2> i; PWSTR p = nullptr; wstring r, n; if (FAILED(SHCreateItemFromParsingName((L"shell:AppsFolder\\" + id).c_str(), nullptr, IID_PPV_ARGS(&i)))) return L""; if (SUCCEEDED(i->GetString(PKEY_Link_TargetParsingPath, &p)) && p) r = p; CoTaskMemFree(p); p = nullptr; if (!r.empty() && Existe(r)) return r;
    if (SUCCEEDED(i->GetDisplayName(SIGDN_NORMALDISPLAY, &p)) && p) n = p; CoTaskMemFree(p); for (auto k : { FOLDERID_Programs, FOLDERID_CommonPrograms }) { p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(k, 0, nullptr, &p))) r = DansDemarrer(p, n); CoTaskMemFree(p); if (!r.empty() && Existe(r)) return r; } return L"";
}
static int Montrer_(const wstring& f) { if (f.empty()) return 1; if (R.fichiers) { Fil(); return FenetreFichiers(DossierDe(f), f); } PIDLIST_ABSOLUTE p = ILCreateFromPathW(f.c_str()); HRESULT h = p ? SHOpenFolderAndSelectItems(p, 0, nullptr, 0) : E_FAIL; ILFree(p); return FAILED(h); }
static wstring Bureau_() { PWSTR p = nullptr; wstring d; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &p))) d = p; CoTaskMemFree(p); return d; }
static int Raccourci(const wstring& c) {
    PIDLIST_ABSOLUTE i = nullptr; PWSTR p = nullptr; wstring n, d = Bureau_(); if (d.empty() || FAILED(SHParseDisplayName(c.c_str(), nullptr, &i, 0, nullptr))) return 1; if (SUCCEEDED(SHGetNameFromIDList(i, SIGDN_NORMALDISPLAY, &p))) n = p; CoTaskMemFree(p); if (IdDe(c).empty()) { n = NomDe(c); size_t k = n.rfind(L'.'); if (k != wstring::npos && k && !(GetFileAttributesW(c.c_str()) & FILE_ATTRIBUTE_DIRECTORY)) n.resize(k); }
    for (auto& x : n) if (wcschr(L"\\/:*?\"<>|", x)) x = L'-'; wstring f = d + L"\\" + n + L".lnk"; for (int k = 2; Existe(f) && k < 99; k++) f = d + L"\\" + n + Format(L" (%d).lnk", k);
    if (Lnk(c)) { ILFree(i); return !CopyFileW(c.c_str(), f.c_str(), TRUE); } ComPtr<IShellLinkW> l; ComPtr<IPersistFile> q; HRESULT h = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (SUCCEEDED(h)) h = l->SetIDList(i); if (SUCCEEDED(h)) h = l.As(&q); if (SUCCEEDED(h)) h = q->Save(f.c_str(), TRUE); ILFree(i); Journal(L"raccourci %s : 0x%08x", n.c_str(), h); return FAILED(h);
}
static void Dire(const wstring& s) { if (HWND n = FindWindowW(L"Nacre.Noyau", g_essai ? L"essai" : L"Nacre")) { COPYDATASTRUCT d{ 0x4E43, (DWORD)((s.size() + 1) * 2), (void*)s.c_str() }; DWORD_PTR r; AllowSetForegroundWindow(ASFW_ANY); SendMessageTimeoutW(n, WM_COPYDATA, 0, (LPARAM)&d, SMTO_ABORTIFHUNG, 2000, &r); } }
static int Menu(const vector<wstring>& v, int x, int y, HWND retour, const wstring& suite) {
    Sombre(); Fil(); HWND h = Hote(); auto m = MenuDe(v, h); if (!m) return 1; g_m1 = m; m.As(&g_m2); m.As(&g_m3); HMENU k = CreatePopupMenu(); m->QueryContextMenu(k, 0, 1, 0x7000, CMF_NORMAL | CMF_EXPLORE | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0)); int c = 0; auto e = LireMenu(k, &c); if (IdDe(v[0]).size()) { if (e.size() > 1 && e[e.size() - 2].texte.empty()) e.resize(e.size() - 2); auto d = std::stable_partition(e.begin(), e.end(), [](const Entree& a) { return !a.rouge; }); if (d != e.begin() && d != e.end()) e.insert(d, Entree{ nullptr, L"", {} }); } int defaut = (int)GetMenuDefaultItem(k, FALSE, 0);
    if (v.size() == 1) {                          // la part de Nacre, juste après « Ouvrir »
        wstring id = IdDe(v[0]), em = Emplacement(v[0]); vector<Entree> n; if (retour && Existe(v[0]) && (GetFileAttributesW(v[0].c_str()) & FILE_ATTRIBUTE_DIRECTORY)) { n.push_back({ "plus", L"Nouvel onglet", [&c] { c = 0x7122; } }); n.push_back({ "epingle", L"Épingler ou détacher du côté", [&c] { c = 0x7123; } }); } else if (!em.empty() && (!retour || em != v[0])) n.push_back({ "dossier", L"Emplacement du fichier", [&c] { c = 0x7110; } }); if (!id.empty()) n.push_back({ "lien", L"Créer un raccourci sur le bureau", [&c] { c = 0x7111; } });
        if (!suite.empty() && suite[0] == L'm') n.push_back({ "epingle", suite == L"m1" ? L"Détacher" : L"Épingler", [&c] { c = 0x7112; } }); if (suite.rfind(L"d:", 0) == 0) n.push_back({ "sortie", L"Sortir du dossier", [&c] { c = 0x7113; } });
        size_t o = 0; while (o < e.size() && !e[o].texte.empty()) o++; if (o > 4) o = std::min<size_t>(e.size(), 1); e.insert(e.begin() + o, n.begin(), n.end()); if (o + n.size() < e.size() && !e[o + n.size()].texte.empty()) e.insert(e.begin() + o + n.size(), Entree{ nullptr, L"", {} });
    }
    if (retour) { e.push_back({ nullptr, L"", {} }); size_t p = v[0].rfind(L'.'); wstring t = p == wstring::npos ? L"" : L" " + Bas(v[0].substr(p + 1)) + L" "; if (v.size() == 1 && t.size() > 2 && wcsstr(L" zip 7z rar tar gz ", t.c_str())) e.push_back({ "zip", L"Extraire ici", [&c] { c = 0x7125; } }); e.push_back({ "zip", L"Compresser", [&c] { c = 0x7124; } }); }
    if (x == -32000) { for (auto& i : e) Journal(L"menu : %s", i.texte.c_str()); return (int)e.size(); }      // essais : la liste seulement
    if (v.size() == 1 && v[0][0] != L':' && IdDe(v[0]).empty()) { e.push_back({ nullptr, L"", {} }); e.push_back({ "crayon", L"Renommer", [&c] { c = 0x7100; } }); } else if (v.size() > 1 && !retour) { e.push_back({ nullptr, L"", {} }); e.push_back({ "grille", L"Regrouper", [&c] { c = 0x7101; } }); } if (e.empty()) return 1;
    MenuPetit(x, y, e); auto s = MenuPetitSurface(); MSG g; while ((s->visible || s->phase) && GetMessageW(&g, nullptr, 0, 0) > 0) { TranslateMessage(&g); DispatchMessageW(&g); }
    wchar_t vb[64] = L""; if (c > 0 && c < 0x7000) m->GetCommandString(c - 1, GCS_VERBW, nullptr, (LPSTR)vb, 64);
    if (c == 0x7110) return Montrer_(Emplacement(v[0])); if (c == 0x7111) return Raccourci(v[0]); if (c == 0x7112) { Dire((suite == L"m1" ? L"detacher\t" : L"epingler\t") + (IdDe(v[0]).empty() ? L"fichier:" + v[0] : IdDe(v[0]))); return 0; } if (c == 0x7113) { Dire(L"sortir\t" + suite.substr(2) + L"\t" + v[0]); return 0; }
    if (c > 0 && c < 0x7000 && (c == defaut || !_wcsicmp(vb, L"open"))) c = retour ? 0x7121 : 0x7120; if (c > 0x7120 && c < 0x7130) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(retour, WM_APP + 53, c - 0x7120, 0); return 0; }
    if (c == 0x7120) { for (auto& f : v) if (v.size() > 1) Ouvrir(f); if (v.size() == 1) return Ouvre(v[0], L""); return 0; } if (!_wcsicmp(vb, L"uninstall")) return Ouvre(L"ms-settings:appsfeatures", L"");
    if (!_wcsicmp(vb, L"openas") && v.size() == 1) return FenetreAvec(v[0]);
    if (c == 0x7101) { if (HWND b = FindWindowW(L"Nacre.Bureau", g_essai ? L"essai" : L"Nacre")) PostMessageW(b, WM_APP + 6, 0, 0); return 0; }
    if ((c == 0x7100 || !_wcsicmp(vb, L"rename")) && suite.rfind(L"d:", 0) == 0) { Dire(L"renommer\t" + suite.substr(2) + L"\t" + v[0]); }
    else if (c == 0x7100 || !_wcsicmp(vb, L"rename")) { HWND b = retour ? retour : FindWindowW(L"Nacre.Bureau", g_essai ? L"essai" : L"Nacre"); if (b) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(b, WM_APP + 5, 0, 0); } }
    else if (!_wcsicmp(vb, L"properties") && v.size() == 1 && Existe(v[0])) return Proprietes(v[0]); else if (!_wcsicmp(vb, L"delete")) return Operation(2, v, L""); else if (!_wcsicmp(vb, L"cut") || !_wcsicmp(vb, L"copy")) CopierFichiers(v, !_wcsicmp(vb, L"cut"));
    else if (c > 0) { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); CMINVOKECOMMANDINFOEX i{ sizeof i }; i.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE | CMIC_MASK_NOASYNC; i.hwnd = h; i.lpVerb = MAKEINTRESOURCEA(c - 1); i.lpVerbW = MAKEINTRESOURCEW(c - 1); i.nShow = SW_SHOWNORMAL; i.ptInvoke = { x, y }; m->InvokeCommand((CMINVOKECOMMANDINFO*)&i); // certaines extensions ouvrent leurs fenêtres dans ce processus : on les attend
        ULONGLONG t = GetTickCount64(); for (;;) { while (PeekMessageW(&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&g); DispatchMessageW(&g); } bool la = false; struct Q { HWND h; bool* l; } q{ h, &la }; EnumWindows([](HWND w, LPARAM l) -> BOOL { DWORD p; GetWindowThreadProcessId(w, &p); auto q = (Q*)l; if (p == GetCurrentProcessId() && w != q->h && IsWindowVisible(w)) *q->l = true; return TRUE; }, (LPARAM)&q); if (!la && GetTickCount64() - t > 4000) break; if (la) t = GetTickCount64(); MsgWaitForMultipleObjects(0, nullptr, FALSE, 200, QS_ALLINPUT); } }
    DestroyWindow(h); return 0;
}
static int Coller() { bool dep; auto v = FichiersCopies(dep); PWSTR p = nullptr; if (v.empty() || FAILED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &p))) return 1; wstring d = p; CoTaskMemFree(p); return Operation(dep ? 1 : 0, v, d); }

// ── Capture d'écran ──
static struct { HDC net, sombre; int x, y, w, h; POINT a, b; bool tire; } K;
static void Garder(RECT r) {
    int w = r.right - r.left, h = r.bottom - r.top; if (w < 4 || h < 4) return; HDC s = GetDC(nullptr), d = CreateCompatibleDC(s); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* px; HBITMAP b = CreateDIBSection(d, &bi, DIB_RGB_COLORS, &px, nullptr, 0); SelectObject(d, b); BitBlt(d, 0, 0, w, h, K.net, r.left, r.top, SRCCOPY); GdiFlush(); for (int i = 0; i < w * h; i++) ((uint32_t*)px)[i] |= 0xFF000000;
    PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Screenshots, KF_FLAG_CREATE, nullptr, &p))) { SYSTEMTIME t; GetLocalTime(&t); EcrirePng(wstring(p) + Format(L"\\Capture %04d-%02d-%02d %02d-%02d-%02d.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond), px, w, h, w * 4); } CoTaskMemFree(p);
    HBITMAP c = CreateCompatibleBitmap(s, w, h); HDC e = CreateCompatibleDC(s); HGDIOBJ o = SelectObject(e, c); BitBlt(e, 0, 0, w, h, d, 0, 0, SRCCOPY); SelectObject(e, o); for (int i = 0; i < 10 && !OpenClipboard(nullptr); i++) Sleep(30); EmptyClipboard(); SetClipboardData(CF_BITMAP, c); CloseClipboard();
}
static int Capture() {
    HANDLE un = CreateMutexW(nullptr, TRUE, L"Nacre.Capture"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0; (void)un; K.x = GetSystemMetrics(SM_XVIRTUALSCREEN); K.y = GetSystemMetrics(SM_YVIRTUALSCREEN); K.w = GetSystemMetrics(SM_CXVIRTUALSCREEN); K.h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HDC s = GetDC(nullptr); auto toile = [&] { HDC d = CreateCompatibleDC(s); SelectObject(d, CreateCompatibleBitmap(s, K.w, K.h)); return d; }; K.net = toile(); K.sombre = toile(); BitBlt(K.net, 0, 0, K.w, K.h, s, K.x, K.y, SRCCOPY | CAPTUREBLT); HDC n = CreateCompatibleDC(s); SelectObject(n, CreateCompatibleBitmap(s, 1, 1)); BitBlt(K.sombre, 0, 0, K.w, K.h, K.net, 0, 0, SRCCOPY); AlphaBlend(K.sombre, 0, 0, K.w, K.h, n, 0, 0, 1, 1, { AC_SRC_OVER, 0, 115, 0 });
    WNDCLASSW c{}; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Capture"; c.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        auto zone = [] { return RECT{ std::min(K.a.x, K.b.x), std::min(K.a.y, K.b.y), std::max(K.a.x, K.b.x), std::max(K.a.y, K.b.y) }; };
        switch (m) { case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT q = p.rcPaint, z = zone(), x; BitBlt(d, q.left, q.top, q.right - q.left, q.bottom - q.top, K.sombre, q.left, q.top, SRCCOPY); if (K.tire) { if (IntersectRect(&x, &z, &q)) BitBlt(d, x.left, x.top, x.right - x.left, x.bottom - x.top, K.net, x.left, x.top, SRCCOPY); HBRUSH b = CreateSolidBrush(RGB(0xB7, 0xBE, 0xFF)); FrameRect(d, &z, b); DeleteObject(b); } EndPaint(h, &p); return 0; }
        case WM_LBUTTONDOWN: K.a = K.b = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; K.tire = true; SetCapture(h); return 0; case WM_MOUSEMOVE: if (K.tire) { RECT a = zone(); K.b = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; RECT b = zone(), u; UnionRect(&u, &a, &b); InflateRect(&u, 2, 2); InvalidateRect(h, &u, FALSE); } return 0;
        case WM_LBUTTONUP: { ReleaseCapture(); RECT z = zone(); ShowWindow(h, SW_HIDE); if (z.right - z.left < 5) { POINT p{ K.a.x + K.x, K.a.y + K.y }; z = MoniteurDe(p).r; OffsetRect(&z, -K.x, -K.y); } Garder(z); PostQuitMessage(0); return 0; } case WM_KEYDOWN: if (w != VK_ESCAPE) return 0; case WM_RBUTTONDOWN: PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); };
    RegisterClassW(&c); HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, K.x, K.y, K.w, K.h, nullptr, nullptr, c.hInstance, nullptr); ShowWindow(h, SW_SHOW); SetForegroundWindow(h); MSG g; while (GetMessageW(&g, nullptr, 0, 0)) DispatchMessageW(&g); return 0;
}

// ── Programmes lancés à l'ouverture de session (l'explorateur s'en chargeait) ──
static bool Actif(HKEY r, const wchar_t* sous, const wchar_t* n) { BYTE b[16]{}; DWORD t = sizeof b; wstring k = wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\") + sous; return RegGetValueW(r, k.c_str(), n, RRF_RT_REG_BINARY, nullptr, b, &t) != ERROR_SUCCESS || !(b[0] & 1); }
static void LancerLigne(const wstring& l) {
    wchar_t b[4096]; ExpandEnvironmentStringsW(l.c_str(), b, 4096); STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; wstring c = b; if (CreateProcessW(nullptr, c.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) { CloseHandle(p.hProcess); CloseHandle(p.hThread); return; }
    wchar_t f[4096]; wcscpy_s(f, b); PathRemoveArgsW(f); PathUnquoteSpacesW(f); ShellExecuteW(nullptr, nullptr, f, PathGetArgsW(b), nullptr, SW_SHOWNORMAL);
}
static int Demarrages_() {
    const wchar_t* run = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"; struct { HKEY r; const wchar_t *c, *a; REGSAM v; } t[] = { { HKEY_LOCAL_MACHINE, run, L"Run", KEY_WOW64_64KEY }, { HKEY_LOCAL_MACHINE, run, L"Run32", KEY_WOW64_32KEY }, { HKEY_CURRENT_USER, run, L"Run", 0 } }; int n = 0;
    for (auto& x : t) { HKEY k; if (RegOpenKeyExW(x.r, x.c, 0, KEY_READ | x.v, &k)) continue; wchar_t nom[512], val[4096]; for (DWORD i = 0;; i++) { DWORD a = 512, b = sizeof val - 2, ty; if (RegEnumValueW(k, i, nom, &a, nullptr, &ty, (BYTE*)val, &b)) break; val[b / 2] = 0; if ((ty != REG_SZ && ty != REG_EXPAND_SZ) || !val[0] || !Actif(x.r, x.a, nom)) continue; if (!_wcsicmp(nom, L"Parure") || !_wcsicmp(nom, L"Nacre")) { Journal(L"démarrage : %s laissé de côté", nom); continue; } LancerLigne(val); n++; Sleep(120); } RegCloseKey(k); }
    HKEY o; if (!RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", 0, KEY_READ | KEY_WRITE, &o)) { vector<std::pair<wstring, wstring>> v; wchar_t nom[512], val[4096]; for (DWORD i = 0;; i++) { DWORD a = 512, b = sizeof val - 2, ty; if (RegEnumValueW(o, i, nom, &a, nullptr, &ty, (BYTE*)val, &b)) break; val[b / 2] = 0; if (ty == REG_SZ || ty == REG_EXPAND_SZ) v.push_back({ nom, val }); } for (auto& x : v) { RegDeleteValueW(o, x.first.c_str()); LancerLigne(x.second); n++; } RegCloseKey(o); }
    for (auto id : { FOLDERID_CommonStartup, FOLDERID_Startup }) { PWSTR p = nullptr; if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p))) continue; wstring d = p; CoTaskMemFree(p); HKEY r = id == FOLDERID_Startup ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do { if (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN) || !Actif(r, L"StartupFolder", f.cFileName)) continue; ShellExecuteW(nullptr, nullptr, (d + L"\\" + f.cFileName).c_str(), nullptr, d.c_str(), SW_SHOWNORMAL); n++; Sleep(120); } while (FindNextFileW(h, &f)); FindClose(h); }
    Journal(L"démarrage : %d programmes lancés", n); return 0;
}
static int Alim(const wstring& q) {
    if (q == L"verrou") return !LockWorkStation(); if (q == L"veille") return !SetSuspendState(FALSE, FALSE, FALSE); if (q == L"session") return !ExitWindowsEx(EWX_LOGOFF, SHTDN_REASON_FLAG_PLANNED); HANDLE t; TOKEN_PRIVILEGES p{ 1 }; if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) { LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &p.Privileges[0].Luid); p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(t, FALSE, &p, 0, nullptr, nullptr); }
    return InitiateShutdownW(nullptr, nullptr, 0, (q == L"redemarrer" ? SHUTDOWN_RESTART : SHUTDOWN_POWEROFF | SHUTDOWN_HYBRID), SHTDN_REASON_FLAG_PLANNED);
}
// Dossiers, Ce PC, corbeille et Paramètres s'ouvrent dans les fenêtres de Nacre. Vrai si c'est fait.
static wstring SansGuillemets(wstring s) { while (!s.empty() && (s.front() == L' ' || s.front() == L'"')) s.erase(0, 1); while (!s.empty() && (s.back() == L' ' || s.back() == L'"')) s.pop_back(); return s; }
static bool ChezNous(const wstring& cible, const wstring& args, int& r) {
    wstring c = SansGuillemets(cible), b = Bas(c), n = Bas(NomDe(c)); bool nacre = g_essai || FindWindowW(L"Nacre.Noyau", L"Nacre");
    if (nacre && b.rfind(L"ms-settings:", 0) == 0) { r = FenetreReglages(c.substr(12)); return true; } if (nacre && b.find(L"windows.immersivecontrolpanel") != wstring::npos) { r = FenetreReglages(L""); return true; }
    if (nacre && R.outils) { if (n == L"taskmgr.exe" || n == L"taskmgr") { r = FenetreTaches(); return true; } if (n == L"calc.exe" || n == L"calc" || b.rfind(L"calculator:", 0) == 0 || b.rfind(L"shell:appsfolder\\microsoft.windowscalculator", 0) == 0) { r = FenetreCalcul(); return true; } }
    if (nacre && n == L"displayswitch.exe") { r = FenetreProjection(); return true; }
    if (!R.fichiers || !nacre) return false; auto va = [&](const wstring& d, const wstring& s = L"") { Fil(); r = FenetreFichiers(d, s); return true; };
    if (n == L"explorer.exe" || n == L"explorer") { wstring a = SansGuillemets(args), k = Bas(a); if (a.empty()) return va(L"pc"); size_t p = k.find(L"/select,"); if (p != wstring::npos) { wstring f = SansGuillemets(a.substr(p + 8)); return Existe(f) ? va(DossierDe(f), f) : false; } for (auto o : { L"/e,", L"/root,", L"/n," }) if (k.rfind(o, 0) == 0) a = SansGuillemets(a.substr(wcslen(o))); int x; if (a.empty()) return va(L"pc"); return ChezNous(a, L"", x) ? (r = x, true) : false; }
    if (b.find(L"microsoft.windows.explorer") != wstring::npos || b == L"shell:mycomputerfolder" || b.find(L"::{20d04fe0") != wstring::npos) return va(L"pc"); if (b == L"shell:recyclebinfolder" || b.find(L"::{645ff040") != wstring::npos) return va(L"corbeille");
    if (b.rfind(L"shell:", 0) == 0 && b.find(L'\\') == wstring::npos) { PIDLIST_ABSOLUTE i = nullptr; wchar_t p[MAX_PATH]; bool ok = SUCCEEDED(SHParseDisplayName(c.c_str(), nullptr, &i, 0, nullptr)) && SHGetPathFromIDListW(i, p); ILFree(i); return ok ? va(p) : false; }
    if (b.rfind(L"file:///", 0) == 0) { wchar_t p[2048]; DWORD t = 2048; if (SUCCEEDED(PathCreateFromUrlW(c.c_str(), p, &t, 0))) c = p; }
    if (c.size() > 1 && (c[1] == L':' || c.rfind(L"\\\\", 0) == 0) && (GetFileAttributesW(c.c_str()) & (FILE_ATTRIBUTE_DIRECTORY | 0x80000000)) == FILE_ATTRIBUTE_DIRECTORY) return va(c); return false;
}
// Les photos reviennent à Nacre quand personne d'autre que Windows ne les réclame
static bool ImageAnous(const wstring& id, const wstring& f) { wstring i = Bas(id); if (EstPaquet(id)) return i.find(L"microsoft.windows.photos") == 0 || i.find(L"microsoft.paint") == 0; size_t p = f.rfind(L'.'); wchar_t e[MAX_PATH] = L""; DWORD n = MAX_PATH; if (FAILED(AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_EXECUTABLE, f.c_str() + p, nullptr, e, &n)) || !e[0]) return true; wstring q = Bas(NomDe(e)); return q == L"mspaint.exe" || q == L"rundll32.exe" || q == L"photoviewer.dll" || q == L"openwith.exe" || q == L"iexplore.exe"; }
static int Ouvre(const wstring& cible, const wstring& args, const wchar_t* verbe) {
    int r = 0; if (!verbe && ChezNous(cible, args, r)) return r; wstring a = args, c = cible;
    if (wstring i = c.rfind(L"shell:AppsFolder\\", 0) == 0 ? c.substr(17) : L""; !verbe && EstPaquet(i)) { if (SUCCEEDED(LancerPaquet(i, a))) return 0; Fil(); auto p = AppParId(i); if (Question(nullptr, "appli", (p ? p->nom : i.substr(0, i.find(L'_'))) + L" ne s'ouvre pas", L"", { L"Réessayer", L"Fermer" }) == 0) return Ouvre(cible, args); return 1; }
    if (Bas(c).rfind(L"http", 0) != 0 && c.find(L':') != wstring::npos && c.find(L':') > 1 && c.find(L'\\') == wstring::npos) ApplisPretes(12000);   // ms-windows-store:, spotify: et les autres : Windows peut choisir une app du Store
    if (!verbe && a.empty() && c.size() > 4 && Bas(c.substr(c.size() - 4)) == L".lnk") if (wstring i = AppDuRaccourci(c); EstPaquet(i)) return Ouvre(L"shell:AppsFolder\\" + i, L"");
    wstring f = c; if (!verbe && a.empty() && Existe(c)) { wstring i = AppDuFichier(f); if (R.outils && EstImage(f) && ImageAnous(i, f)) if (int z = FenetreImage(f); z != -2) return z; if (EstPaquet(i) && SUCCEEDED(LancerPaquet(i, L"", f))) return 0; }      // une vidéo peut s'ouvrir avec une app du Store
    SHELLEXECUTEINFOW s{ sizeof s }; s.fMask = SEE_MASK_FLAG_LOG_USAGE | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI; s.lpVerb = verbe; s.lpFile = c.c_str(); s.lpParameters = a.empty() ? nullptr : a.c_str(); s.nShow = SW_SHOWNORMAL; wstring d = Env(L"USERPROFILE"); if (c.size() < 3 || c[1] != L':') s.lpDirectory = d.c_str(); if (ShellExecuteExW(&s)) return 0;
    DWORD e = GetLastError(); Journal(L"ouverture refusée (%u) : %s", e, c.c_str()); if (e == ERROR_CANCELLED && (verbe || Existe(c))) return 1; if (e == ERROR_NO_ASSOCIATION && Existe(c)) return FenetreAvec(c); Fil(); wstring n = NomDe(c); return Question(nullptr, "info", (n.empty() ? c : n) + (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? L" est introuvable" : L" ne s'ouvre pas"), L"", { L"Réessayer", L"Fermer" }) == 0 ? Ouvre(cible, args, verbe) : 1; }

// -1 : ce n'est pas une tâche d'outil
int OutilPrincipal(const vector<wstring>& a) {
    if (a.empty()) return -1; auto& q = a[0]; auto arg = [&](size_t i) { return i < a.size() ? a[i] : wstring(); }; AllowSetForegroundWindow(ASFW_ANY);
    if (q == L"--catalogue") return Catalogue(); if (q == L"--icones") { SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); for (auto& s : ListeDe(arg(1), true)) UneIcone(s); return 0; }
    if (q == L"--fond") return Fond(arg(1), _wtoi(arg(2).c_str()), _wtoi(arg(3).c_str()), arg(4), _wtoi(arg(5).c_str()), _wtoi(arg(6).c_str()), _wtoi(arg(7).c_str()), _wtoi(arg(8).c_str())); if (q == L"--ouvrir") { wstring s; for (size_t i = 3; i < a.size(); i++) if (a[i] != L"--essai") s += (s.empty() ? L"" : L" ") + a[i]; return Ouvre(arg(1), arg(2) == L"--args" ? s : L""); }
    if (q == L"--admin") return Ouvre(arg(1), L"", L"runas"); if (q == L"--executer") { wstring l = GetCommandLineW(); size_t p = l.find(L"--executer "); l = l.substr(p + 11); size_t e = l.rfind(L" --essai"); if (e != wstring::npos) l.resize(e); wchar_t b[2048]; wcsncpy_s(b, l.c_str(), _TRUNCATE); if (Existe(l)) return Ouvre(l, L""); wstring r = PathGetArgsW(b); PathRemoveArgsW(b); PathUnquoteSpacesW(b); return Ouvre(b, r); }
    if (q == L"--fichiers") { Fil(); return FenetreFichiers(arg(1), arg(2)); } if (q == L"--reprendre") return Reprendre((HWND)_wcstoui64(arg(1).c_str(), nullptr, 10)); if (q == L"--proprietes") return Proprietes(arg(1));
    if (q == L"--effacer") return Operation(3, ListeDe(arg(1), true), L""); if (q == L"--extraire") return Operation(4, { arg(1) }, arg(2)); if (q == L"--compresser") return Operation(5, ListeDe(arg(1), true), arg(2));
    if (q == L"--genres") {                       // le genre de chaque icône du bureau : il faut suivre les raccourcis
        wstring s; for (auto& f : ListeDe(arg(1), true)) { DWORD t = GetFileAttributesW(f.c_str()); if (t == INVALID_FILE_ATTRIBUTES || (t & FILE_ATTRIBUTE_DIRECTORY)) continue; wstring c = f, n = NomDe(f), b = Bas(n); if (b.size() > 4 && b.substr(b.size() - 4) == L".lnk") { n.resize(n.size() - 4); ComPtr<IShellLinkW> l; ComPtr<IPersistFile> p; wchar_t z[MAX_PATH] = L""; if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) && SUCCEEDED(l.As(&p)) && SUCCEEDED(p->Load(f.c_str(), STGM_READ)) && l->GetPath(z, MAX_PATH, nullptr, 0) == S_OK && *z) { DWORD a = GetFileAttributesW(z); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) continue; c = z; } } s += GenreDe(n, c) + L"\t" + f + L"\n"; }
        EcrireFichier(Donnees() + L"\\genres.txt", Utf8(s)); PostMessageW((HWND)_wcstoui64(arg(2).c_str(), nullptr, 10), WM_APP + 7, 0, 0); return 0; }
    if (q == L"--montrer" && R.fichiers) { Fil(); return FenetreFichiers(DossierDe(arg(1)), arg(1)); }
    if (q == L"--montrer") { PIDLIST_ABSOLUTE p = ILCreateFromPathW(arg(1).c_str()); HRESULT h = p ? SHOpenFolderAndSelectItems(p, 0, nullptr, 0) : E_FAIL; if (FAILED(h)) return Ouvre(DossierDe(arg(1)), L""); ILFree(p); return 0; }
    if (q == L"--menu") return Menu(ListeDe(arg(1), true), _wtoi(arg(2).c_str()), _wtoi(arg(3).c_str()), (HWND)_wcstoui64(arg(4).c_str(), nullptr, 10), arg(5)); if (q == L"--emplacement") return Montrer_(Emplacement(arg(1))); if (q == L"--raccourci") return Raccourci(arg(1)); if (q == L"--coller") return Coller(); if (q == L"--copier") { CopierFichiers(ListeDe(arg(1), true), false); return 0; } if (q == L"--jeter-un") return Operation(2, { arg(1) }, L""); if (q == L"--jeter") return Operation(2, ListeDe(arg(1), true), L""); if (q == L"--deposer") return Operation(arg(1) == L"copier" ? 0 : 1, ListeDe(arg(2), true), arg(3));
    if (q == L"--taches") return FenetreTaches(); if (q == L"--calcul") return FenetreCalcul(); if (q == L"--projeter") return FenetreProjection(); if (q == L"--avec") return FenetreAvec(arg(1)); if (q == L"--arreter") return Arreter(arg(1));
    if (q == L"--image") { int r = FenetreImage(arg(1)); return r == -2 ? 1 : r; } if (q == L"--fond-mettre") { wstring f = FondAjouter(arg(1)); if (f.empty()) return 1; R.fond = FondEtendu(R.fond) ? L"etendu:" + f : f; R.fonds.clear(); R.Ecrire(); if (HWND n = FindWindowW(L"Nacre.Noyau", nullptr)) PostMessageW(n, WM_APP + 21, 0, 0); return 0; }
    if (q == L"--habits") return HabitsPoser(); if (q == L"--coeur") return arg(1) == L"rendre" ? CoeurRendre() : arg(1) == L"poser" ? CoeurPoser() : 1;
    if (q == L"--capture") return Capture(); if (q == L"--demarrages") return Demarrages_(); if (q == L"--alim") return Alim(arg(1));
    if (q == L"--apps") { const wchar_t* k = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"; DWORD c = arg(1) == L"claires"; RegEcrire(HKEY_CURRENT_USER, k, L"AppsUseLightTheme", c); RegEcrire(HKEY_CURRENT_USER, k, L"SystemUsesLightTheme", c); DWORD_PTR r; SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 300, &r); return 0; }
    return -1;
}
