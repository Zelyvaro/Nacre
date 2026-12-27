// Tâches courtes, chacune dans son propre processus : le shell de Windows et ses extensions ne restent jamais en mémoire.
#include "dessin.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <powrprof.h>
#include <atomic>

static vector<wstring> ListeDe(const wstring& f, bool effacer) { vector<wstring> v; for (auto& l : Couper(Utf16(LireFichier(f)), L'\n')) if (!l.empty()) v.push_back(l); if (effacer) DeleteFileW(f.c_str()); return v; }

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
    constexpr int N = 64; wstring p = s.rfind(L"app:", 0) == 0 ? L"shell:AppsFolder\\" + s.substr(4) : s.rfind(L"::", 0) == 0 ? L"shell:" + s : s; ComPtr<IShellItemImageFactory> f; HBITMAP b = nullptr;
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
static int Fond(const wstring& c, int w, int h, const wstring& sortie) {
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return 1; std::string o((size_t)w * h * 4, 0); auto px = (uint32_t*)o.data(); wstring f = c;
    if (c == L"windows") { wchar_t b[MAX_PATH] = L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, b, 0); f = b; }
    bool ok = false; if (c.rfind(L"nacre:", 0) != 0) {
        ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> fr; ComPtr<IWICBitmapScaler> s; ComPtr<IWICBitmapClipper> cl; ComPtr<IWICFormatConverter> k; UINT iw, ih;
        if (!f.empty() && SUCCEEDED(g_wic->CreateDecoderFromFilename(f.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr))) { fr->GetSize(&iw, &ih); double e = std::max((double)w / iw, (double)h / ih); UINT nw = std::max((UINT)w, (UINT)(iw * e + .5)), nh = std::max((UINT)h, (UINT)(ih * e + .5)); WICRect r{ (int)(nw - w) / 2, (int)(nh - h) / 2, w, h }; g_wic->CreateBitmapScaler(&s); g_wic->CreateBitmapClipper(&cl); g_wic->CreateFormatConverter(&k); ok = SUCCEEDED(s->Initialize(fr.Get(), nw, nh, WICBitmapInterpolationModeFant)) && SUCCEEDED(cl->Initialize(s.Get(), &r)) && SUCCEEDED(k->Initialize(cl.Get(), GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) && SUCCEEDED(k->CopyPixels(nullptr, w * 4, (UINT)o.size(), (BYTE*)px)); }
    }
    if (!ok) FondNacre(c.rfind(L"nacre:", 0) == 0 ? c.substr(6) : L"abysse", w, h, px); return EcrireFichier(sortie, o) ? 0 : 1;
}

// ── Menu complet d'un fichier ──
static ComPtr<IContextMenu2> g_m2; static ComPtr<IContextMenu3> g_m3;
static LRESULT CALLBACK ProcMenu(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITMENUPOPUP || m == WM_DRAWITEM || m == WM_MEASUREITEM || m == WM_MENUCHAR) { LRESULT r = 0; if (g_m3 && SUCCEEDED(g_m3->HandleMenuMsg2(m, w, l, &r))) return r; if (g_m2 && SUCCEEDED(g_m2->HandleMenuMsg(m, w, l))) return m == WM_INITMENUPOPUP ? 0 : TRUE; } return DefWindowProcW(h, m, w, l); }
static HWND Hote() { WNDCLASSW c{}; c.lpfnWndProc = ProcMenu; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Outil"; RegisterClassW(&c); return CreateWindowExW(WS_EX_TOOLWINDOW, L"Nacre.Outil", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); }
static void Sombre() { if (R.theme == L"perle") return; HMODULE u = LoadLibraryW(L"uxtheme.dll"); if (auto f = (int(WINAPI*)(int))GetProcAddress(u, MAKEINTRESOURCEA(135))) f(2); if (auto g = (void(WINAPI*)())GetProcAddress(u, MAKEINTRESOURCEA(136))) g(); }
static ComPtr<IContextMenu> MenuDe(const vector<wstring>& v, HWND h) {
    ComPtr<IContextMenu> m; vector<PIDLIST_ABSOLUTE> p; for (auto& f : v) { PIDLIST_ABSOLUTE i = nullptr; if (SUCCEEDED(SHParseDisplayName(f.c_str(), nullptr, &i, 0, nullptr))) p.push_back(i); } if (p.empty()) return m; ComPtr<IShellItemArray> a;
    if (SUCCEEDED(SHCreateShellItemArrayFromIDLists((UINT)p.size(), (PCIDLIST_ABSOLUTE*)p.data(), &a))) a->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&m)); (void)h; for (auto i : p) ILFree(i); return m;
}
static int Menu(const vector<wstring>& v, int x, int y) {
    Sombre(); HWND h = Hote(); auto m = MenuDe(v, h); if (!m) return 1; m.As(&g_m2); m.As(&g_m3); HMENU k = CreatePopupMenu(); m->QueryContextMenu(k, 0, 1, 0x7000, CMF_NORMAL | CMF_EXPLORE | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0));
    if (v.size() == 1 && v[0][0] != L':') { AppendMenuW(k, MF_SEPARATOR, 0, nullptr); AppendMenuW(k, MF_STRING, 0x7100, L"Renommer"); }
    ShowWindow(h, SW_SHOW); SetForegroundWindow(h); int c = TrackPopupMenuEx(k, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, h, nullptr);
    if (c == 0x7100) { if (HWND b = FindWindowW(L"Progman", nullptr)) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(b, WM_APP + 5, 0, 0); } }
    else if (c > 0) { CMINVOKECOMMANDINFOEX i{ sizeof i }; i.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE | CMIC_MASK_NOASYNC; i.hwnd = h; i.lpVerb = MAKEINTRESOURCEA(c - 1); i.lpVerbW = MAKEINTRESOURCEW(c - 1); i.nShow = SW_SHOWNORMAL; i.ptInvoke = { x, y }; m->InvokeCommand((CMINVOKECOMMANDINFO*)&i); // Propriétés et consorts vivent dans ce processus : on attend leurs fenêtres
        ULONGLONG t = GetTickCount64(); for (;;) { MSG g; while (PeekMessageW(&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&g); DispatchMessageW(&g); } bool la = false; struct Q { HWND h; bool* l; } q{ h, &la }; EnumWindows([](HWND w, LPARAM l) -> BOOL { DWORD p; GetWindowThreadProcessId(w, &p); auto q = (Q*)l; if (p == GetCurrentProcessId() && w != q->h && IsWindowVisible(w)) *q->l = true; return TRUE; }, (LPARAM)&q); if (!la && GetTickCount64() - t > 4000) break; if (la) t = GetTickCount64(); MsgWaitForMultipleObjects(0, nullptr, FALSE, 200, QS_ALLINPUT); } }
    DestroyWindow(h); return 0;
}
static int Coller() { HWND h = Hote(); ComPtr<IShellFolder> d; ComPtr<IContextMenu> m; SHGetDesktopFolder(&d); if (FAILED(d->CreateViewObject(h, IID_PPV_ARGS(&m)))) return 1; HMENU k = CreatePopupMenu(); m->QueryContextMenu(k, 0, 1, 0x7000, CMF_NORMAL); CMINVOKECOMMANDINFO i{ sizeof i }; i.hwnd = h; i.fMask = CMIC_MASK_NOASYNC; i.lpVerb = "paste"; i.nShow = SW_SHOWNORMAL; return FAILED(m->InvokeCommand(&i)); }
static int Copier(const vector<wstring>& v) { size_t n = sizeof(DROPFILES) + 2; for (auto& f : v) n += (f.size() + 1) * 2; HGLOBAL g = GlobalAlloc(GHND, n); auto d = (DROPFILES*)GlobalLock(g); d->pFiles = sizeof(DROPFILES); d->fWide = TRUE; auto p = (wchar_t*)(d + 1); for (auto& f : v) { wmemcpy(p, f.c_str(), f.size() + 1); p += f.size() + 1; } GlobalUnlock(g); if (!OpenClipboard(Hote())) return 1; EmptyClipboard(); SetClipboardData(CF_HDROP, g); CloseClipboard(); return 0; }
static int Operer(const vector<wstring>& v, const wstring& dest, int q) {     // 0 copier, 1 déplacer, 2 corbeille
    ComPtr<IFileOperation> o; if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&o)))) return 1; o->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR | (q == 2 ? FOFX_RECYCLEONDELETE : 0)); ComPtr<IShellItem> d; if (q != 2 && FAILED(SHCreateItemFromParsingName(dest.c_str(), nullptr, IID_PPV_ARGS(&d)))) return 1;
    for (auto& f : v) { if (f[0] == L':') continue; ComPtr<IShellItem> i; if (FAILED(SHCreateItemFromParsingName(f.c_str(), nullptr, IID_PPV_ARGS(&i)))) continue; if (q == 2) o->DeleteItem(i.Get(), nullptr); else if (q == 1) { if (_wcsicmp(DossierDe(f).c_str(), dest.c_str())) o->MoveItem(i.Get(), d.Get(), nullptr, nullptr); } else o->CopyItem(i.Get(), d.Get(), nullptr, nullptr); } return FAILED(o->PerformOperations());
}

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
// Les Paramètres de Windows vivent dans l'explorateur : sous Nacre, on ouvre leur équivalent classique.
static wstring Equivalent(const wstring& c, wstring& a) {
    if (c.rfind(L"ms-settings:", 0) != 0 || !FindWindowW(L"Nacre.Noyau", L"Nacre")) return c;
    wstring p = c.substr(12);
    if (p.rfind(L"network", 0) == 0) a = L"ncpa.cpl"; else if (p.rfind(L"sound", 0) == 0) a = L"mmsys.cpl";
    else if (p.rfind(L"display", 0) == 0) { a = L"display.dll,ShowAdapterSettings 0"; return L"rundll32.exe"; }
    return L"control.exe";
}
static int Ouvre(const wstring& cible, const wstring& args, const wchar_t* verbe = nullptr) {
    wstring a = args, c = Equivalent(cible, a); SHELLEXECUTEINFOW s{ sizeof s }; s.fMask = SEE_MASK_FLAG_LOG_USAGE | SEE_MASK_NOASYNC; s.lpVerb = verbe; s.lpFile = c.c_str(); s.lpParameters = a.empty() ? nullptr : a.c_str(); s.nShow = SW_SHOWNORMAL; wstring d = Env(L"USERPROFILE"); if (c.size() < 3 || c[1] != L':') s.lpDirectory = d.c_str(); if (!ShellExecuteExW(&s)) { Journal(L"ouverture refusée (%u) : %s", GetLastError(), c.c_str()); return 1; } return 0; }

// -1 : ce n'est pas une tâche d'outil
int OutilPrincipal(const vector<wstring>& a) {
    if (a.empty()) return -1; auto& q = a[0]; auto arg = [&](size_t i) { return i < a.size() ? a[i] : wstring(); }; AllowSetForegroundWindow(ASFW_ANY);
    if (q == L"--catalogue") return Catalogue(); if (q == L"--icones") { SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); for (auto& s : ListeDe(arg(1), true)) UneIcone(s); return 0; }
    if (q == L"--fond") return Fond(arg(1), _wtoi(arg(2).c_str()), _wtoi(arg(3).c_str()), arg(4)); if (q == L"--ouvrir") { wstring s; for (size_t i = 3; i < a.size(); i++) if (a[i] != L"--essai") s += (s.empty() ? L"" : L" ") + a[i]; return Ouvre(arg(1), arg(2) == L"--args" ? s : L""); }
    if (q == L"--admin") return Ouvre(arg(1), L"", L"runas"); if (q == L"--executer") { wstring l = GetCommandLineW(); size_t p = l.find(L"--executer "); l = l.substr(p + 11); size_t e = l.rfind(L" --essai"); if (e != wstring::npos) l.resize(e); wchar_t b[2048]; wcsncpy_s(b, l.c_str(), _TRUNCATE); if (Existe(l)) return Ouvre(l, L""); wstring r = PathGetArgsW(b); PathRemoveArgsW(b); PathUnquoteSpacesW(b); return Ouvre(b, r); }
    if (q == L"--montrer") { PIDLIST_ABSOLUTE p = ILCreateFromPathW(arg(1).c_str()); HRESULT h = p ? SHOpenFolderAndSelectItems(p, 0, nullptr, 0) : E_FAIL; if (FAILED(h)) return Ouvre(DossierDe(arg(1)), L""); ILFree(p); return 0; }
    if (q == L"--menu") return Menu(ListeDe(arg(1), true), _wtoi(arg(2).c_str()), _wtoi(arg(3).c_str())); if (q == L"--coller") return Coller(); if (q == L"--copier") return Copier(ListeDe(arg(1), true)); if (q == L"--jeter") return Operer(ListeDe(arg(1), true), L"", 2); if (q == L"--deposer") return Operer(ListeDe(arg(2), true), arg(3), arg(1) == L"copier" ? 0 : 1);
    if (q == L"--capture") return Capture(); if (q == L"--demarrages") return Demarrages_(); if (q == L"--alim") return Alim(arg(1));
    if (q == L"--apps") { const wchar_t* k = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"; DWORD c = arg(1) == L"claires"; RegEcrire(HKEY_CURRENT_USER, k, L"AppsUseLightTheme", c); RegEcrire(HKEY_CURRENT_USER, k, L"SystemUsesLightTheme", c); DWORD_PTR r; SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 300, &r); return 0; }
    return -1;
}
