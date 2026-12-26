// Le bureau : fond d'écran (fichier brut projeté en mémoire, donc presque gratuit) et icônes.
#include "interface.h"
#include <shlobj.h>
#include <array>
#include <shlwapi.h>
#include <windowsx.h>

struct Elem { wstring chemin, nom, source; int ecran = 0, col = -1, lig = -1; bool sel = false; };
static HWND g_bureau = nullptr; static vector<Elem> g_el; static vector<Moniteur> g_mon; static RECT g_tout;
struct Fond { HANDLE f = nullptr, map = nullptr; HBITMAP bmp = nullptr; };
static vector<Fond> g_fonds; static HDC g_dcf = nullptr;
static bool g_rect = false, g_presse = false; static POINT g_a, g_b; static int g_vise = -1; static vector<HWND> g_reduites; static IDataObject* g_tire = nullptr;
static constexpr float CL = 96, CH = 104, MARGE = 10;

static vector<wstring> Dossiers() { vector<wstring> v; for (auto id : { FOLDERID_Desktop, FOLDERID_PublicDesktop }) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) v.push_back(p); CoTaskMemFree(p); } return v; }
static RECT Case(const Elem& e) {
    const Moniteur& m = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)]; int x = m.r.left + (int)((MARGE + e.col * CL) * m.ech) - g_tout.left, y = m.r.top + (int)((MARGE + e.lig * CH) * m.ech) - g_tout.top;
    return { x, y, x + (int)(CL * m.ech), y + (int)(CH * m.ech) };
}
static void Grille(int ec, int& c, int& l) { auto& m = g_mon[ec]; c = std::max(1, (int)(((m.r.right - m.r.left) / m.ech - 2 * MARGE) / CL)); l = std::max(1, (int)(((m.r.bottom - m.r.top) / m.ech - 2 * MARGE - R.taille) / CH)); }
static bool Libre(int ec, int c, int l, const Elem* sauf = nullptr) { for (auto& e : g_el) if (&e != sauf && e.ecran == ec && e.col == c && e.lig == l) return false; return true; }
static void Placer(Elem& e) {
    for (int ec = 0; ec < (int)g_mon.size(); ec++) { int c, l; Grille(ec, c, l); for (int x = 0; x < c; x++) for (int y = 0; y < l; y++) if (Libre(ec, x, y, &e)) { e.ecran = ec; e.col = x; e.lig = y; return; } }
    e.ecran = e.col = e.lig = 0;
}
static void Garder() { wstring s; for (auto& e : g_el) s += e.chemin + Format(L"\t%d\t%d\t%d\n", e.ecran, e.col, e.lig); EcrireFichier(Donnees() + L"\\bureau.txt", Utf8(s)); }
void BureauRelire() {
    if (!g_bureau) return; std::map<wstring, std::array<int, 3>> pl; std::map<wstring, bool> sel; for (auto& e : g_el) sel[e.chemin] = e.sel;
    for (auto& l : Couper(Utf16(LireFichier(Donnees() + L"\\bureau.txt")), L'\n')) { auto c = Couper(l, L'\t'); if (c.size() == 4) pl[c[0]] = { _wtoi(c[1].c_str()), _wtoi(c[2].c_str()), _wtoi(c[3].c_str()) }; }
    vector<Elem> v; v.push_back({ L"::{645FF040-5081-101B-9F08-00AA002F954E}", L"Corbeille", L"::{645FF040-5081-101B-9F08-00AA002F954E}" });
    for (auto& d : Dossiers()) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do { if (f.cFileName[0] == L'.' && (!f.cFileName[1] || (f.cFileName[1] == L'.' && !f.cFileName[2])) || (f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
            wstring n = f.cFileName, b = Bas(n), c = d + L"\\" + n; for (auto x : { L".lnk", L".url" }) if (b.size() > 4 && b.substr(b.size() - 4) == x) n.resize(n.size() - 4); v.push_back({ c, n, c }); } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    std::sort(v.begin() + 1, v.end(), [](auto& a, auto& b) { return StrCmpLogicalW(a.nom.c_str(), b.nom.c_str()) < 0; }); g_el.swap(v);
    for (auto& e : g_el) { e.sel = sel[e.chemin]; auto i = pl.find(e.chemin); if (i != pl.end()) { int c, l, ec = i->second[0]; if (ec < (int)g_mon.size() && ec >= 0) { Grille(ec, c, l); if (i->second[1] < c && i->second[2] < l && Libre(ec, i->second[1], i->second[2], &e)) { e.ecran = ec; e.col = i->second[1]; e.lig = i->second[2]; } } } }
    for (auto& e : g_el) if (e.col < 0) Placer(e); Garder(); InvalidateRect(g_bureau, nullptr, FALSE);
}

// ── Fond ──
static wstring CheminFond(int i) { auto& m = g_mon[i]; wstring c = R.fond; if (c == L"windows") { wchar_t b[MAX_PATH] = L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, b, 0); c += b; WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(b, GetFileExInfoStandard, &a); c += Format(L"%u", a.ftLastWriteTime.dwLowDateTime); }
    return Donnees() + Format(L"\\fonds\\%016llx-%dx%d.bgra", Empreinte(c), m.r.right - m.r.left, m.r.bottom - m.r.top); }
static bool Charger(int i) {
    auto& m = g_mon[i]; int w = m.r.right - m.r.left, h = m.r.bottom - m.r.top; Fond& f = g_fonds[i]; if (f.bmp) return true;
    f.f = CreateFileW(CheminFond(i).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f.f == INVALID_HANDLE_VALUE) { f.f = nullptr; return false; }
    LARGE_INTEGER t{}; GetFileSizeEx(f.f, &t); if (t.QuadPart != (LONGLONG)w * h * 4) { CloseHandle(f.f); f.f = nullptr; return false; }
    f.map = CreateFileMappingW(f.f, nullptr, PAGE_READWRITE, 0, 0, nullptr); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* p; if (f.map) f.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &p, f.map, 0); if (!f.bmp) Journal(L"fond : projection refusée (%u)", GetLastError()); return f.bmp != nullptr;
}
static void Fonds() {
    for (auto& f : g_fonds) { if (f.bmp) DeleteObject(f.bmp); if (f.map) CloseHandle(f.map); if (f.f) CloseHandle(f.f); } g_fonds.assign(g_mon.size(), {});
    for (int i = 0; i < (int)g_mon.size(); i++) if (!Charger(i)) { auto& m = g_mon[i]; HANDLE p = Lancer(L"--fond \"" + R.fond + L"\"" + Format(L" %d %d ", m.r.right - m.r.left, m.r.bottom - m.r.top) + L"\"" + CheminFond(i) + L"\"");
        if (p) std::thread([p, i] { WaitForSingleObject(p, 60000); CloseHandle(p); DansInterface([i] { if (i < (int)g_mon.size()) { Charger(i); InvalidateRect(g_bureau, nullptr, FALSE); } }); }).detach(); }
}

// ── Dessin ──
ID2D1DCRenderTarget* RenduBrut();
static void Dessiner(HDC dc, RECT z) {
    int w = z.right - z.left, h = z.bottom - z.top; if (w <= 0 || h <= 0) return; HDC md = CreateCompatibleDC(dc); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* px;
    HBITMAP b = CreateDIBSection(md, &bi, DIB_RGB_COLORS, &px, nullptr, 0); HGDIOBJ v = SelectObject(md, b); if (!g_dcf) g_dcf = CreateCompatibleDC(dc);
    for (size_t i = 0; i < g_mon.size(); i++) { RECT m = g_mon[i].r, x; OffsetRect(&m, -g_tout.left, -g_tout.top); if (!g_fonds[i].bmp || !IntersectRect(&x, &m, &z)) continue; HGDIOBJ o = SelectObject(g_dcf, g_fonds[i].bmp); BitBlt(md, x.left - z.left, x.top - z.top, x.right - x.left, x.bottom - x.top, g_dcf, x.left - m.left, x.top - m.top, SRCCOPY); SelectObject(g_dcf, o); }
    auto rt = RenduBrut(); RECT r{ 0, 0, w, h }; rt->BindDC(md, &r); rt->BeginDraw(); rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); Toile g{ rt };
    if (R.icones) for (int i = 0; i < (int)g_el.size(); i++) {
        auto& e = g_el[i]; RECT c = Case(e), x; if (!IntersectRect(&x, &c, &z)) continue; float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech; rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation((float)(c.left - z.left), (float)(c.top - z.top)));
        if (e.sel) { g.Plein({ 3, 2, CL - 3, CH - 4 }, 14, C(0xFFFFFF, .16f)); g.Contour({ 3, 2, CL - 3, CH - 4 }, 14, C(0xFFFFFF, .22f)); } else if (i == g_vise) g.Plein({ 3, 2, CL - 3, CH - 4 }, 14, C(0xFFFFFF, .09f));
        if (auto bm = IconeDe(e.source)) g.Image(bm, Boite(CL / 2 - 23, 11, 46, 46)); else g.Icone("appli", CL / 2, 34, 34, C(0xFFFFFF, .5f));
        for (auto o : { 1.f, 2.f }) g.Texte(e.nom, { 6, 61 + o, CL - 6, CH - 8 + o }, 12, 500, C(0, .45f), Centre, true); g.Texte(e.nom, { 6, 61, CL - 6, CH - 8 }, 12, 500, C(0xFFFFFF), Centre, true);
    }
    if (g_rect) { rt->SetTransform(D2D1::Matrix3x2F::Identity()); Rf q{ (float)std::min(g_a.x, g_b.x) - z.left, (float)std::min(g_a.y, g_b.y) - z.top, (float)std::max(g_a.x, g_b.x) - z.left, (float)std::max(g_a.y, g_b.y) - z.top }; g.Plein(q, 8, C(0xFFFFFF, .10f)); g.NacreContour(q, 8, .9f); }
    rt->EndDraw(); GdiFlush(); BitBlt(dc, z.left, z.top, w, h, md, 0, 0, SRCCOPY); SelectObject(md, v); DeleteObject(b); DeleteDC(md);
}
static int Sous(POINT p) { if (R.icones) for (int i = 0; i < (int)g_el.size(); i++) { RECT c = Case(g_el[i]); InflateRect(&c, -4, -4); if (PtInRect(&c, p)) return i; } return -1; }
static void Redes(int i) { if (i >= 0 && i < (int)g_el.size()) { RECT c = Case(g_el[i]); InvalidateRect(g_bureau, &c, FALSE); } }
static void Deselect() { for (auto& e : g_el) e.sel = false; InvalidateRect(g_bureau, nullptr, FALSE); }
static wstring Liste() { wstring s; for (auto& e : g_el) if (e.sel) s += e.chemin + L"\n"; wstring f = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(f, Utf8(s)); return L"\"" + f + L"\""; }

// ── Glisser-déposer ──
static void Deplacer(POINT p) {
    ScreenToClient(g_bureau, &p); int ec = -1; POINT q{ p.x + g_tout.left, p.y + g_tout.top }; for (int i = 0; i < (int)g_mon.size(); i++) if (PtInRect(&g_mon[i].r, q)) ec = i; if (ec < 0) return; auto& m = g_mon[ec]; int nc, nl; Grille(ec, nc, nl);
    int c = std::clamp((int)(((q.x - m.r.left) / m.ech - MARGE) / CL), 0, nc - 1), l = std::clamp((int)(((q.y - m.r.top) / m.ech - MARGE) / CH), 0, nl - 1);
    vector<Elem*> s; for (auto& e : g_el) if (e.sel) { e.col = -5; s.push_back(&e); }
    for (auto e : s) { int k = 0; while (k < nc * nl && !Libre(ec, (c + (l + k) / nl) % nc, (l + k) % nl, e)) k++; e->ecran = ec; e->col = (c + (l + k) / nl) % nc; e->lig = (l + k) % nl; } Garder(); InvalidateRect(g_bureau, nullptr, FALSE);
}
struct Depot : IDropTarget {
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    DWORD Effet(DWORD k, DWORD ok) { DWORD e = g_tire ? DROPEFFECT_MOVE : (k & MK_CONTROL) ? DROPEFFECT_COPY : (k & MK_SHIFT) ? DROPEFFECT_MOVE : (ok & DROPEFFECT_MOVE) ? DROPEFFECT_MOVE : (ok & DROPEFFECT_COPY) ? DROPEFFECT_COPY : ok & DROPEFFECT_LINK; return e; }
    HRESULT __stdcall DragEnter(IDataObject*, DWORD k, POINTL, DWORD* e) override { *e = Effet(k, *e); return S_OK; } HRESULT __stdcall DragOver(DWORD k, POINTL, DWORD* e) override { *e = Effet(k, *e); return S_OK; } HRESULT __stdcall DragLeave() override { return S_OK; }
    HRESULT __stdcall Drop(IDataObject* d, DWORD k, POINTL pt, DWORD* e) override {
        POINT p{ pt.x, pt.y }, q = p; ScreenToClient(g_bureau, &q); int i = Sous(q); bool surDossier = i >= 0 && !g_el[i].sel && (i == 0 || (GetFileAttributesW(g_el[i].chemin.c_str()) & FILE_ATTRIBUTE_DIRECTORY)); *e = Effet(k, *e);
        if (g_tire && !surDossier) { Deplacer(p); *e = DROPEFFECT_NONE; return S_OK; }
        FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM s{}; if (FAILED(d->GetData(&f, &s))) { *e = DROPEFFECT_NONE; return S_OK; } wstring l; wchar_t b[MAX_PATH * 4]; HDROP h = (HDROP)s.hGlobal; UINT n = DragQueryFileW(h, ~0u, nullptr, 0); for (UINT j = 0; j < n; j++) if (DragQueryFileW(h, j, b, MAX_PATH * 4)) l += wstring(b) + L"\n"; ReleaseStgMedium(&s);
        wstring t = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(t, Utf8(l)); wstring dest = surDossier ? g_el[i].chemin : Dossiers()[0]; if (surDossier && i == 0) Outil(L"--jeter \"" + t + L"\""); else Outil(wstring(L"--deposer ") + (*e == DROPEFFECT_COPY ? L"copier" : L"deplacer") + L" \"" + t + L"\" \"" + dest + L"\""); *e = DROPEFFECT_NONE; return S_OK;
    }
};
static Depot g_depot;
static void Tirer() {
    vector<PIDLIST_ABSOLUTE> v; for (auto& e : g_el) if (e.sel && e.chemin[0] != L':') if (auto p = ILCreateFromPathW(e.chemin.c_str())) v.push_back(p); ComPtr<IDataObject> d;
    if (v.empty()) return; if (SUCCEEDED(SHCreateDataObject(nullptr, (UINT)v.size(), (PCUITEMID_CHILD_ARRAY)v.data(), nullptr, IID_PPV_ARGS(&d)))) { DWORD e = 0; g_tire = d.Get(); SHDoDragDrop(g_bureau, d.Get(), nullptr, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &e); g_tire = nullptr; } for (auto p : v) ILFree(p);
}

// ── Renommer ──
struct Renommer : Surface {
    wstring chemin, t, ext; bool tout = true; void Perdu() override { if (visible) Valider(); }
    void Valider() { if (!visible) return; Cacher(); wstring n = t; for (auto& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (n.empty()) return; wstring d = DossierDe(chemin) + L"\\" + n + ext; if (d == chemin) return; if (!MoveFileW(chemin.c_str(), d.c_str())) { Pastille("croix", L"Renommage impossible", -1); return; } for (auto& e : g_el) if (e.chemin == chemin) e.chemin = d; Garder(); BureauRelire(); }
    void Touche(UINT k) override { if (k == VK_RETURN) Valider(); else if (k == VK_ESCAPE) Cacher(); }
    void Car(wchar_t c) override { if (c == 8) { if (tout) t.clear(); else if (!t.empty()) t.pop_back(); } else if (c >= 32) { if (tout) t.clear(); t += c; } else return; tout = false; Redessiner(); }
    void Peindre(Toile& g) override { Rf p{ 20, 20, L() - 20, Ha() - 20 }; g.Ombre(p, 14, 12, .35f); g.Plein(p, 14, T.fond); g.NacreContour(p, 14, .9f); float w = std::min(g.Largeur(t, 13.5f, 500), p.right - p.left - 32); if (tout) g.Plein(Boite(p.left + 14, p.top + 9, w + 4, 22), 5, Fondu(T.acc[1], .35f)); g.Texte(t, { p.left + 16, p.top, p.right - 14, p.bottom }, 13.5f, 500, T.texte); g.Nacre(Boite(p.left + 17 + w, p.top + 11, 2, 18), 1); }
    void Go(const Elem& e) { chemin = e.chemin; bool dos = (GetFileAttributesW(chemin.c_str()) & FILE_ATTRIBUTE_DIRECTORY) != 0; wstring n = NomDe(chemin); size_t p = dos ? wstring::npos : n.rfind(L'.'); ext = p == wstring::npos ? L"" : n.substr(p); t = n.substr(0, p); tout = true; RECT c = Case(e); OffsetRect(&c, g_tout.left, g_tout.top); ech = g_mon[e.ecran].ech; int w = (int)(280 * ech), h2 = (int)(80 * ech); Placer(std::clamp((int)(c.left + c.right - w) / 2, (int)g_mon[e.ecran].r.left, (int)g_mon[e.ecran].r.right - w), c.bottom - h2 + (int)(14 * ech), w, h2); Montrer(true); }
};
static void Renomme() { for (auto& e : g_el) if (e.sel && e.chemin[0] != L':') { static Renommer* r = nullptr; if (!r) { r = new Renommer; r->Creer(WS_EX_TOOLWINDOW); } r->Go(e); return; } }

static void MenuFond(POINT p) {
    MenuPetit(p.x, p.y, { { "dossier", L"Nouveau dossier", [p] { wstring d = Dossiers()[0], n = d + L"\\Nouveau dossier"; for (int i = 2; !CreateDirectoryW(n.c_str(), nullptr) && i < 99; i++) n = d + Format(L"\\Nouveau dossier %d", i); BureauRelire(); for (auto& e : g_el) e.sel = e.chemin == n; Deplacer(p); Renomme(); } }, { "coller", L"Coller", [] { Outil(L"--coller"); } }, { nullptr, L"", {} },
        { "trier", L"Ranger les icônes", [] { for (auto& e : g_el) e.col = -1; for (auto& e : g_el) Placer(e); Garder(); InvalidateRect(g_bureau, nullptr, FALSE); } }, { "bureau", R.icones ? L"Cacher les icônes" : L"Afficher les icônes", [] { R.icones = !R.icones; R.Ecrire(); InvalidateRect(g_bureau, nullptr, FALSE); } }, { nullptr, L"", {} },
        { "image", L"Fond d'écran", [] { Outil(L"--reglages fond"); } }, { "ecran", L"Affichage", [] { Ouvrir(L"ms-settings:display"); } }, { "reglages", L"Réglages de Nacre", [] { Outil(L"--reglages"); } } });
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT s; HDC dc = BeginPaint(h, &s); Dessiner(dc, s.rcPaint); EndPaint(h, &s); return 0; }
    case WM_WINDOWPOSCHANGING: ((WINDOWPOS*)l)->hwndInsertAfter = HWND_BOTTOM; return 0;
    case WM_MOUSEACTIVATE: return MA_ACTIVATE;
    case WM_LBUTTONDOWN: { FermerPanneaux(); SetFocus(h); int i = Sous(p); bool ctrl = (w & MK_CONTROL) != 0; if (i < 0) { if (!ctrl) Deselect(); g_rect = true; g_a = g_b = p; } else { if (ctrl) g_el[i].sel = !g_el[i].sel; else if (!g_el[i].sel) { Deselect(); g_el[i].sel = true; } g_presse = true; g_a = p; Redes(i); } SetCapture(h); return 0; }
    case WM_MOUSEMOVE: {
        if (g_rect) { RECT av{ std::min(g_a.x, g_b.x) - 2, std::min(g_a.y, g_b.y) - 2, std::max(g_a.x, g_b.x) + 2, std::max(g_a.y, g_b.y) + 2 }; g_b = p; RECT ap{ std::min(g_a.x, g_b.x) - 2, std::min(g_a.y, g_b.y) - 2, std::max(g_a.x, g_b.x) + 2, std::max(g_a.y, g_b.y) + 2 }, u; for (int i = 0; i < (int)g_el.size(); i++) { RECT c = Case(g_el[i]), x; InflateRect(&c, -8, -8); bool s = IntersectRect(&x, &c, &ap) != 0; if (s != g_el[i].sel) { g_el[i].sel = s; Redes(i); } } UnionRect(&u, &av, &ap); InvalidateRect(h, &u, FALSE); return 0; }
        if (g_presse && (abs(p.x - g_a.x) > 6 || abs(p.y - g_a.y) > 6)) { g_presse = false; ReleaseCapture(); Tirer(); return 0; }
        int i = Sous(p); if (i != g_vise) { Redes(g_vise); g_vise = i; Redes(i); TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: Redes(g_vise); g_vise = -1; return 0;
    case WM_LBUTTONUP: if (GetCapture() == h) ReleaseCapture(); if (g_rect) { g_rect = false; InvalidateRect(h, nullptr, FALSE); } g_presse = false; return 0;
    case WM_LBUTTONDBLCLK: { int i = Sous(p); if (i >= 0) Ouvrir(g_el[i].chemin); return 0; }
    case WM_RBUTTONUP: { FermerPanneaux(); int i = Sous(p); POINT e = p; ClientToScreen(h, &e); if (i < 0) { Deselect(); MenuFond(e); } else { if (!g_el[i].sel) { Deselect(); g_el[i].sel = true; Redes(i); } Outil(L"--menu " + Liste() + Format(L" %d %d", e.x, e.y)); } return 0; }
    case WM_KEYDOWN:
        if (w == VK_RETURN) { for (auto& e : g_el) if (e.sel) Ouvrir(e.chemin); } else if (w == VK_F2) Renomme(); else if (w == VK_F5) { BureauRelire(); } else if (w == VK_DELETE) Outil(L"--jeter " + Liste()); else if (w == 'A' && GetKeyState(VK_CONTROL) < 0) { for (auto& e : g_el) e.sel = true; InvalidateRect(h, nullptr, FALSE); } else if (w == 'V' && GetKeyState(VK_CONTROL) < 0) Outil(L"--coller"); else if (w == 'C' && GetKeyState(VK_CONTROL) < 0) Outil(L"--copier " + Liste()); return 0;
    case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_CLOSE) { POINT c; GetCursorPos(&c); MenuAlim(c.x, c.y); return 0; } break;
    case WM_CLOSE: return 0;
    case WM_APP + 5: Renomme(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void BureauRedessiner() { if (g_bureau) InvalidateRect(g_bureau, nullptr, FALSE); }
void BureauRefaire() {
    if (!g_bureau) return; g_mon = Moniteurs(); g_tout = g_mon[0].r; for (auto& m : g_mon) UnionRect(&g_tout, &g_tout, &m.r);
    SetWindowPos(g_bureau, HWND_BOTTOM, g_tout.left, g_tout.top, g_tout.right - g_tout.left, g_tout.bottom - g_tout.top, SWP_NOACTIVATE | SWP_SHOWWINDOW); Fonds(); BureauRelire();
}
void BureauDebut() {
    WNDCLASSW c{}; c.style = CS_DBLCLKS; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.lpszClassName = g_essai ? L"Nacre.Bureau" : L"Progman"; RegisterClassW(&c);
    g_bureau = CreateWindowExW(WS_EX_TOOLWINDOW | (g_essai ? WS_EX_NOACTIVATE : 0), c.lpszClassName, g_essai ? L"" : L"Program Manager", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
    if (!g_essai) if (auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow")) Journal(L"fenêtre du bureau : %s", f(g_bureau) ? L"en place" : L"refusée");
    RegisterDragDrop(g_bureau, &g_depot); BureauRefaire();
    for (auto& d : Dossiers()) std::thread([d] { HANDLE h = FindFirstChangeNotificationW(d.c_str(), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES); if (h == INVALID_HANDLE_VALUE) return; while (WaitForSingleObject(h, INFINITE) == WAIT_OBJECT_0) { Sleep(150); FindNextChangeNotification(h); DansInterface([] { BureauRelire(); }); } }).detach();
}
void BureauMontrer() {
    vector<HWND> v; for (auto& f : g_fen) if (!f.mini) v.push_back(f.h);
    if (!v.empty()) { g_reduites = v; for (auto h : v) ShowWindowAsync(h, SW_SHOWMINNOACTIVE); } else { for (int i = (int)g_reduites.size() - 1; i >= 0; i--) if (IsWindow(g_reduites[i])) ShowWindowAsync(g_reduites[i], SW_SHOWNOACTIVATE); g_reduites.clear(); }
}
